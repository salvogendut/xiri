"""XIO option, field parity and format checks for the Octane video lab."""
from io import BytesIO
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import tomllib
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
LAB = ROOT / 'lab/ip30-impact'
with patch.object(sys, 'path', [str(LAB), str(ROOT / 'scripts'), *sys.path]):
    evo = runpy.run_path(str(LAB / 'evo_capture.py'))


def field_row(phase, width):
    """Build the 720 input samples, averaging the last two of every nine for 640."""
    luma = bytes((x + phase) & 255 for x in range(720))
    if width == 640:
        out = bytearray()
        for i in range(0, 720, 9):
            out.extend(luma[i:i + 7])
            out.append((luma[i + 7] + luma[i + 8] + 1) // 2)
        luma = out
    return bytes(c for y in luma for c in (128, y))


def frame(width, height, phase, *, swap=False):
    bars = b''.join(bytes(bar) * (width // 16) for bar in evo['BARS'])
    first, second = field_row(phase, width), field_row(phase + 1, width)
    pair = first + second if swap else second + first
    return bars * 324 + pair * ((height - 324) // 2)


class PersonalVideoTests(unittest.TestCase):
    def test_only_the_synthetic_source_and_disposable_disk(self):
        for board in ('solidimpact', 'highimpact'):
            for present in (False, True):
                cfg = tomllib.loads(evo['config'](board, present))
                self.assertEqual(cfg['graphics']['board'], board)
                self.assertTrue(cfg['scsi']['1']['overlay'])
                if not present:
                    self.assertNotIn('devices', cfg)
                    self.assertEqual(list(cfg['scsi']), ['1'])
                    continue
                self.assertTrue(cfg['scsi']['2']['scratch'])
                self.assertEqual(cfg['scsi']['2']['path'], 'capture.raw')
                self.assertTrue(cfg['scsi']['3']['cdrom'])
                card, camera = cfg['devices']
                self.assertEqual(card, {'type': 'personal_video', 'at': 'slot_b'})
                self.assertEqual(camera, {'type': 'camera', 'at': 'slot_b/video',
                                          'backend': 'test_pattern', 'standard': 'ntsc'})

    def test_native_size_and_square_pixels_across_phase_wrap(self):
        for w, h in ((720, 486), (640, 480), (640, 486)):
            data = BytesIO(frame(w, h, 255) + frame(w, h, 1))
            checks = evo['check_stream'](data, w, h, 2)
            self.assertEqual(checks['field_phases'], [255, 1])
            self.assertEqual(checks['bytes_per_frame'], 2 * w * h)
            self.assertEqual(data.read(), b'')

    def test_refuse_corrupt_fields_incomplete_reads_and_frozen_video(self):
        for w, h in ((720, 486), (640, 480), (640, 486)):
            first, second = frame(w, h, 9), frame(w, h, 11)
            for faulty in (first, second[:-1], second[:-2] + b'\\0\\0',
                           bytes(4096) + second[4096:], frame(w, h, 11, swap=True)):
                with self.assertRaises(ValueError):
                    evo['check_stream'](BytesIO(first + faulty), w, h, 2)


class EvoDistributionTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'), 'requires a host C compiler')
    def test_device_lifetime_and_owner_across_dispatch(self):
        src = ROOT / 'runtime/libexec'
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / 'dispatcher'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-I', src,
                            LAB / 'evo-service-test.c', src / 'videod-evo.c', '-o', binary],
                           check=True)
            subprocess.run([binary], check=True, cwd=tmp)

    def test_only_the_five_matching_files_in_the_optional_supplement(self):
        plan = '6.5.30f-ip30.video'
        files = ROOT / 'packaging/xiriprep'
        entries = [line.split('|') for line in (files / 'plans' / plan).read_text().splitlines()]
        self.assertEqual(len(entries), 5)
        self.assertEqual({row[2] for row in entries}, {
            '/usr/etc/videod', '/usr/sbin/vlinfo', '/usr/sbin/vidtomem',
            '/usr/lib32/dmedia/video/evo.so', '/usr/sbin/genDeviceIcons'})
        service = (ROOT / 'runtime/rc.d/xiri_videod').read_text()
        for kind, mode, path, target, digest in entries:
            self.assertEqual((kind, mode, target), ('f', '0555', ''))
            self.assertRegex(digest, r'^[0-9a-f]{64}$')
            if path.endswith(('/videod', '/evo.so')):
                self.assertIn(digest, service)
        with patch.object(sys, 'path', [str(ROOT / 'scripts'), *sys.path]):
            from xiri_lab.native_sources import RECIPE
            from xiri_lab.native_iso import DONOR_FILES
        self.assertIn('packaging/xiriprep/plans/' + plan, RECIPE)
        self.assertIn('usr/local/share/xiri/plans/' + plan, DONOR_FILES)
        self.assertIn('plans/' + plan, (files / 'CMakeLists.txt').read_text())

    def test_evo_preview_needs_motion_below_all_324_static_rows(self):
        try:
            from PIL import Image
        except ImportError:
            self.skipTest('the preview check requires Pillow')
        preview = runpy.run_path(str(ROOT / 'lab/sgi-video/compare-preview.py'))
        measure = preview['measure']
        first = Image.new('RGB', (640, 486))
        for start, end in [(324, 486), (323, 486), (324, 485), (324, 324)]:
            last = first.copy()
            last.paste('white', (0, start, 640, end))
            with patch.dict(measure.__globals__, read_window=lambda image, *_: image):
                if (start, end) == (324, 486):
                    _, pixels = measure([first, last], (0, 0), evo_width=640)
                    self.assertEqual(pixels, 640 * 162)
                else:
                    with self.assertRaises(ValueError):
                        measure([first, last], (0, 0), evo_width=640)
