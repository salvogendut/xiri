import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest

HELPER = Path(__file__).resolve().parents[1] / 'lab/irix-installer/desktop-artwork.sh'
OPEN = '''
set -eu
root=$1
types=$root/usr/lib/filetype
table=$types/desktop.otr
fail() { echo "$*" >&2; exit 1; }
sha256() { sha256sum "$2" | cut -d' ' -f1; }
. "$2"
trap artwork_close EXIT
artwork_open
'''


class ArtworkMigration(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.workspace = Path(temporary.name)
        self.target('default')

    def target(self, name):
        self.root = self.workspace / name
        self.receipts = self.root / 'var/inst'
        self.table = self.root / 'usr/lib/filetype/desktop.otr'
        self.table.parent.mkdir(parents=True)
        self.table.write_bytes(b'original')

    def old_install(self, name, artwork):
        receipt = self.receipts / ('xiri-' + name)
        receipt.mkdir(parents=True)
        (receipt / 'baseline.otr').write_bytes(self.table.read_bytes())
        self.table.write_bytes(artwork)
        (receipt / 'published.sha256').write_text(hashlib.sha256(artwork).hexdigest() + '\n')

    def open(self, check=True):
        return subprocess.run(['sh', '-c', OPEN, 'test', self.root, HELPER],
                              capture_output=True, text=True, check=check)

    def test_migrate_two_independent_snapshots(self):
        for first, second in [('unzip', 'xmahjongg'), ('xmahjongg', 'unzip')]:
            with self.subTest(first=first):
                self.target(first)
                self.old_install(first, b'one')
                self.old_install(second, b'both')
                self.open()
                shared = self.receipts / 'xiri-filetypes'
                self.assertEqual((shared / 'baseline.otr').read_bytes(), b'original')
                self.assertEqual(self.table.read_bytes(), b'both')
                self.assertTrue(all((shared / name).is_file() for name in (first, second)))

    def test_preflight_with_no_enrolled_products_releases_the_snapshot(self):
        self.open()
        self.assertFalse((self.receipts / 'xiri-filetypes').exists())
        self.table.write_bytes(b'new site desktop')
        self.open()
        self.assertEqual(self.table.read_bytes(), b'new site desktop')

    def test_keep_dynamic_rules_and_interrupted_desktop_selection(self):
        script = OPEN + """
        touch "$art/rule.imageviewer" "$art/before-desktop"
        artwork_release_base
        test -f "$art/baseline.otr"
        rm "$art/rule.imageviewer"
        artwork_release_base
        test -f "$art/baseline.otr"
        rm "$art/before-desktop"
        artwork_release_base
        test ! -d "$art"
        """
        subprocess.run(['sh', '-c', script, 'test', self.root, HELPER], check=True)

    def record_desktop(self):
        self.table.write_bytes(b'with Xiri device types')
        self.table.with_suffix('.otr.before-xiri').write_bytes(b'SGI table')
        self.table.with_suffix('.otr.xiri-state').write_text('recorded rules')
        subprocess.run(['sh', '-c', OPEN + 'touch "$art/before-desktop"',
                        'test', self.root, HELPER], check=True)

    def test_restore_original_table_only_when_compiled_bytes_match_receipt(self):
        self.record_desktop()
        self.table.write_bytes(b'SGI table')
        self.open()
        self.assertEqual(self.table.read_bytes(), b'with Xiri device types')
        (self.receipts / 'xiri-filetypes/baseline.otr').write_bytes(b'wrong saved table')
        self.table.write_bytes(b'SGI table')
        self.assertNotEqual(self.open(False).returncode, 0)
        self.assertEqual(self.table.read_bytes(), b'SGI table')

    def test_install_can_put_back_sgi_table_but_must_preserve_unknown_edit(self):
        self.record_desktop()
        script = OPEN + """
        package=desktop
        action=install
        printf '%s' "$3" >"$table"
        artwork_publish
        """
        for replacement, accepted in [('SGI table', True), ('site changes', False)]:
            proc = subprocess.run(['sh', '-c', script, 'test', self.root, HELPER, replacement],
                                  capture_output=True)
            self.assertEqual(proc.returncode == 0, accepted)
            self.assertEqual(self.table.read_bytes(),
                             b'with Xiri device types' if accepted else b'site changes')

    def test_preserve_independent_edit_and_active_legacy_lock(self):
        self.old_install('unzip', b'zip')
        zip_state = self.receipts / 'xiri-unzip'
        lock = zip_state / 'lock'
        lock.mkdir()
        self.assertNotEqual(self.open(False).returncode, 0)
        self.assertTrue(lock.is_dir())
        self.assertFalse((self.receipts / 'xiri-xmahjongg/lock').exists())
        lock.rmdir()
        self.table.write_bytes(b'site edit')
        self.assertNotEqual(self.open(False).returncode, 0)
        self.assertEqual(self.table.read_bytes(), b'site edit')
        self.assertEqual((zip_state / 'baseline.otr').read_bytes(), b'original')
        self.assertFalse((self.receipts / 'xiri-filetypes').exists())
