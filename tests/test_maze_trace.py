"""Protect frame accounting across write boundaries and cached GL display lists."""
import importlib.util
from pathlib import Path
import struct
import unittest

path = Path(__file__).resolve().parents[1] / "lab/newport-xaa/maze-trace.py"
spec = importlib.util.spec_from_file_location("maze_trace", path)
trace = importlib.util.module_from_spec(spec)
spec.loader.exec_module(trace)


def record(data, write, sec):
    header = bytearray(56)
    struct.pack_into(">IHHI", header, 0, len(data) + 8, 2, 4, 101)
    struct.pack_into(">qq", header, 32, sec, 0)
    return header + struct.pack(">II", 3, write) + data


def request(major, minor, payload):
    return struct.pack(">BBH", major, minor, 1 + len(payload) // 4) + payload


def render(op, payload=b""):
    return struct.pack(">HH", len(payload) + 4, op) + payload


class MazeTraceTest(unittest.TestCase):
    def test_only_complete_frames_expand_lists(self):
        def glx(minor, *args):
            return request(149, minor, struct.pack(">" + "I" * (len(args) + 1), 23, *args))

        def drawing(commands):
            return request(149, 1, struct.pack(">I", 23) + commands)

        setup = b"B\0\0\x0b" + bytes(8)
        query = request(98, 0, b"\0\3\0\0GLX\0")
        reply = bytes.fromhex("01000001000000000195") + bytes(22)
        quad = render(4, struct.pack(">I", 7))
        for x, y in ((0, 0), (1, 0), (1, 1), (0, 1)):
            quad += render(70, struct.pack(">fff", x, y, 0))
        quad += render(23)
        commands = render(139, struct.pack(">I", 0xB71)) + render(164, struct.pack(">I", 0x203))
        define = glx(101, 42, 0x1301) + drawing(quad) + glx(102)
        swap = glx(11, 24)
        call = drawing(render(1, struct.pack(">I", 42)))
        # A partial frame precedes the first marked swap. Split the call across
        # two writes. The last swap starts at the exclusive end marker.
        raw = record(setup + query, 1, 0) + record(reply, 0, 0)
        raw += record(drawing(commands) + define, 1, 1)
        begin = len(raw)
        raw += record(swap, 1, 2) + record(call[:10], 1, 3) + record(call[10:] + swap, 1, 4)
        end = len(raw)
        raw += record(swap, 1, 9)
        result = trace.summarize(raw, begin, end)
        self.assertEqual((result["frames"], result["median swap interval ms"]), (1, 2000))
        counts = result["profiles"][0]["counts"]
        self.assertEqual(counts["depth LEQUAL"], 2)
        self.assertEqual(counts["vertices"], 4)
        self.assertEqual(counts["quads"], 1)
        self.assertEqual(counts["textured or blended"], 0)

    def test_replay_replaces_drawable_and_context_and_delimits_one_frame(self):
        tag = 0x00400055
        window = 0x00400042
        visual = 0x295
        create = request(155, 3, struct.pack(">IIII", tag, visual, 0, 0))
        swap = request(155, 11, struct.pack(">II", tag, window))
        commands = render(1, struct.pack(">I", 3))
        draw = request(155, 1, struct.pack(">I", tag) + commands)
        stream = [(0, 0, 3, create), (20, 1, 11, swap), (36, 2, 1, draw),
                  (80, 3, 11, swap)]
        frame = trace.replay_frame(stream, 20, 90, frame=1)
        self.assertEqual(frame, struct.pack(">IIIII", visual, 11, 0, 0, 0)
                         + struct.pack(">II", 1, len(commands)) + commands
                         + struct.pack(">II", 11, 0))
        with self.assertRaisesRegex(ValueError, "ended"):
            trace.replay_frame(stream, 20, 80, frame=1)
        mutation = (40, 2, 103, request(155, 103, struct.pack(">III", tag, 3, 1)))
        with self.assertRaisesRegex(ValueError, "changing display lists"):
            trace.replay_frame(stream[:3] + [mutation] + stream[3:], 20, 90, frame=1)

    def test_unknown_drawing_command_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "opcode"):
            trace.MazeContext().execute(193, b"")  # DrawArrays needs its own decoder.
