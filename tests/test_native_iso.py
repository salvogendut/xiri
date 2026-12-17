"""Workstation naming and native Indy set composition without release media."""
from datetime import date
import hashlib
import importlib.util
import io
import json
import os
import subprocess
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab.native_iso import (CD_FILES, DONOR_FILES, IRIS_FONTS, SOFTWARE_FILES, XIRIPREP_FILES, XIRIPREP_PROGRAMS,
                                 installer_filename, write_set)

spec = importlib.util.spec_from_file_location('rev05', ROOT / 'lab/native-iso/compose-rev05.py')
rev05 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rev05)
spec = importlib.util.spec_from_file_location('rev08', ROOT / 'lab/native-iso/compose-rev08.py')
rev08 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rev08)
spec = importlib.util.spec_from_file_location('prep_tools', ROOT / 'scripts/package-xiriprep-tools.py')
prep_tools = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prep_tools)


class NativeIsoTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)

    def test_installer_name(self):
        script = self.work / 'sys/conf/osrelease.sh'
        script.parent.mkdir(parents=True)
        for release, version in (('11.99.11', '11.99.11'), ('11.0_STABLE', '11.00.00'),
                                 ('9.4.2', '09.04.02')):
            with self.subTest(release=release):
                script.write_text(f'echo {release}\n')
                self.assertEqual(installer_filename(self.work, 5, date(2026, 12, 16)),
                                 f'xiribsd-{version}-05-2026-12-16.iso')
        script.write_text('echo unrecognized\n')
        with self.assertRaises(ValueError):
            installer_filename(self.work, 5, date.today())

    def test_shutdown_preview_for_the_selected_account(self):
        # Exercise the actual --check path with a synthetic NetBSD account
        # database. The Indy checks cover usermod and fresh login credentials.
        prep = (ROOT / 'packaging/xiriprep/xiriprep').read_text()
        prep = (prep.replace('/usr/local/libexec/xiri/read-cds.sh', '/bin/true')
                .replace('/var/db/xiri-install/installed', './no-receipt'))
        stubs = """
            uname() { echo NetBSD; }
            id() {
                case "$*" in
                    -u) echo 0 ;;
                    '-u alice') echo 1001 ;;
                    '-Gn alice') echo "$MEMBERSHIPS" ;;
                    *) exit 99 ;;
                esac
            }
            getent() {
                [ -n "$MEMBERSHIPS" ] || return 1
                echo alice:x:1001:100::/home/alice:/bin/sh
            }
            usermod() { exit 97; }
            su() { exit 98; }
        """
        for groups, flags, grant in (
                ('users wheel staff', [], True),
                ('users wheel', ['--no-shutdown'], False),
                ('users wheel operator', [], False),
                ('users wheel', ['--no-wheel'], True),
                ('users', [], False),
                ('users bigwheel', [], False),
                ('users', ['--allow-shutdown'], True),
                ('', [], True),
                ('', ['--no-shutdown'], False),
                ('', ['--no-wheel'], True),
                ('', ['--no-shutdown', '--no-wheel'], False)):
            with self.subTest(groups=groups, flags=flags):
                result = subprocess.run(
                    ['sh', '-c', stubs + prep, 'xiriprep', '--check', '--cds', '6.5.22f',
                     '--user', 'alice', *flags], env={'MEMBERSHIPS': groups}, cwd=self.work,
                    text=True, capture_output=True, check=True)
                self.assertEqual('operator' in result.stdout, grant, result.stdout)
                self.assertEqual('raw disk' in result.stdout, grant, result.stdout)
                self.assertEqual('wheel access' in result.stdout, not groups and '--no-wheel' not in flags)
                self.assertEqual('root shell' in result.stdout, not groups and '--no-wheel' not in flags)

    def test_shutdown_overrides_are_mutually_exclusive(self):
        flags = ['--allow-shutdown', '--no-shutdown']
        for pair in (flags, flags[::-1]):
            result = subprocess.run(
                ['sh', ROOT / 'packaging/xiriprep/xiriprep', '--cds', '6.5.22f',
                 '--user', 'alice', *pair], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('usage:', result.stderr)

    def installer_files(self, declared, provided):
        name = 'sgimips/binary/sets/kern-GENERIC32_IP2x.tgz'
        path = self.work / 'kernel.tgz'
        write_set(path, {p: p.encode() for p in provided}, 0, executables=XIRIPREP_PROGRAMS)
        data = path.read_bytes()
        inventory = dict(kernel_set_files=declared, sha256={name: hashlib.sha256(data).hexdigest()})
        with patch.object(prep_tools, 'member', side_effect=[json.dumps(inventory), data]):
            return prep_tools.installer_files('test.iso')

    def test_offline_installer_refreshes_boot_guidance_and_preserves_binaries(self):
        source = self.work / 'base'
        names = ('bin/xiri-session', 'sbin/xiri-update-filetypes')
        for name in (*names, 'build/famd'):
            path = source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'original')
            path.chmod(0o755)
        archive = self.work / 'base.tgz'
        rev08.archive_tree(source, archive)
        updated = rev08.refresh_runtime(self.work, archive.read_bytes())
        with tarfile.open(updated) as tar:
            for name in names:
                self.assertEqual(tar.extractfile(name).read(), (ROOT / 'runtime' / name).read_bytes())
                self.assertEqual(tar.getmember(name).mode, 0o755)
            self.assertEqual(tar.extractfile('build/famd').read(), b'original')

    def test_extract_tools_from_donor_only_and_integrated_installers(self):
        legacy = tuple(p for p in DONOR_FILES if not p.endswith(('.video', '.recorder')))
        rev06 = DONOR_FILES + CD_FILES
        rev07 = rev06 + (IRIS_FONTS,)
        for files in (legacy, DONOR_FILES, rev06, rev07, XIRIPREP_FILES):
            self.assertEqual(self.installer_files(files, files), {p: p.encode() for p in files})
        partial = rev07 + SOFTWARE_FILES[:-1]
        with self.assertRaisesRegex(ValueError, 'incomplete Software Manager tools'):
            self.installer_files(partial, partial)
        for declared, provided in ((rev06, XIRIPREP_FILES), (XIRIPREP_FILES, rev06)):
            with self.assertRaisesRegex(ValueError, 'Missing installer entry'):
                self.installer_files(declared, provided)

        # An integrated installer must carry the full donor set as well.
        partial = legacy + CD_FILES
        for declared, provided in ((partial, partial), (XIRIPREP_FILES, partial)):
            with self.assertRaisesRegex(ValueError, 'Missing installer entry'):
                self.installer_files(declared, provided)

    def test_reject_incomplete_cd_tools(self):
        partial = DONOR_FILES + CD_FILES[:-1]
        for declared, provided in ((partial, partial), (XIRIPREP_FILES, partial),
                                   (DONOR_FILES, XIRIPREP_FILES), (XIRIPREP_FILES, DONOR_FILES)):
            with self.assertRaisesRegex(ValueError, 'Incomplete installer CD tools'):
                self.installer_files(declared, provided)

    def archive(self, driver='gallium_dri.so'):
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode='w:gz') as archive:
            binary = tarfile.TarInfo('./Xorg')
            binary.mode, binary.gid, binary.size = 0o4511, 7, 3
            archive.addfile(binary, io.BytesIO(b'old'))
            alias = tarfile.TarInfo('./X')
            alias.type, alias.linkname = tarfile.LNKTYPE, './Xorg'
            archive.addfile(alias)
            link = tarfile.TarInfo('./' + rev05.DRI + '/swrast_dri.so')
            link.type, link.linkname = tarfile.SYMTYPE, driver
            archive.addfile(link)
        data.seek(0)
        return data

    def test_newport_default_and_preserved_metadata(self):
        path = self.work / 'xserver.tgz'
        rev05.rewrite(self.archive(), path, {'Xorg': b'changed'},
                      {'wrapper': (0o555, b'exec Xorg')}, 123, newport=True)
        with tarfile.open(path) as archive:
            entry = archive.getmember('./Xorg')
            self.assertEqual((entry.mode, entry.gid, entry.mtime), (0o4511, 7, 123))
            self.assertTrue(archive.getmember('./X').islnk())
            self.assertEqual(archive.extractfile('./X').read(), b'changed')
            link = archive.getmember('./' + rev05.DRI + '/swrast_dri.so')
            self.assertTrue(link.issym())
            self.assertEqual(link.linkname, 'xiri-swrast.so.0')
            wrapper = archive.getmember('./wrapper')
            self.assertEqual((wrapper.mode, wrapper.uid, wrapper.gid), (0o555, 0, 0))

    def test_reject_unexpected_inputs(self):
        cases = [
            (self.archive('unknown.so'), {}, {}),
            (self.archive(), {'missing': b'file'}, {}),
            (self.archive(), {'Xorg': b''}, {}),
            (self.archive(), {'X': b'file'}, {}),
            (self.archive(), {}, {'Xorg': (0o555, b'file')}),
            (self.archive(), {}, {'wrapper': (0o555, b'')}),
        ]
        for number, (source, replacements, additions) in enumerate(cases):
            with self.subTest(number=number), self.assertRaises(ValueError):
                rev05.rewrite(source, self.work / str(number), replacements, additions,
                              123, newport=True)

    def test_driver_switch_requires_idle_xdm(self):
        # Substitute a private driver directory and emulate NetBSD pgrep's argv[0].
        script = (rev05.LAB / 'xiri-newport').read_text()
        script = script.replace('/usr/X11R7/lib/modules/dri', '"$MOCK_ROOT"')
        script = script.replace('/usr/local/lib/xiri-newport-glx', '"$MOCK_ROOT"')
        script = script.replace('PATH=/bin:', 'PATH="$MOCK_ROOT":/bin:')
        commands = {
            'id': 'echo 0',
            'pgrep': 'test "$1" = -x || exit 2\nprintf "%s\\n" "$SERVER" | grep -Ex "$2"',
        }
        for name, body in commands.items():
            cmd = self.work / name
            cmd.write_text('#!/bin/sh\n' + body + '\n')
            cmd.chmod(0o755)
        for name in ('gallium_dri.so', 'xiri-swrast.so.0', 'modules/drivers/newport_drv.so',
                     'modules/extensions/libglx.so'):
            path = self.work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'driver')
        link = self.work / 'swrast_dri.so'
        link.symlink_to('xiri-swrast.so.0')

        def switch(mode, server=''):
            env = dict(os.environ, MOCK_ROOT=str(self.work), SERVER=server)
            return subprocess.run(['sh', '-s', '--', mode], env=env, input=script,
                                  text=True, capture_output=True)

        self.assertEqual(switch('status').stdout.strip(), 'accelerated')
        for server in ('/usr/X11R7/bin/Xorg', '/usr/X11R7/bin/X', 'Xorg', '/usr/X11R7/bin/xdm'):
            with self.subTest(server=server):
                self.assertEqual(switch('standard', server).returncode, 1)
                self.assertEqual(link.readlink(), Path('xiri-swrast.so.0'))
        self.assertEqual(switch('standard').returncode, 0)
        self.assertEqual(switch('status').stdout.strip(), 'standard')
        self.assertEqual(switch('accelerated').returncode, 0)
        self.assertEqual(link.readlink(), Path('xiri-swrast.so.0'))
