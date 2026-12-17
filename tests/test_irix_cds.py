"""Small synthetic inventories and source selection. No IRIX media required."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'lab/irix-cds'))
from build_plan import (GENERATED, INSTALLER_FILES, RELEASES, alternate, disc_records, inventory,
                        media, select, selections, sha256)
from xiri_lab.clock_fonts import FONT_DIR, FONT_HASHES, INDEX_SHA


def record(digest, disc='foundation1', name='usr/bin/fixture', mach=''):
    return dict(sha256=digest, disc=disc, installPath=name, mach=mach, product='fixture',
                subsystem='fixture.sw.base')


class CDPlans(unittest.TestCase):
    def test_release_separation(self):
        old, new = map(media, RELEASES)
        self.assertEqual(list(old), ['foundation1', 'applications', 'overlay1', 'overlay2'])
        self.assertEqual(list(new), list(old) + ['overlay3'])
        self.assertEqual(set(old.values()) & set(new.values()), {old['foundation1']})
        with self.assertRaises(ValueError):
            media('6.5.22m')

    def test_import_only_the_selected_desktop_and_supplements(self):
        for release, counts in zip(RELEASES, ((1499, 105, 74), (1437, 94, 72))):
            rows = selections(release)
            self.assertEqual(tuple(sum(r['type'] == k for r in rows.values())
                                   for k in ('file', 'symlink', 'directory')), counts)
            self.assertTrue(GENERATED.isdisjoint(r['source'] for r in rows.values()))
            self.assertNotIn('/emul/irix/usr/lib/filetype/desktop.otr', rows)
            self.assertIn('/emul/irix/usr/adm/appletalk/icons/XINETImage.fti', rows)
            self.assertIn('/emul/irix/usr/sbin/sfrecord', rows)
            for name in INSTALLER_FILES:
                self.assertIn('/emul/irix/' + name, rows)
            self.assertEqual('/emul/irix/usr/etc/videod' in rows, release == '6.5.22f')
            self.assertEqual(sum(name.startswith('/usr/local/share/xiri/fonts/')
                                 for name in rows), 22)

    def test_sgi_clock_uses_qualified_font_files_on_overlay_one(self):
        prep = ROOT / 'packaging/xiriprep'
        self.assertIn(INDEX_SHA, (prep / 'install-shared.sh').read_text())
        for release in RELEASES:
            targets = selections(release)
            for name, digest in FONT_HASHES.items():
                source = FONT_DIR + name
                row = targets['/emul/irix/' + source]
                self.assertEqual(row, dict(type='file', source=source, mode='0444',
                                           value=digest, disc='overlay1'))
                other = 'usr/bin/other'
                paths = {digest: {source, other}}
                options = {source: [record(digest, 'foundation1', source),
                                    record('different', 'overlay1', source)],
                           other: [record(digest, 'overlay1', other)]}
                with self.assertRaisesRegex(ValueError, 'No disc file'):
                    select(row, paths, options, release)
                expected = record(digest, 'overlay1', source)
                options[source].append(expected)
                self.assertEqual(select(row, paths, options, release), expected)

    def test_installer_cd_metadata_matches_the_release_and_pin(self):
        prep = ROOT / 'packaging/xiriprep'
        helper = (prep / 'read-cds.sh').read_text()
        for release in RELEASES:
            path = prep / 'plans' / (release + '.cds')
            self.assertIn(f'{path.name}) expected={sha256(path)} ;;', helper)
            targets = selections(release)
            labels = []
            parts = {}
            staged = 0
            for line in path.read_text().splitlines():
                fields = line.split('|')
                if fields[0] == 'disc':
                    _, disc, label, marker, digest = fields
                    labels.append((disc, label))
                    self.assertTrue(marker.endswith('.idb'))
                    self.assertRegex(digest, '^[a-f0-9]{64}$')
                elif fields[0] in ('f', 'tool'):
                    _, disc, image, offset, size, stored, source, digest, mode, dest = fields
                    self.assertEqual(fields[0] == 'tool', source in INSTALLER_FILES)
                    self.assertEqual(disc, labels[-1][0])
                    self.assertNotIn('/', image)
                    self.assertTrue(source and int(offset) >= 0 and int(size) > 0 and int(stored) >= 0)
                    self.assertRegex(digest, '^[a-f0-9]{64}$')
                    row = targets.pop(dest)
                    self.assertEqual(('file', mode), (row['type'], row['mode']))
                    if 'disc' in row:
                        self.assertEqual((disc, source), (row['disc'], row['source']))
                        if row['value'] is not None:
                            self.assertEqual(digest, row['value'])
                elif fields[0] == 'part':
                    _, disc, image, offset, count, size, digest = fields
                    self.assertEqual(disc, labels[-1][0])
                    self.assertIn(disc, {'foundation1', 'overlay1', 'overlay2'})
                    self.assertRegex(image, r'^[a-z+][a-z0-9+_.]*$')
                    self.assertRegex(digest, '^[a-f0-9]{64}$')
                    offset, count, size = map(int, (offset, count, size))
                    self.assertTrue(0 < count <= 16 * 1024**2 and offset + count <= size)
                    if image in parts:
                        previous, length = parts[image]
                        self.assertGreaterEqual(offset, previous)
                        self.assertEqual(size, length)
                    else:
                        self.assertEqual(offset, 0)
                        self.assertEqual(count, 13 if image.endswith('.sw') else size)
                    parts[image] = offset + count, size
                    staged += count
                else:
                    kind, tree, dest, link = fields
                    row = targets.pop(dest)
                    self.assertEqual((kind, tree, link), (row['type'][0], 'tree', row['value']))
            self.assertEqual(targets, {})
            products = {p for p in parts if '.' not in p}
            self.assertEqual(len(products), 8)
            self.assertEqual(set(parts), {p + suffix for p in products for suffix in ('', '.idb', '.sw')})
            self.assertLess(staged, 8 * 1024**2)
            self.assertEqual(labels, [(key, Path(name).stem) for key, (name, _) in media(release).items()])

    def test_archive_offsets_are_per_image_and_count_compressed_bytes(self):
        records = inventory(
            'f 0555 root sys one x a.sw.base size(100) cmpsize(7)\n'
            'f 0444 root sys two x a.data.docs size(51)\n'
            'f 0444 root sys three x a.sw.base size(20) cmpsize(0)\n'
            'f 0555 root sys four x a.sw.base size(30) off(200) mach(CPUARCH=R5000)\n'
            'f 0555 root sys five x a.sw.base size(17)\n')
        self.assertEqual(records['two', 'a.data.docs', ''], [(13, 51, 0)])
        self.assertEqual(records['three', 'a.sw.base', ''], [(25, 20, 0)])
        self.assertEqual(records['four', 'a.sw.base', 'CPUARCH=R5000'], [(200, 30, 0)])
        self.assertEqual(records['five', 'a.sw.base', ''], [(236, 17, 0)])

    def test_disc_record_keeps_the_archive_path_separate_from_the_target(self):
        source = 'usr/bin/fixture'
        dest = '/emul/irix/bin/alias'
        selected = [(dest, '0555', record('hash'))]
        line = f'f 4755 root sys {source} x fixture.sw.base size(83) off(372) cmpsize(51)\n'
        with tempfile.TemporaryDirectory() as tmp, patch('build_plan.subprocess.run') as dump:
            path = Path(tmp)
            idb = path / 'fixture.idb'
            idb.write_text(line)
            args = (path, Path('Disc 1.iso'), 'foundation1', selected, 'instigator')
            self.assertEqual(list(disc_records(*args)), [
                ('disc', 'foundation1', 'Disc 1', 'fixture.idb', sha256(idb)),
                ('f', 'foundation1', 'fixture.sw', 372, 83, 51, source, 'hash', '0555', dest)])
            self.assertEqual(dump.call_count, 1)
            for content in ('', line * 2):
                idb.write_text(content)
                with self.assertRaisesRegex(ValueError, 'Expected one IDB record'):
                    list(disc_records(*args))

    def test_direct_match_then_overlay_then_alias(self):
        path = 'usr/bin/fixture'
        alias = 'usr/bin/alias'
        paths = {'original': {path, alias}}
        row = dict(value='original', source=path)
        candidates = {path: [record('different'), record('updated', 'overlay2')]}
        self.assertEqual(select(row, paths, candidates, RELEASES[0])['sha256'], 'updated')
        candidates[alias] = [record('original', name=alias)]
        self.assertEqual(select(row, paths, candidates, RELEASES[0])['installPath'], alias)
        candidates[path].append(record('original'))
        self.assertEqual(select(row, paths, candidates, RELEASES[0])['installPath'], path)

    def test_unavailable_or_ambiguous_record_is_an_error(self):
        path = 'usr/bin/fixture'
        for records in ([], [record('a'), record('b')]):
            with self.assertRaises(ValueError):
                select(dict(source=path, value='expected'), {'expected': {path}},
                       {path: records}, RELEASES[0])

    def test_application_product_beats_unrelated_overlay_three_product(self):
        path = 'usr/lib32/internal/libsaauth.so'
        options = [record('other', 'overlay3', path), record('desktop', 'applications', path)]
        chosen = select(dict(source=path, value='installed'), {'installed': {path}},
                        {path: options}, RELEASES[1])
        self.assertEqual(chosen['sha256'], 'desktop')

    def test_cpu_specific_files(self):
        name = 'usr/lib32/dmedia/audioconverters/libaudiorateconv.so'
        self.assertIn('/mips3/', alternate(name, RELEASES[0]))
        self.assertIn('/mips4/', alternate(name, RELEASES[1]))
        path = 'usr/lib32/mips4/libm.so'
        options = [record('wrong', mach='CPUARCH=R8000', name=path),
                   record('right', mach='CPUARCH=R5000 CPUARCH=R10000', name=path)]
        chosen = select(dict(source=path, value='installed'), {'installed': {path}},
                        {path: options}, RELEASES[1])
        self.assertEqual(chosen['sha256'], 'right')

    def test_mixed_or_repeated_sources_are_rejected_before_import(self):
        donor = ['--source', 'fixture']
        cds = ['--cds', '6.5.22f']
        for args in (cds + donor, donor + cds, cds + cds, donor + donor, []):
            result = subprocess.run(['sh', ROOT / 'packaging/xiriprep/xiriprep',
                                     '--user', 'fixture', *args], text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('usage:', result.stderr)

    def test_software_only_rejects_sources_and_account_options(self):
        # Test each option independently, even without a user selection.
        for args in (['--cds', '6.5.22f'], ['--source', 'fixture'], ['--user', 'alice'],
                     ['--allow-shutdown'], ['--no-shutdown'], ['--no-wheel']):
            with self.subTest(args=args):
                result = subprocess.run(['sh', ROOT / 'packaging/xiriprep/xiriprep',
                                         '--software-cds', *args], text=True, capture_output=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('usage:', result.stderr)

    def test_software_only_prompt_omits_applications_and_last_overlay(self):
        prep = ROOT / 'packaging/xiriprep'
        script = (prep / 'read-cds.sh').read_text()
        script = script.replace('/usr/local/libexec/xiri/xiri-cd-read', '/bin/true')
        script = script.replace('/usr/local/libexec/xiri/build-cd-filetypes.sh', '/bin/true')
        script = script.replace('sha256 -q "$plan"', 'sha256sum "$plan" | cut -d " " -f 1')
        for release in RELEASES:
            result = subprocess.run(['sh', '-c', script, 'read-cds', '--software',
                                     '--check', prep / 'plans' / (release + '.cds')],
                                    check=True, capture_output=True, text=True)
            self.assertEqual(result.stdout.splitlines()[1:],
                             ['  ' + Path(media(release)[k][0]).stem
                              for k in ('foundation1', 'overlay1', 'overlay2')])

    def test_software_manager_authorization(self):
        # Capture su's arguments without invoking the host's account tools.
        script = (ROOT / 'lab/irix-installer/authorize').read_text()
        script = '\n'.join(line.replace('exec /usr/bin/su ', r"""exec printf '%s\n' """, 1)
                           for line in script.splitlines())
        stub = """
            id() {
                case "$*" in
                    -Gn) echo "$MEMBERSHIPS" ;;
                    '-Gn admin') echo 'users wheel' ;;
                    '-u admin') echo 1001 ;;
                    *) echo 'users' ;;
                esac
            }
        """

        def authorize(groups, reply=''):
            return subprocess.run(['sh', '-c', stub + script], env={'MEMBERSHIPS': groups},
                                  input=reply, text=True, capture_output=True)

        manager = '/usr/local/libexec/xiri-software/manage'
        direct = authorize('users wheel operator')
        self.assertEqual(direct.returncode, 0)
        self.assertEqual(direct.stdout.splitlines(), ['-', 'root', '-c', manager])
        for groups in ('users', 'users operator', 'users bigwheel'):
            denied = authorize(groups, 'ordinary\n\n')
            self.assertNotEqual(denied.returncode, 0)
            self.assertNotIn(manager, denied.stdout)
            assisted = authorize(groups, 'admin\n')
            self.assertEqual(assisted.returncode, 0)
            self.assertIn('Administrator account:', assisted.stdout)
            self.assertIn('\nadmin\n-c\n', assisted.stdout)
            self.assertIn('/usr/bin/su - root -c ' + manager, assisted.stdout)
