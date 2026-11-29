"""A full read from video(4) can still contain a broken or frozen image."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from xiri_lab.vino import BAR_ROW, WIDTH, verify_frames


def frame(phase):
    ramp = bytes(value for x in range(WIDTH) for value in (128, (x + phase) & 255))
    return BAR_ROW * 320 + ramp * 160


class VinoTests(unittest.TestCase):
    def test_moving_pattern(self):
        self.assertEqual(verify_frames([frame(0), frame(1)])['colour_bar_rows'], [320, 320])

    def test_bad_dma_image_and_frozen_ramp(self):
        first = frame(0)
        for other in (first, bytes(4096) + frame(1)[4096:], frame(1)[:-1]):
            with self.assertRaises(ValueError):
                verify_frames([first, other])
