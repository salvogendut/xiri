"""Guard the private IMPACT overlay and its host-side qualification."""
import hashlib
from importlib.util import find_spec
import json
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch


ROOT = Path(__file__).resolve().parents[1]
LAB = ROOT / 'lab/ip30-impact'
with patch.object(sys, 'path', [str(ROOT/'scripts'), *sys.path]):
    MEDIA = runpy.run_path(str(LAB/'graphics_media.py'))


class GraphicsMediaTests(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.disk = self.root/'netbsd-xiri.chd'
        self.disk.write_bytes(b'parent')
        self.info = dict(model='ip30', irix='6.5.22', board='solidimpact', passed=True,
                         chd_sha256=MEDIA['sha256'](self.disk))
        self.record = self.root/'qualification.json'
        self.record.write_text(json.dumps(self.info))
        self.bundle = self.root/'bundle'
        self.sums = self.bundle/'SHA256'
        (self.bundle/'server').mkdir(parents=True)
        for name in MEDIA['SERVER']:
            (self.bundle/'server'/name).write_text(name)
        server = patch.dict(MEDIA['SERVER'], {f: MEDIA['sha256'](self.bundle/'server'/f)
                                             for f in MEDIA['SERVER']})
        server.start()
        self.addCleanup(server.stop)
        for name in (*MEDIA['MODULES'], 'checks/glx-timing'):
            path = self.bundle/name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
            with self.sums.open('a') as f:
                f.write(f"{MEDIA['sha256'](path)}  {name}\n")

    def prepare(self, **kw):
        return MEDIA['prepare_graphics'](self.disk, 'solidimpact', self.bundle, **kw)

    def test_native_overlay_has_no_vendor_files(self):
        (self.bundle/'other').write_bytes(b'not a module')
        self.assertEqual(set(self.prepare()), {'Xorg', 'libglx.so.0',
                                              'impact/install.sh', 'impact/xorg-impact',
                                              'impact/libglx.so', 'impact/swrast_dri.so',
                                              'impact/wsfb_drv.so'})

    def test_privileged_server_is_pinned_independently_of_bundle(self):
        for name in MEDIA['SERVER']:
            file = self.bundle/'server'/name
            file.write_bytes(b'changed')
            with self.sums.open('a') as f:
                f.write(f"{MEDIA['sha256'](file)}  server/{name}\n")
            with self.assertRaisesRegex(ValueError, 'server/' + name):
                self.prepare()
            file.write_text(name)

    def test_qualified_parent_is_required(self):
        for changes in (dict(passed=False), dict(irix='unlabelled'), dict(board='highimpact'),
                        dict(model='ip28'), dict(chd_sha256='0'*64)):
            with self.subTest(changes), self.assertRaises(ValueError):
                self.record.write_text(json.dumps({**self.info, **changes}))
                self.prepare()

    def test_tampered_duplicate_and_linked_modules(self):
        module = self.bundle/MEDIA['MODULES'][0]
        original = module.read_bytes()
        module.write_bytes(b'tampered')
        with self.assertRaises(ValueError):
            self.prepare()
        module.write_bytes(original)
        self.sums.write_text(self.sums.read_text()*2)
        with self.assertRaises(ValueError):
            self.prepare()
        other = self.root/'outside'
        module.rename(other)
        module.symlink_to(other)
        with self.assertRaises(ValueError):
            MEDIA['checked'](self.bundle, MEDIA['MODULES'][0], MEDIA['sha256'](other))

    def test_only_the_release_matched_demo_is_added(self):
        demo = self.root/'vendor'
        demo.mkdir()
        (demo/'test').write_bytes(b'22')
        (demo/'extra').write_bytes(b'unrelated')
        profiles = {f'6.5.{v}': dict(test=hashlib.sha256(v.encode()).hexdigest())
                    for v in ('22', '30')}
        (self.root/'maze.json').write_text(json.dumps(profiles))
        with patch.dict(MEDIA['prepare_graphics'].__globals__, LAB=self.root):
            files = self.prepare(inventor=demo)
            self.assertEqual([k for k in files if k.startswith('inventor/')], ['inventor/test'])
            (demo/'test').write_bytes(b'30')
            with self.assertRaises(ValueError):
                self.prepare(inventor=demo)


class MazeEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.verify = runpy.run_path(str(LAB/'maze_check.py'))['verify']

    def result(self, frames, triangles, software=False):
        report = ('Maze 900x700: 1100 input events over 30.00s\nIMPACT_MAZE_PASS\n'
                  f'hq4fb0 GE frames       {frames}    0 misc\n'
                  f'hq4fb0 GE triangles    {triangles}    0 misc')
        lab = Mock()
        lab.wait.return_value = (None, report)
        return self.verify(lab, Mock(), 'result', software=software)

    def test_require_the_selected_renderer(self):
        self.assertEqual(self.result(640, 748800)['renderer'], 'impact')
        self.assertEqual(self.result(0, 0, software=True)['renderer'], 'stock')
        for frames, triangles in ((0, 0), (1, 1170), (642, 0)):
            with self.assertRaises(ValueError):
                self.result(frames, triangles)
        for frames, triangles in ((0, 1), (10, 0), (642, 751140)):
            with self.assertRaises(ValueError):
                self.result(frames, triangles, software=True)


@unittest.skipUnless(find_spec('PIL'), 'Scanout checks use Pillow')
class GraphicsDisplayTests(unittest.TestCase):
    def test_clipped_and_moved_windows(self):
        check = runpy.run_path(str(LAB/'glx_check.py'))
        expected = check['expected']
        self.assertEqual(expected('covered').getpixel((121, 105)), (254, 254, 254))
        self.assertEqual(expected('patch flip').getpixel((155, 277)), (19, 229, 52))
        self.assertEqual(expected('moved before redraw').getbbox(), (480, 364, 781, 664))
        self.assertIsNone(expected('closed').getbbox())

    def test_gears_require_visible_motion_over_the_whole_interval(self):
        measure = runpy.run_path(str(LAB/'glx_check.py'))['visible_gears']
        with TemporaryDirectory() as work:
            trace = Path(work)/'observed'

            def run(digests, colours='3000 1000 500'):
                text = 'us hash red green blue\n' + ''.join(
                    f'{i*1000000} {n:016x} {colours}\n' for i, n in enumerate(digests))
                trace.write_text(text)
                return measure(trace)

            # A single transient 2 between two confirmed images does not count.
            self.assertEqual(run([1, 1, 2, 1, 1, 3, 3, 3, 3])['changes'], 1)
            for frames in ([1]*9, [1, 1, 3, 3], [1, 1, 1, 2, 1, 1, 1, 1, 1]):
                with self.assertRaises(ValueError):
                    run(frames)
            with self.assertRaises(ValueError):
                run([1, 1, 2, 2, 3, 3, 4, 4, 4], colours='3000 0 0')

    def test_monochrome_or_wrong_position_is_not_gears(self):
        from PIL import Image
        check = runpy.run_path(str(LAB/'glx_check.py'))['gears_visible']
        im = Image.new('RGB', (1280, 1024))
        im.paste('red', (82, 66, 160, 142))
        self.assertFalse(check(im))
        im.paste('green', (160, 66, 230, 142))
        im.paste('blue', (230, 66, 310, 142))
        self.assertTrue(check(im))
        im.putpixel((0, 0), (1, 0, 0))
        self.assertFalse(check(im))
