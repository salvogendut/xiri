"""Check the Octane screen measurements against captured guest scanout."""
from importlib.util import find_spec
from pathlib import Path
import runpy
import unittest


ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT/'docs/results'


@unittest.skipUnless(find_spec('PIL'), 'The monitor capture checker uses Pillow')
class OctaneScanoutTests(unittest.TestCase):
    def test_fill_and_dma_frames_are_distinguishable(self):
        check = runpy.run_path(str(ROOT/'lab/ip30-impact/scanout.py'))['check']
        for name, dma in (('2026-11-23-octane-rectangle.png', False),
                          ('2026-12-18-octane-hq4-dma.png', True)):
            with self.subTest(name=name):
                observed = check(RESULTS/name, dma=dma)
                self.assertEqual(observed['inside_errors'], 0)
                self.assertEqual(observed['outside_errors'], 0)
                wrong_mode = check(RESULTS/name, dma=not dma)
                self.assertEqual(wrong_mode['inside_errors'], 413 * 239)
                self.assertEqual(wrong_mode['outside_errors'], 0)

    def test_pixels_outside_the_upload_are_checked(self):
        check = runpy.run_path(str(ROOT/'lab/ip30-impact/scanout.py'))['check']
        screen = RESULTS/'2026-11-23-octane-xdm-irix-6.5.22.png'
        observed = check(screen, dma=True)
        self.assertGreater(observed['inside_errors'], 0)
        self.assertGreater(observed['outside_errors'], 0)
