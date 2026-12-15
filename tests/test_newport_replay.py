"""Verify that prepared-board timings belong to a complete, audited replay."""
from contextlib import redirect_stdout
from importlib.util import find_spec
from io import StringIO
from pathlib import Path
import runpy
import unittest


LOG = ("Newport board audit: valid=1 differing_pixels=0 total=623616\n" +
       "".join(f"Newport board replay: fifo {n} 22968 {20000+n} us\n" for n in range(1, 11)) +
       "Newport post-depth: submitted 22968 Mesa spans to REX3\n")


@unittest.skipUnless(find_spec('PIL'), 'The monitor capture checker uses Pillow')
class NewportReplayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = Path(__file__).resolve().parents[1] / 'lab/newport-glx/check-scanout.py'
        cls.verify = staticmethod(runpy.run_path(str(path))['verify_replay'])

    def test_isolated_replay(self):
        for mode in ('idle', 'fifo'):
            output = StringIO()
            with redirect_stdout(output):
                self.verify(LOG.replace('fifo', mode), 623616)
            self.assertIn(f'{mode}, 22968 spans, replay only:', output.getvalue())
            self.assertIn('20.001 to 20.010 ms', output.getvalue())

    def test_inconsistent_replays(self):
        for before, after in [('valid=1', 'valid=0'), ('623616', '623617'),
                              ('fifo 2', 'idle 2'), ('fifo 2', 'fifo 1'),
                              ('fifo 2', 'invalid'), ('2 22968', '2 22967'),
                              ('submitted 22968', 'submitted 2'), ('20001 us', '0 us')]:
            with self.subTest(before=before, after=after), self.assertRaises(ValueError):
                self.verify(LOG.replace(before, after, 1), 623616)
