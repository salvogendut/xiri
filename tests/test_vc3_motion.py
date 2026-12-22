"""Checks for the Octane VC3 test. No display or emulator required."""
from pathlib import Path
import runpy
import unittest
from unittest.mock import Mock, patch

VC3 = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                         'lab/ip30-impact/vc3_motion.py'))


class CursorTest(unittest.TestCase):
    def trace(self, batch=1):
        steps = VC3['SECONDS'] * VC3['RATE']
        events = [i/VC3['RATE'] for i in range(steps)]
        samples = []
        for i in range(VC3['SECONDS'] * VC3['POLL'] + 120):
            n = min(steps, i * VC3['RATE'] // VC3['POLL'])
            dx, dy = VC3['point'](n // batch * batch)
            samples.append((i/VC3['POLL'], 200+dx, 300+dy))
        return events, samples

    def test_positions_and_rate(self):
        message = b'VC3 registers:\r\n  0x00: 0380 7f80 04a6 0348 0500 093e a000 8000'
        self.assertEqual(VC3['registers'](message), (1159, 809))
        with self.assertRaises(ValueError):
            VC3['registers'](b'no graphics')
        point = VC3['point']
        self.assertEqual(len({point(i) for i in range(VC3['RATE'])}), VC3['RATE'])
        self.assertEqual(point(0), point(VC3['RATE']))
        fine = VC3['summarize']((200, 300), *self.trace())
        slow = VC3['summarize']((200, 300), *self.trace(4))
        self.assertAlmostEqual(fine['changes_per_second'], 80, delta=.2)
        self.assertAlmostEqual(slow['changes_per_second'], 20, delta=.2)
        self.assertEqual(slow['p95_gap_ms'], 50)

    def test_partial_position_stalled_poll_and_missing_step(self):
        events, samples = self.trace()
        summarize = VC3['summarize']
        samples[145] = (.725, 235, 335)
        self.assertEqual(summarize((200, 300), events, samples)['off_path'], 1)
        with self.assertRaises(ValueError):
            summarize((200, 300), events[:-1], samples)
        stopped = [(t, 200, 300) for t, x, y in samples]
        with self.assertRaises(ValueError):
            summarize((200, 300), events, stopped)
        with self.assertRaises(ValueError):
            summarize((200, 300), events, samples[:-1]+[(10.6, 201, 300)])
        samples[35] = (.3, 200, 300)
        with self.assertRaises(ValueError):
            summarize((200, 300), events, samples)

    def test_releases_button_and_restores_socket_after_error(self):
        measure = VC3['measure']
        guest = Mock()
        guest.monitor.return_value = '0x00: 0000 0000 001f 001f\ncursor: Some((0,0))'
        sock = guest.lab.monitor
        sock.getsockopt.return_value = 0
        with patch.dict(measure.__globals__, sample=Mock(side_effect=TimeoutError), time=Mock()):
            with self.assertRaises(TimeoutError):
                measure(guest, None, 'drag', Mock(), button=1)
        guest.monitor.assert_called_with('ps2 mouse 0 0 0')
        self.assertEqual(sock.setsockopt.call_args.args[-1], 0)

    def test_existing_grab_keeps_button_owned_by_caller(self):
        track = VC3['track']
        guest = Mock()
        guest.monitor.return_value = '0x00: 0000 0000 0040 0080\ncursor: Some((33,97))'
        with patch.dict(track.__globals__, sample=Mock(side_effect=TimeoutError), time=Mock()):
            with self.assertRaises(TimeoutError):
                track(guest, None, 'outside', 1, held=True)
        guest.monitor.assert_called_once_with('mgras vc3')
