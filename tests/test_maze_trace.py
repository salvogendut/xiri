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

    def test_unknown_drawing_command_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "opcode"):
            trace.MazeContext().execute(193, b"")  # DrawArrays needs its own decoder.
