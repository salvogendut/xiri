"""Verify that prepared-board timings belong to a complete, audited replay."""
from contextlib import redirect_stdout
from importlib.util import find_spec
from io import StringIO
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
import unittest


LOG = ("Newport board audit: valid=1 differing_pixels=0 total=623616\n" +
       "".join(f"Newport board replay: fifo {n} 22968 {20000+n} us\n" for n in range(1, 11)) +
       "Newport post-depth: submitted 22968 Mesa spans to REX3\n")


@unittest.skipUnless(find_spec('PIL'), 'The monitor capture checker uses Pillow')
class NewportReplayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = Path(__file__).resolve().parents[1] / 'lab/newport-glx/check-scanout.py'
        checks = runpy.run_path(str(path))
        cls.verify = staticmethod(checks['verify_replay'])
        cls.verify_board = staticmethod(checks['verify_board_frame'])
        cls.verify_prepared = staticmethod(checks['verify_board'])
        cls.verify_drag = staticmethod(checks['verify_maze_drag'])
        cls.verify_restore = staticmethod(checks['verify_maze_restore'])
        cls.verify_observer = staticmethod(checks['verify_observer'])

    def test_partial_redraw_below_the_center(self):
        from PIL import Image
        screen = Image.new('RGB', (1280, 1024))
        origin = (32, 32)
        screen.paste((238, 204, 34), (232, 120, 722, 664))
        _, share = self.verify_board(screen, origin, 0)
        self.assertEqual(share, 1)
        for color in [(0, 0, 0), (34, 204, 238)]:
            with self.subTest(color=color):
                screen.paste(color, (232, 520, 722, 664))
                with self.assertRaisesRegex(ValueError, 'frame 1, rows 488'):
                    self.verify_board(screen, origin, 1)
        with self.assertRaisesRegex(ValueError, 'outside scanout'):
            self.verify_board(screen, (416, 32), 2)

    def test_extended_drag_checks_the_last_frame(self):
        from PIL import Image
        screen = Image.new('RGB', (900, 700), (238, 204, 34))
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            screen.save(path / 'board-00.png')
            for n in range(1, 71):
                (path / f'board-{n:02}.png').hardlink_to(path / 'board-00.png')
            with self.assertRaisesRegex(ValueError, 'consecutive'):
                self.verify_drag(path, (0, 0))
            screen.paste('black', (0, 588, 900, 700))
            screen.save(path / 'board-71.png')
            with self.assertRaisesRegex(ValueError, 'frame 71, rows 588'):
                self.verify_drag(path, (0, 0))

    def test_maze_restore_checks_the_border_and_old_pointer(self):
        from PIL import Image
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            coords = (0, 0, 60, 10)
            before = Image.new('RGB', (960, 710), (236, 200, 34))
            before.putpixel((400, 350), (255, 0, 0))
            before.save(path / 'maze-readback.png')
            before.save(path / 'maze-covered.png')
            with self.assertRaisesRegex(ValueError, 'did not overlap'):
                self.verify_restore(path, coords)
            before.paste('gray', (240, 240, 300, 300))
            before.save(path / 'maze-covered.png')
            exposed = Image.new('RGB', before.size, (238, 204, 34))
            exposed.putpixel((400, 350), (255, 0, 0))
            exposed.save(path / 'maze-uncovered.png')
            after = Image.new('RGB', before.size, (238, 204, 34))
            after.save(path / 'maze-moved.png')
            with redirect_stdout(StringIO()):
                self.verify_restore(path, coords)
            after.putpixel((60+897, 10+697), (0, 0, 0))
            after.save(path / 'maze-moved.png')
            with self.assertRaisesRegex(ValueError, 'changed after move'):
                self.verify_restore(path, coords)
            exposed.putpixel((2, 2), (0, 0, 0))
            exposed.save(path / 'maze-uncovered.png')
            with self.assertRaisesRegex(ValueError, 'after exposure'):
                self.verify_restore(path, coords)

    def test_isolated_replay(self):
        for mode in ('idle', 'fifo'):
            output = StringIO()
            with redirect_stdout(output):
                self.verify(LOG.replace('fifo', mode), 623616)
            self.assertIn(f'{mode}, 22968 spans, replay only:', output.getvalue())
            self.assertIn('20.001 to 20.010 ms', output.getvalue())

    def test_prepared_board_mode(self):
        from PIL import Image
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            for name in ('A-visible', 'A-visible-again', 'B-drawn-behind-A'):
                Image.new('RGB', (1, 1), 'red').save(path / (name + '.png'))
            Image.new('RGB', (1, 1), 'black').save(path / 'B-visible.png')
            log = path / 'server.log'
            checksum = (2166136261 * 16777619) & 0xffffffff
            log.write_text(f'Newport board box: 0 0 1 1 {checksum:08x}\n')
            output = StringIO()
            with redirect_stdout(output):
                self.verify_prepared(path, log)
            self.assertIn('1 displayed board pixels', output.getvalue())

    def test_host_observer_uses_a_fixed_window_and_confirmed_changes(self):
        samples = ['us hash gold0 gold1 gold2 gold3 gold4 gold5 blue']
        for i in range(4200):
            # One second stationary, then 25 updates/s. A transient hash
            # in an otherwise stable frame should add no visible update.
            frame = max(0, 1 + (i - 125) // 5)
            if i == 202:
                frame = 10000
            samples.append(f'{i*8000} {frame:016x} 2400 2600 2200 2500 2400 930 0')
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'sample.tsv'
            path.write_text('\n'.join(samples))
            output = StringIO()
            with redirect_stdout(output):
                self.verify_observer(path)
            self.assertIn('750 confirmed changes in 30 s, 25.00 visible FPS', output.getvalue())
            path.write_text('\n'.join(samples[:1500]))
            with self.assertRaisesRegex(ValueError, 'complete 30 seconds'):
                self.verify_observer(path)
            path.write_text('\n'.join(samples).replace('2400 930 0', '2400 0 0', 1))
            with self.assertRaisesRegex(ValueError, 'partial'):
                self.verify_observer(path)

    def test_inconsistent_replays(self):
        for before, after in [('valid=1', 'valid=0'), ('623616', '623617'),
                              ('fifo 2', 'idle 2'), ('fifo 2', 'fifo 1'),
                              ('fifo 2', 'invalid'), ('2 22968', '2 22967'),
                              ('submitted 22968', 'submitted 2'), ('20001 us', '0 us')]:
            with self.subTest(before=before, after=after), self.assertRaises(ValueError):
                self.verify(LOG.replace(before, after, 1), 623616)
