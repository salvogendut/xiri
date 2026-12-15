"""Compare Newport span visibility and color with the scalar renderer."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


class NewportSwapReportTest(unittest.TestCase):
    def test_fifo_timing_ignores_other_windows_and_counts_real_swaps(self):
        data = """[   1.000] Newport FIFO: stream 8 commands, 0 masked
Newport presentation ms: 896 696 4
Newport swap complete: 4294967280 896 696 1
[   1.001] Newport FIFO: stream 9 commands, 1 masked
Newport presentation ms: 300 300 3
Newport swap complete: 4294967290 300 300 1
[   1.040] Newport FIFO: linear 12 commands, 2 masked
[   1.040] Newport presentation ms: 896 696 6
Newport swap complete: 24 896 696 1
Newport presentation ms: 896 696 3
Newport swap complete: 84 896 696 1
"""
        with tempfile.TemporaryDirectory() as work:
            log = Path(work) / 'server.log'
            log.write_text(data)
            output = subprocess.check_output([
                sys.executable, ROOT / 'lab/newport-glx/report-swaps.py', log,
            ], text=True)
        self.assertIn('2 intervals, 3 Newport flips of 3 swaps, 20.00 FPS', output)
        self.assertIn('FIFO swaps (1 direct, 1 linear)', output)
        self.assertIn('median 10 commands, 2 masked commands total', output)
        self.assertIn('95th percentile 60 ms', output)
        self.assertIn('1 of 2 intervals under 50 ms', output)


@unittest.skipUnless(shutil.which('cc'), 'The row tests need a host C compiler')
class NewportRowsTest(unittest.TestCase):
    def test_depth_color_and_replay(self):
        source = ROOT / 'lab/newport-glx/check-rows.c'
        with tempfile.TemporaryDirectory() as work:
            program = Path(work) / 'check-rows'
            subprocess.run([
                'cc', '-std=c11', '-O3', '-ffp-contract=off', '-Wall',
                '-Wextra', '-Werror', '-pedantic', source, '-lm', '-o', program,
            ], check=True)
            output = subprocess.check_output([program], text=True)
        self.assertIn('certified color planes matched all samples', output)
        self.assertIn('Z32 visibility decisions and all resolved rows matched', output)
        self.assertIn('masks, matched ordered replay', output)
        self.assertIn('FIFO rejection and mask boundaries passed', output)
