#!/usr/bin/env python3
"""Summarize one SGI Maze client's big-endian GLX stream from an Indy ktrace."""
import argparse
from bisect import bisect_right
from collections import Counter
import json
import os
from pathlib import Path
from statistics import median
import struct


def u32(data, offset=0):
    return struct.unpack_from(">I", data, offset)[0]


def socket_io(raw):
    """NetBSD sgimips LP64 ktrace v2, KTR_GENIO from one big-endian X client."""
    socket = None
    records = []
    offset = 0
    while offset < len(raw):
        length, version, kind, pid = struct.unpack_from(">IHHI", raw, offset)
        end = offset + 56 + length
        if version != 2 or kind != 4 or length < 8 or end > len(raw):
            raise ValueError(f"Unexpected ktrace record at {offset}")
        fd, direction = struct.unpack_from(">II", raw, offset + 56)
        data = raw[offset + 64:end]
        if direction == 1 and data[:1] == b"B" and data[2:6] == b"\x00\x0b\x00\x00":
            if socket is not None:
                raise ValueError("Expected one X11 connection")
            socket = (pid, fd)
        if socket == (pid, fd):
            sec, ns = struct.unpack_from(">qq", raw, offset + 32)
            records.append((offset, sec * 10**9 + ns, direction, data))
        offset = end
    if not records:
        raise ValueError("Missing big-endian X11 connection setup")
    return records


def requests(records):
    writes = [(offset, time, data) for offset, time, rw, data in records if rw == 1 and data]
    ends = []
    total = 0
    for _, _, data in writes:
        total += len(data)
        ends.append(total)
    wire = b"".join(data for _, _, data in writes)
    name, auth = struct.unpack_from(">HH", wire, 6)
    pos = 12 + ((name + 3) & ~3) + ((auth + 3) & ~3)
    seq = 0
    glx = None
    while pos < len(wire):
        major, minor, words = struct.unpack_from(">BBH", wire, pos)
        end = pos + 4 * words
        if not words or end > len(wire):
            raise ValueError(f"Unsupported or truncated X request at byte {pos}")
        req = wire[pos:end]
        seq += 1
        offset, time, _ = writes[bisect_right(ends, end - 1)]
        if major == 98 and req[4:6] == b"\x00\x03" and req[8:11] == b"GLX":
            # This SGI Xlib reads the QueryExtension reply as one 32-byte record.
            replies = [b[9] for p, _, rw, b in records if p > offset and rw == 0
                       and len(b) == 32 and b[:1] == b"\x01" and b[2:8] == struct.pack(">HI", seq, 0)
                       and b[8] == 1]
            if len(replies) != 1:
                raise ValueError("Cannot identify GLX QueryExtension reply")
            glx = replies[0]
        if major == glx:
            yield offset, time, minor, req
        pos = end
    if glx is None:
        raise ValueError("Missing GLX extension query")


class MazeContext:
    """Track only the fixed-function operations present in these two captures."""

    def __init__(self):
        self.lists = {}
        self.compiling = None
        self.enabled = set()
        self.normal = (0., 0., 1.)
        self.primitive = None
        self.vertices = []
        self.depth_func = 0x0201  # GL_LESS
        self.buffer = 0x0405  # GL_BACK for this double-buffered visual
        self.counts = Counter()

    def render(self, op, data):
        if self.compiling is not None:
            self.lists[self.compiling].append((op, data))
        self.execute(op, data)

    def execute(self, op, data):
        if op == 1:  # CallList
            for child, args in self.lists[u32(data)]:
                self.execute(child, args)
        elif op == 4:  # Begin
            mode = u32(data)
            if self.primitive is not None or mode not in (5, 7):
                raise ValueError(f"Unexpected glBegin mode {mode}")
            self.primitive = mode
            self.vertices = []
        elif op == 30:  # Normal3fv
            self.normal = struct.unpack(">fff", data)
        elif op == 70:  # Vertex3fv
            if self.primitive is None:
                raise ValueError("Vertex outside glBegin")
            self.vertices.append((struct.unpack(">fff", data), self.normal))
        elif op == 23:  # End
            self.end_primitive()
        elif op == 138:
            self.enabled.discard(u32(data))
        elif op == 139:
            self.enabled.add(u32(data))
        elif op == 164:
            self.depth_func = u32(data)
        elif op == 126:
            self.buffer = u32(data)
        # These change attributes, transforms, viewport or clear state. None
        # changes the primitive counts or enable flags reported below.
        elif op not in (19, 86, 87, 96, 97, 103, 127, 130, 171, 177, 179,
                        183, 184, 186, 190, 191):
            raise ValueError(f"Unaccounted GLX render opcode {op}")

    def end_primitive(self):
        v = self.vertices
        if self.primitive == 5:  # GL_TRIANGLE_STRIP
            self.counts["triangle strips"] += 1
            triangles = (v[i:i + 3] for i in range(len(v) - 2))
        elif self.primitive == 7 and len(v) % 4 == 0:  # GL_QUADS
            self.counts["quads"] += len(v) // 4
            triangles = ([v[i], v[i + j], v[i + j + 1]] for i in range(0, len(v), 4) for j in (1, 2))
        else:
            raise ValueError("Unexpected or incomplete glBegin/glEnd primitive")
        self.counts["vertices"] += len(v)
        for tri in triangles:
            self.counts["assembled triangles"] += 1
            if len({point for point, _ in tri}) < 3:
                self.counts["repeated-position triangles"] += 1
            uniform_normal = len({normal for _, normal in tri}) == 1
            if uniform_normal:
                self.counts["uniform-normal triangles"] += 1
            if self.depth_func == 0x203 and 0xB71 in self.enabled:
                self.counts["depth LEQUAL"] += 1
            if {0xB50, 0x4000} <= self.enabled:
                self.counts["lighting and light 0"] += 1
                if uniform_normal:
                    self.counts["lit with uniform normal"] += 1
            self.counts["textured or blended"] += bool(
                self.enabled & {0xDE0, 0xDE1, 0x806F, 0x8513, 0xBE2})
            if self.buffer == 0x405:
                self.counts["draw to back"] += 1
        self.primitive = None


