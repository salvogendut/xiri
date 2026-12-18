"""Check the Octane screen measurements against captured guest scanout."""
from importlib.util import find_spec
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
import unittest


ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT/'docs/results'


@unittest.skipUnless(find_spec('PIL'), 'The monitor capture checker uses Pillow')
class OctaneScanoutTests(unittest.TestCase):
    def test_ge11_depth_and_clipping(self):
        from PIL import Image
        api = runpy.run_path(str(ROOT/'lab/ip30-impact/geometry.py'))
        screen = RESULTS/'2026-12-18-octane-geometry.png'
        observed = api['check'](screen)
        self.assertEqual(observed['inside_errors'], 0)
        self.assertEqual(observed['outside_errors'], 0)
        self.assertEqual(observed['depth_wins'], 9749)
        with TemporaryDirectory() as work, Image.open(screen) as src:
            no_z = Path(work)/'no-z.png'
            frame = src.convert('RGB')
            frame.paste(frame.crop((200, 362, 600, 662)), (680, 362))
            frame.putpixel((1080, 362), (0, 255, 0))
            frame.save(no_z)
            wrong = api['check'](no_z)
            self.assertEqual(wrong['depth_wins'], 0)
            self.assertEqual(wrong['inside_errors'], 9749)
            self.assertEqual(wrong['outside_errors'], 1)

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

    def test_mapped_upload_matches_the_independent_dma_probe(self):
        from PIL import Image, ImageChops
        api = runpy.run_path(str(ROOT/'lab/ip30-impact/uploads.py'))
        screen = api['pixels'](0, api['DISPLAY'])
        screen.paste(api['pixels'](2, (413, 239)), (117, 203))
        with Image.open(RESULTS/'2026-12-18-octane-hq4-dma.png') as reference:
            self.assertIsNone(ImageChops.difference(screen, reference.convert('RGB')).getbbox())

    def test_vmstat_requires_one_total_per_counter_including_zeros(self):
        api = runpy.run_path(str(ROOT/'lab/ip30-impact/uploads.py'))
        read = api['counters']
        text = ''.join(f'hq4fb0 {name}   {i}  0 misc\n'
                       for i, name in enumerate(api['COUNTERS']))
        self.assertEqual(read('hq4fb1 fills 4 0 misc\n' + text)['DMA bytes'], 4)
        with self.assertRaises(ValueError):
            read(text.replace('hq4fb0 changed spans', 'hq4fb1 changed spans'))
        with self.assertRaises(ValueError):
            read(text * 2)

    def test_upload_path_must_match_damage_and_account_for_every_frame(self):
        api = runpy.run_path(str(ROOT/'lab/ip30-impact/uploads.py'))
        validate = api['validate']

        def events(spans, pio=0, fills=0, uploads=0):
            return {'events': {'changed spans': spans, 'PIO spans': pio, 'fills': fills,
                               'DMA uploads': uploads, 'DMA bytes': (spans-pio-fills)*128}}

        cases = dict(first=events(1, pio=1), last=events(1, pio=1), tiny=events(1, pio=1),
                     solid=events(1, fills=1), sparse=events(4, pio=4),
                     edge=events(198, uploads=3),
                     odd=events(3346, uploads=16), mixed=events(61440, uploads=192))
        validate('dma', cases)
        with self.assertRaises(ValueError):
            validate('pio', cases)
        with self.assertRaises(ValueError):
            validate('dma', dict(cases, tiny=events(1, uploads=1)))
        with self.assertRaises(ValueError):
            validate('dma', dict(cases, sparse=events(4, uploads=1)))
        with self.assertRaises(ValueError):
            validate('dma', dict(cases, mixed=events(61439, uploads=192)))
        pio = dict(cases, edge=events(198, pio=198), odd=events(3346, pio=3346),
                   mixed=events(61440, pio=61440))
        validate('pio', pio)
        with self.assertRaises(ValueError):
            validate('dma', pio)
