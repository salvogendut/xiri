"""Host-side guards for the standalone NetBSD GLX trial."""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

LAB = Path(__file__).resolve().parents[1] / 'lab/xscreensaver-glx'
with patch.object(sys, 'path', sys.path.copy()):
    CHECK = runpy.run_path(str(LAB / 'check.py'))


class GLXTrialTests(unittest.TestCase):
    def test_confirmed_changes(self):
        with tempfile.TemporaryDirectory() as work:
            trace = Path(work) / 'trace'
            stamps = 'a a b a a c c a a d d'.split()
            trace.write_text('us hash red green blue\n' + ''.join(
                f'{i * 100000} {h} 0 0 0\n' for i, h in enumerate(stamps)))
            self.assertEqual(CHECK['changes'](trace, 1), (11, 3))
            with self.assertRaisesRegex(ValueError, 'incomplete'):
                CHECK['changes'](trace, 2)
            trace.write_text('us hash red green blue\n0 a 1 1 1\n0 b 0 0 0\n')
            with self.assertRaisesRegex(ValueError, 'increase'):
                CHECK['changes'](trace, 1)
            trace.write_text('')
            with self.assertRaisesRegex(ValueError, 'unexpected'):
                CHECK['changes'](trace, 1)

    def test_acceleration_depends_on_texture_ram(self):
        require = CHECK['check_acceleration']
        idle = dict(frames=0, triangles=0)
        drawn = dict(frames=7, triangles=60)
        for board in ('solidimpact', 'solid', 'highimpact', 'high'):
            self.assertRegex(require(board, 'gears', idle), 'no geometry')
            self.assertIsNone(require(board, 'gears', drawn))
            self.assertIsNone(require(board, 'cage', idle))
            if board.startswith('solid'):
                self.assertIsNone(require(board, 'stairs', idle))
            else:
                self.assertRegex(require(board, 'stairs', drawn), 'no textured')
                self.assertIsNone(require(board, 'stairs', dict(drawn, textured=12)))

    def test_board_counters(self):
        guest = Mock()
        guest.read_text.return_value = ('hq4fb0 GE frames   7 0 misc\n'
                                        'hq4fb0 GE triangles 81 0 misc\n'
                                        'hq4fb0 GE textured 0 0 misc\n')
        self.assertEqual(CHECK['counters'](guest), dict(frames=7, triangles=81, textured=0))
        guest.read_text.return_value = 'hq4fb0 DMA uploads 28 0 misc\n'
        with self.assertRaisesRegex(ValueError, 'missing GE'):
            CHECK['counters'](guest)

    def test_launch_from_any_directory(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            script = root / 'run'
            shutil.copyfile(LAB / 'run', script)
            env = dict(os.environ, LIBGL_ALWAYS_INDIRECT='0')
            for name in CHECK['DEMOS']:
                exe = root / name
                exe.write_text('#!/bin/sh\nprintf "%s\\n" "$PWD" "${0##*/}" "$LIBGL_ALWAYS_INDIRECT" "$@"\n')
                exe.chmod(0o755)
                p = subprocess.run(['sh', script, name, '-geometry', '200x200'],
                                   capture_output=True, check=True, text=True, env=env)
                self.assertEqual(p.stdout.splitlines(), [
                    str(root), name, '1', '-window', '-geometry', '320x320', '-no-fps',
                    '-geometry', '200x200'])
            for unknown in ([], ['../gears'], ['unlisted'], ['-root']):
                p = subprocess.run(['sh', script, *unknown], capture_output=True)
                self.assertEqual(p.returncode, 2)


if __name__ == '__main__':
    unittest.main()