def summarize(raw, begin, end):
    ctx = MazeContext()
    tag = None
    last_swap = None
    durations = []
    profiles = Counter()
    for offset, time, op, req in requests(socket_io(raw)):
        if offset >= end:
            break
        if op == 3 and tag is not None:  # CreateContext
            raise ValueError("Expected one Maze context")
        if op in (1, 11, 101, 102, 103):
            if tag is not None and tag != u32(req, 4):
                raise ValueError("Unexpected context switch")
            tag = u32(req, 4)
        if op == 1:  # Render
            i = 8
            while i < len(req):
                size, render_op = struct.unpack_from(">HH", req, i)
                if size < 4 or size % 4 or i + size > len(req):
                    raise ValueError("Malformed GLX Render command")
                ctx.render(render_op, req[i + 4:i + size])
                i += size
        elif op == 101:  # NewList
            if u32(req, 12) != 0x1301 or ctx.compiling is not None:
                raise ValueError("Expected GL_COMPILE_AND_EXECUTE")
            ctx.compiling = u32(req, 8)
            ctx.lists[ctx.compiling] = []
        elif op == 102:
            ctx.compiling = None
        elif op == 103:  # DeleteLists
            first, count = struct.unpack_from(">II", req, 8)
            for name in range(first, first + count):
                ctx.lists.pop(name, None)
        elif op == 11:  # SwapBuffers
            if last_swap is not None and begin <= last_swap[0]:
                profiles[tuple(sorted(ctx.counts.items()))] += 1
                durations.append((time - last_swap[1]) / 10**6)
            last_swap = offset, time
            ctx.counts.clear()
        elif op == 17:
            if u32(req, 4) != 65537:  # MakeCurrentReadSGI
                raise ValueError("Unexpected GLX vendor request")
        elif op not in (3, 6, 7, 14, 19, 20, 21, 104, 112, 117, 129, 142):
            raise ValueError(f"Unaccounted GLX request {op}")
    if not durations:
        raise ValueError("No complete swap intervals inside drag markers")
    return {"frames": len(durations), "median swap interval ms": round(median(durations), 1),
            "profiles": [{"frames": n, "counts": dict(counts)} for counts, n in profiles.most_common()]}


def replay_frame(stream, begin, end, frame=10):
    """Emit setup plus one repeatable, mid-drag frame for the big-endian Indy."""
    output = bytearray()
    swaps = 0
    visual = None
    for offset, _, op, req in stream:
        if offset >= end:
            break
        if op == 3:  # CreateContext
            if visual is not None:
                raise ValueError("Expected one GLX context")
            visual = u32(req, 8)
            output.extend(struct.pack(">I", visual))
        elif op in (1, 11, 101, 102, 103, 104):
            if visual is None or (swaps == frame and op not in (1, 11)):
                raise ValueError("Frame depends on changing display lists")
            # Substitute the replay client's context tag and window. The
            # Render payload is already in the Indy server's byte order.
            payload = b"" if op == 11 else req[8:]
            output.extend(struct.pack(">II", op, len(payload)))
            output.extend(payload)
            if op == 11 and offset >= begin:
                swaps += 1
                if swaps > frame:
                    return output
                if swaps == frame:
                    output.extend(bytes(8))  # start of repeatable frame
    raise ValueError("Trace ended before the requested frame")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ktrace", type=Path)
    parser.add_argument("markers", type=Path)
    parser.add_argument("--replay", type=Path,
                        help="also export one private frame for maze-replay on the Indy")
    args = parser.parse_args()
    markers = dict(line.split() for line in args.markers.read_text().splitlines() if line.startswith("drag_"))
    raw = args.ktrace.read_bytes()
    begin, end = int(markers["drag_begin"]), int(markers["drag_end"])
    print(json.dumps(summarize(raw, begin, end), indent=2))
    if args.replay:
        frame = replay_frame(requests(socket_io(raw)), begin, end)
        fd = os.open(args.replay, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
        with os.fdopen(fd, "wb") as out:
            out.write(frame)
