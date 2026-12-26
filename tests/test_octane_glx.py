"""Guard the private IMPACT overlay and its host-side qualification."""
import hashlib
from importlib.util import find_spec
import json
from pathlib import Path
import runpy
from shutil import which
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch


ROOT = Path(__file__).resolve().parents[1]
LAB = ROOT / 'lab/ip30-impact'
with patch.object(sys, 'path', [str(ROOT/'scripts'), *sys.path]):
    MEDIA = runpy.run_path(str(LAB/'graphics_media.py'))


@unittest.skipUnless(which('cc'), 'GLX checks need a host C compiler')
class VectorDispatchTests(unittest.TestCase):
    def run_check(self, name):
        with TemporaryDirectory() as work:
            program = Path(work) / name
            subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                            ROOT/f'lab/impact-glx/{name}.c', '-o', program], check=True)
            subprocess.run([program], check=True)

    def test_compiled_geometry_clip_bounds(self):
        self.run_check('check-bounds')

    def test_exact_native_lengths_and_swapped_fallback(self):
        self.run_check('check-dispatch')

    def test_impact_color_packing_and_clip_boundaries(self):
        self.run_check('check-words')

    def test_strip_restart_boundaries_and_fallback(self):
        self.run_check('check-strips')

    def test_demo_display_selection_and_fallback(self):
        # Exercise the actual launcher without a running X server, a vendor
        # executable or host X11 development headers.
        with TemporaryDirectory() as work:
            src = Path(work)
            (src/'X11').mkdir()
            (src/'X11/Xlib.h').write_text("""
typedef struct { int unused; } Display;
Display *XOpenDisplay(const char *);
int XCloseDisplay(Display *);
""")
            (src/'check.c').write_text("""
#include <assert.h>
#define main demo_main
#define getprogname test_progname
const char *test_progname(void) { return "OctaneIntro"; }
#include "launch-demo.c"
#undef main

static int allowed, opens, closes;
static Display connection;
Display *XOpenDisplay(const char *name) {
    assert(!strcmp(name, "unix/:0"));
    opens++;
    return allowed ? &connection : NULL;
}
int XCloseDisplay(Display *d) {
    assert(d == &connection);
    closes++;
    return 0;
}
static void check(const char *before, const char *after, int expected) {
    assert(!setenv("DISPLAY", before, 1));
    opens = closes = 0;
    local_display();
    assert(!strcmp(getenv("DISPLAY"), after));
    assert(opens == expected && closes == (allowed && opens));
}
int main(void) {
    const char *tcp = "127.0.0.1:0";
    check(tcp, tcp, 0);
    assert(!setenv("XIRI_SESSION_DIR", "/example", 1));
    check(tcp, tcp, 1);
    allowed = 1;
    check(tcp, "unix:0", 1);
    check("127.0.0.1:0.0", "unix:0", 1);
    check("127.0.0.1:0.1", "127.0.0.1:0.1", 0);
    check("localhost:10.0", "localhost:10.0", 0);
    check("unix:0", "unix:0", 0);
    assert(!setenv("XIRI_GLX_KEEP_DISPLAY", "1", 1));
    check(tcp, tcp, 0);
    return 0;
}
""")
            program = src/'check'
            subprocess.run(['cc', '-std=c99', '-D_POSIX_C_SOURCE=200809L',
                            '-Wall', '-Wextra', '-Werror', '-I', src,
                            '-I', ROOT/'lab/impact-glx', src/'check.c',
                            '-o', program], check=True)
            subprocess.run([program], env={}, check=True)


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
        for name in (*MEDIA['MODULES'], 'checks/glx-timing', 'checks/launch-demo'):
            self.component(name)

    def component(self, name):
        path = self.bundle/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(name.encode())
        with self.sums.open('a') as f:
            f.write(f"{MEDIA['sha256'](path)}  {name}\n")
        return path

    def prepare(self, **kw):
        return MEDIA['prepare_graphics'](self.disk, 'solidimpact', self.bundle, **kw)

    @unittest.skipUnless(which('true') and which('false'), 'needs POSIX true and false')
    def test_staging_failure_identifies_the_disc_and_removes_partial_output(self):
        output = self.root/'vendor'
        before = set(self.root.iterdir())
        for program, message in [('false', 'Instigator exit 1'), ('true', 'iconv_comp')]:
            with self.subTest(program=program):
                result = subprocess.run(
                    [sys.executable, LAB.parent/'impact-glx/stage-demos.py',
                     '--release', '6.5.30', '--instigator', which(program),
                     '--foundation1', self.disk, '--overlay1', self.disk,
                     '--overlay3', self.disk, '--output', output],
                    text=True, capture_output=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn('foundation1', result.stderr)
                self.assertIn(self.disk.name, result.stderr)
                self.assertIn(message, result.stderr)
                self.assertNotIn('Traceback', result.stderr)
                self.assertEqual(set(self.root.iterdir()), before)

    def test_native_overlay_has_no_vendor_files(self):
        (self.bundle/'other').write_bytes(b'not a module')
        self.assertEqual(set(self.prepare()), {'Xorg', 'libglx.so.0',
                                              'impact/install.sh', 'impact/xorg-impact',
                                              'impact/libglx.so', 'impact/swrast_dri.so',
                                              'impact/wsfb_drv.so'})

    def test_packed_depth_probe_required_only_on_check_media(self):
        for name in ('glx-color', 'glx-depth32', 'glx-mixed', 'glx-rows',
                     'glx-materials', 'window-cycle'):
            self.component('checks/' + name)
        with self.assertRaisesRegex(ValueError, 'glx-packed'):
            MEDIA['bundle_files'](self.bundle, tests=True)
        path = self.component('checks/glx-packed')
        with self.assertRaisesRegex(ValueError, 'gamma-ramp'):
            MEDIA['bundle_files'](self.bundle, tests=True)
        ramp = self.component('checks/gamma-ramp')
        files = MEDIA['bundle_files'](self.bundle, tests=True)
        self.assertEqual(files['impact/glx-packed'], path)
        self.assertEqual(files['impact/gamma-ramp'], ramp)
        self.assertNotIn('impact/glx-packed', self.prepare())
        self.assertNotIn('impact/gamma-ramp', self.prepare())
        path.write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'glx-packed'):
            MEDIA['bundle_files'](self.bundle, tests=True)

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

    def test_disc_layout_and_distinct_performer_libraries(self):
        layers = MEDIA['demo_layers']
        earlier = layers('6.5.22', False)
        later = layers('6.5.30', True)
        self.assertNotIn('octane', earlier)
        self.assertNotIn('overlay2', later)
        self.assertIn('usr/lib32/libpf.so.7', earlier['overlay3'])
        self.assertNotIn('usr/lib32/libpf.so.9', earlier['overlay3'])
        self.assertIn('usr/lib32/libpf.so.9', later['overlay3'])
        self.assertNotIn('usr/lib32/libpf.so.7', later['overlay3'])
        for group in (earlier['overlay2'], later['overlay3']):
            self.assertIn('usr/demos/Inventor/maze', group)
            self.assertIn('usr/demos/Inventor/SceneViewer', group)
        for layer in (earlier, later):
            names = [name for files in layer.values() for name in files]
            self.assertEqual(len(names), len(set(names)))
            for name in names:
                self.assertRegex(name, r'^usr/[A-Za-z0-9._/-]+$')
                self.assertNotIn('..', Path(name).parts)
            for files in layer.values():
                for digest in files.values():
                    self.assertRegex(digest, r'^[0-9a-f]{64}$')

    def test_optional_disc_must_be_complete_and_match_the_profile(self):
        vendor = self.root/'vendor'
        profiles = json.loads((MEDIA['LAB']/'maze.json').read_text())
        profile = json.loads((MEDIA['LAB']/'demos.json').read_text())

        def fixture(name):
            path = vendor/name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
            return MEDIA['sha256'](path)

        for group in [profiles['6.5.22'], *profile.values()]:
            for name in group:
                group[name] = fixture(name)
        (self.root/'maze.json').write_text(json.dumps(profiles))
        (self.root/'demos.json').write_text(json.dumps(profile))
        extra = 'usr/demos/OCTANE/unrelated'
        fixture(extra)
        with patch.dict(MEDIA['prepare_graphics'].__globals__, LAB=self.root):
            files = self.prepare(demos=vendor)
            self.assertIn('impact/launch-demo', files)
            self.assertNotIn('demos/' + extra, files)
            self.assertNotIn('demos/usr/lib32/libpf.so.9', files)
            self.assertIn('demos/usr/lib32/libpf.so.7', files)
            sphere = vendor/'usr/demos/OCTANE2/Sphere/sphere_demo'
            sphere.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError, 'sphere_demo'):
                self.prepare(demos=vendor)
            sphere.unlink()
            with self.assertRaisesRegex(ValueError, 'sphere_demo'):
                self.prepare(demos=vendor)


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
    def test_winterm_focus_accepts_both_window_heights(self):
        from PIL import Image, ImageDraw

        with patch.object(sys, 'path', [str(ROOT/'scripts'), *sys.path]):
            focus = runpy.run_path(str(LAB/'xdm_login.py'))['focus_terminal']
        for y in (16, 28):
            frame = Image.new('RGB', (1280, 1024), (0, 0, 62))
            ImageDraw.Draw(frame).rectangle((600, y, 745, y+15), fill=(196, 192, 168))
            lab = Mock()
            focus(lab, '4Dwm', lambda: frame)
            lab.monitor_command.assert_not_called()

    def test_winterm_focus_retries_a_missed_click_and_keeps_active_window(self):
        with patch.object(sys, 'path', [str(ROOT/'scripts'), *sys.path]):
            focus = runpy.run_path(str(LAB/'xdm_login.py'))['focus_terminal']
        lab, image = Mock(), Mock()
        inactive, active = (168, 168, 168), (196, 192, 168)
        image.getpixel.side_effect = [inactive] * 6 + [active, active]
        with patch('time.sleep'):
            focus(lab, '4Dwm', lambda: image)
            self.assertEqual(lab.monitor_command.call_count, 8)
            lab.monitor_command.reset_mock()
            focus(lab, '4Dwm', lambda: image)
            lab.monitor_command.assert_not_called()
            image.getpixel.side_effect = None
            image.getpixel.return_value = inactive
            with self.assertRaisesRegex(TimeoutError, 'keyboard focus'):
                focus(lab, '4Dwm', lambda: image)

    def test_demo_lookup_retries_transient_incomplete_and_hidden_windows(self):
        lookup = runpy.run_path(str(LAB/'demo_check.py'))['demo_window']
        guest = Mock()
        mapped = ('xwininfo: Window id: 0x160001d "OpenGL Performer [pipe 0]"\n'
                  '  Absolute upper-left X:  8\n  Absolute upper-left Y:  536\n'
                  '  Map State: IsViewable\n')
        guest.read_text.side_effect = [
            '',  # A temporary window disappeared during the tree query.
            mapped.replace('IsViewable', 'IsUnMapped'),
            mapped.replace('OpenGL Performer', 'Unrelated'),
            mapped.replace('upper-left Y', 'upper-left X'),
            mapped,
        ]
        with patch('time.sleep'):
            self.assertEqual(lookup(guest, 'perfly'), ('0x160001d', 8, 536))
        self.assertEqual(guest.read_text.call_count, 5)
        with self.assertRaisesRegex(TimeoutError, 'perfly'):
            lookup(guest, 'perfly', timeout=0)

    def timing(self):
        with patch.object(sys, 'path', [str(LAB), str(ROOT/'scripts'), *sys.path]):
            return runpy.run_path(str(LAB/'measure-texture.py'))

    def test_xdm_restart_uses_the_display_lock_owner(self):
        guest = Mock()
        self.timing()['saver'].desktop.greeter(guest)
        command = guest.command.call_args.args[0].replace('/tmp/.X0-lock', './lock')
        script = 'ps() { cat processes; }\n' + command + ' && printf "%s" "$XAUTHORITY"'
        with TemporaryDirectory() as work:
            root = Path(work)
            (root/'lock').write_text('      1242\n')
            for name in ('active', 'child'):
                (root/name).write_text('test fixture\n')
            for server in ('X', 'Xorg'):
                (root/'processes').write_text(
                    ' PID COMMAND\n'
                    f' 300 /usr/X11R7/bin/{server} :0 -auth child\n'
                    f'1242 /usr/X11R7/bin/{server} :0 -nolisten tcp -auth active\n'
                    f'2000 /usr/X11R7/bin/{server} :0 -auth child\n')
                self.assertEqual(subprocess.check_output(
                    ['sh', '-c', script], cwd=root, text=True), 'active')
            (root/'lock').write_text('9999\n')
            self.assertNotEqual(subprocess.run(['sh', '-c', script], cwd=root).returncode, 0)

    def test_shuttle_paths_keep_the_observer_clear(self):
        step = self.timing()['shuttle_step']
        for path, period in (('sweep', 24), ('slow', 48), ('orbit', 24)):
            x, y = 395, 192
            for i in range(period):
                dx, dy = step(path, i)
                self.assertEqual(step(path, i+period), (dx, dy))
                if path == 'orbit':
                    self.assertTrue(3 <= (dx*dx + dy*dy)**.5 <= 5)
                else:
                    size = 4 if path == 'sweep' else 2
                    self.assertEqual((dx, dy), (size if i < period//2 else -size, 0))
                x, y = x+dx, y+dy
                self.assertTrue(375 < x < 450 and 0 < y < 360)
            self.assertEqual((x, y), (395, 192))
        with self.assertRaises(ValueError):
            step('unknown', 0)

    def test_gaps_ignore_warmup_one_poll_changes_and_partial_endpoints(self):
        measure = self.timing()['visible_rgb']
        with TemporaryDirectory() as work:
            path = Path(work)/'observed'
            # The first confirmed image sets the baseline. The next three
            # changes give two complete gaps of 250 and 350 ms.
            samples = [(100, 8), (900, 8), (1010, 1), (1020, 1),
                       (1290, 2), (1300, 2), (1400, 4), (1540, 3),
                       (1550, 3), (1890, 5), (1900, 5), (2010, 6)]
            path.write_text('us hash red green blue\n' + ''.join(
                f'{ms*1000} {n:016x} 0 0 50\n' for ms, n in samples))
            motion = measure(path, seconds=1, warmup=1, minimum=0, report_span=True)
            self.assertEqual(motion['changes'], 3)
            self.assertEqual(motion['gaps'], dict(count=2, median_ms=300,
                             p95_ms=350, longest_ms=350, over_250ms_end_us=[900000]))

    def test_texture_input_stays_outside_observed_region_and_checks_replies(self):
        drag = self.timing()['drag']
        lab = Mock()
        lab.monitor.getsockopt.return_value = 0
        ack = 'PS/2: mouse 4 0 buttons 1 (1 packets)\r\n> '
        for replies, valid in (([ack*7, ack*17], True), ([ack*23, 'failed'], False)):
            lab.monitor.reset_mock()
            lab.monitor_reply.side_effect = replies
            with patch('time.sleep'), patch('time.monotonic', side_effect=[0]*25 + [1]):
                if valid:
                    self.assertEqual(drag(lab, rate=24, seconds=1), 24)
                else:
                    with self.assertRaisesRegex(ValueError, 'PS/2'):
                        drag(lab, rate=24, seconds=1)
            self.assertEqual(lab.monitor.setsockopt.call_args.args[-1], 0)
            x = 380
            for call in lab.monitor.sendall.call_args_list:
                x += int(call.args[0].split()[2])
                self.assertTrue(360 < x < 450)
            self.assertEqual(x, 380)

    def test_scene_requires_an_unambiguous_local_display_when_requested(self):
        timing = self.timing()
        check, display = timing['check_scene_counters'], timing['demo_display']
        guest = Mock()
        scene = dict(ge={'textured': 0})
        result = dict(board='solidimpact', scenes={'Shuttle': scene})
        for output in ('loopback', '', 'unix\nunix'):
            guest.read_text.return_value = output
            scene['display'] = display(guest, 'Shuttle')
            check(result, False)
            with self.assertRaisesRegex(ValueError, 'Shuttle.*local display'):
                check(result, False, require_local=True)
        guest.read_text.return_value = 'unix\n'
        scene['display'] = display(guest, 'OctaneIntro')
        check(result, False, require_local=True)

    def test_repeat_intro_rejects_an_xorg_restart_and_keeps_each_result(self):
        timing = self.timing()
        reopen = timing['reopen_demo']
        guest = Mock()
        memory = '4 67840 45670'
        guest.read_text.side_effect = [memory] * 3 + ['8 67840 45670']
        run = dict(display='unix', open=dict(pid=4), ge={'textured': 0})
        with TemporaryDirectory() as work, patch.dict(
                reopen.__globals__, measure_scene=Mock(side_effect=lambda *a, **k: run.copy())), \
                patch('builtins.print'):
            result = reopen(guest, Path(work), 0, 0, (0, 0), False, 2, 'OctaneIntro')
            self.assertEqual(list(result['scenes']), ['OctaneIntro-01', 'OctaneIntro-02'])
            self.assertEqual(result['scenes']['OctaneIntro-02']['closed']['virtual_kib'], 67840)
            with self.assertRaisesRegex(ValueError, 'Xorg restarted'):
                guest.read_text.side_effect = [memory, '8 67840 45670']
                reopen(guest, Path(work)/'OctaneIntro-01', 0, 0, (0, 0), False, 2, 'OctaneIntro')

    def test_repeated_shuttle_uses_its_own_window_and_process(self):
        reopen = self.timing()['reopen_demo']
        guest = Mock()
        guest.read_text.return_value = '7 57000 32840'
        def draw(*args, **kwargs):
            self.assertEqual(args[3], 'Shuttle')
            self.assertTrue(kwargs['disconnect'])
            return dict(open=dict(pid=7), display='unix')
        with TemporaryDirectory() as work, patch.dict(
                reopen.__globals__, measure_scene=draw), patch('builtins.print'):
            result = reopen(guest, Path(work), 0, 0, (0, 0), False, 2, 'Shuttle')
        self.assertEqual(list(result['scenes']), ['Shuttle-01', 'Shuttle-02'])
        guest.wait_for.assert_called_with("! pgrep -u xiritest '^shuttle$'", 30)

    def test_every_shuttle_launch_must_use_lists_when_requested(self):
        check = self.timing()['check_scene_counters']
        ge = dict(frames=20, triangles=24000, blended=12, textured=1722,
                  builds=3, plays=17, listed=1024, lit=2048)
        scenes = {f'Shuttle-{i:02}': dict(ge=ge.copy()) for i in range(1, 4)}
        result = dict(board='highimpact', scenes=scenes)
        check(result, True, require_lists=True)
        scenes['Shuttle-02']['ge']['plays'] = 1
        with self.assertRaisesRegex(ValueError, 'compiled geometry'):
            check(result, True, require_lists=True)
        check(result, True)
        scenes['Shuttle-02']['ge']['lit'] = 0
        with self.assertRaisesRegex(ValueError, 'Shuttle-02.*lighting'):
            check(result, True)

    def test_closed_rss_uses_baseline_and_checks_intermediate_peaks(self):
        check = self.timing()['check_closed_rss']
        result = dict(initial=dict(resident_kib=32000), scenes={
            'Shuttle-01': dict(open=dict(resident_kib=90000), closed=dict(resident_kib=33024)),
            'Shuttle-02': dict(open=dict(resident_kib=90000), closed=dict(resident_kib=32000))})
        check(result, 1)
        result['scenes']['Shuttle-01']['closed']['resident_kib'] += 1
        with self.assertRaisesRegex(ValueError, '1025 KiB.*Shuttle-01'):
            check(result, 1)

    def test_stock_reopen_waits_for_a_real_frame_but_still_rejects_stalls(self):
        sample = self.timing()['disconnect_motion']
        snapshot = Mock(side_effect=['same', 'moved', 'same', 'same'])
        check = Mock(side_effect=[ValueError('static'), 2345,
                                  ValueError('timeout'), ValueError('static')])
        with patch.dict(sample.__globals__, check_motion=check), patch('time.sleep') as wait, \
                patch('time.monotonic', side_effect=[0, 5, 10, 56, 70]):
            self.assertEqual(sample('Shuttle', 'first', snapshot, 32, 32, True), 2345)
            check.assert_called_with('Shuttle', 'first', 'moved', 32, 32)
            with self.assertRaisesRegex(ValueError, 'timeout'):
                sample('Shuttle', 'first', snapshot, 32, 32, True)
            with self.assertRaisesRegex(ValueError, 'static'):
                sample('Shuttle', 'first', snapshot, 32, 32, False)
            wait.assert_called_once_with(.5)

    def test_shuttle_drag_releases_button_on_error(self):
        drag = self.timing()['shuttle_drag']
        guest = Mock()
        with patch('time.sleep'):
            drag(guest)
            self.assertEqual(guest.monitor.call_count, 34)
            guest.monitor.side_effect = [None, RuntimeError('interrupted'), None]
            with self.assertRaisesRegex(RuntimeError, 'interrupted'):
                drag(guest)
        guest.monitor.assert_called_with('ps2 mouse 0 0 0')

    def test_scene_acceleration_is_checked_per_demo(self):
        check = self.timing()['check_scene_counters']
        ge = dict(frames=2, triangles=24000, blended=12, textured=1722)
        scenes = {name: dict(ge=ge.copy()) for name in ('Shuttle', 'OctaneIntro')}
        result = dict(board='highimpact', scenes=scenes)
        check(result, True)
        for scene in scenes.values():
            scene['ge'].update(lit=0, retained=0)
        with self.assertRaisesRegex(ValueError, 'GE lighting'):
            check(result, True)
        scenes['Shuttle']['ge']['lit'] = 999
        check(result, True)
        for key in ge:
            scenes['Shuttle']['ge'][key] = 0
            with self.assertRaisesRegex(ValueError, 'Shuttle'):
                check(result, True)
            check(result, False)
            scenes['Shuttle']['ge'][key] = ge[key]
        result['board'] = 'solidimpact'
        with self.assertRaisesRegex(ValueError, 'without TRAM'):
            check(result, False)
        for scene in scenes.values():
            scene['ge']['textured'] = 0
        check(result, False)

    def test_optional_ge_counters_preserve_earlier_scene_profiles(self):
        counters = self.timing()['counters']
        guest = Mock()
        values = dict(frames=2, triangles=24000, blended=12, textured=1722)
        lighting = dict(lit=21000, retained=1)
        resident = dict(lighting, deferred=2, superseded=22, downloads=3, faults=3)
        for extra in ({}, lighting, resident, dict(resident, skipped=0), dict(resident, skipped=854)):
            expected = {**values, **extra}
            guest.read_text.return_value = ''.join(
                f'hq4fb0 GE {k}    {v}   0 misc\n' for k, v in expected.items())
            self.assertEqual(counters(guest), expected)

    def test_strip_check_rejects_an_ordinary_textured_draw(self):
        check = self.timing()['check_strips']
        sample = dict(triangles=4576, lit=4320, listed=4320, textured=4320, builds=1)
        check(sample)
        for bad in ({}, dict(sample, listed=0), dict(sample, builds=0),
                    dict(sample, lit=0), dict(sample, textured=320),
                    dict(sample, triangles=0)):
            with self.assertRaisesRegex(ValueError, 'lit strips'):
                check(bad)

    def test_timing_options_require_an_appropriate_scene(self):
        main = self.timing()['main']
        program = ['measure-texture', '--emulator', '.', '--bundle', '.',
                   '--observer', '.', '--output', '.']
        for options in (['--seconds', '25'], ['--seconds', '0', '--octane-scenes'],
                        ['--seconds', '296', '--scene', 'Shuttle'],
                        ['--require-strips', '--scene', 'Shuttle'],
                        ['--cursor-motion', '--shuttle-poses'],
                        ['--drag-outside', '--scene', 'Shuttle'],
                        ['--drag-outside', '--cursor-motion', '--scene', 'OctaneIntro']):
            with self.subTest(options=options), patch.object(sys, 'argv', program + options):
                with patch('sys.stderr'), self.assertRaises(SystemExit) as exc:
                    main()
                self.assertEqual(exc.exception.code, 2)

    def test_list_replay_requires_counted_reuse(self):
        check = self.timing()['check_lists']
        sample = dict(triangles=9000, lit=8600, listed=8500, builds=1, plays=7)
        expected = dict(sample, frames=8, blended=2, textured=112, waits=0)
        guest = Mock()
        guest.read_text.return_value = ''.join(
            f'hq4fb0 GE {k}    {v}   0 misc\n' for k, v in expected.items())
        actual = self.timing()['counters'](guest)
        self.assertEqual(actual, expected)
        check(actual)
        check(dict(sample, builds=0))
        for bad in ({}, dict(sample, listed=0), dict(sample, listed=8700),
                    dict(sample, lit=9500), dict(sample, plays=1), dict(sample, plays=0)):
            with self.assertRaisesRegex(ValueError, 'compiled geometry'):
                check(bad)

    def test_shuttle_comparison_checks_the_controls_and_saved_model(self):
        from PIL import Image
        compare = runpy.run_path(str(LAB/'compare-shuttle.py'))['compare']
        with TemporaryDirectory() as work:
            left, right = Path(work)/'left', Path(work)/'right'
            scene = dict(origin=[0, 0], region=[75, 42], pose_rgb_sha256=[],
                         steps=[[i, 0] for i in range(12)])
            record = dict(irix='6.5.30', board='highimpact', scenes={'Shuttle': scene})
            left.mkdir()
            right.mkdir()
            for i, label in enumerate(['rest'] + [f'pose-{i:02}' for i in range(12)]):
                frame = Image.new('RGB', (516, 426), (i, i, i))
                model = frame.crop((75, 42, 375, 342))
                scene['pose_rgb_sha256'].append(hashlib.sha256(model.tobytes()).hexdigest())
                frame.save(left/f'Shuttle-{label}.png')
                frame.putpixel((515, 0), (255, 0, 0))  # outside the comparison area
                if label == 'rest':
                    frame.putpixel((0, 0), (1, 0, 1))
                    frame.putpixel((514, 425), (2, 0, 0))
                frame.save(right/f'Shuttle-{label}.png')
            for folder in (left, right):
                (folder/'result.json').write_text(json.dumps(record))
            result = compare(left, right)
            self.assertEqual(result['compared_pixels'], 2852070)
            self.assertEqual(result['different_pixels'], [2] + [0]*12)
            self.assertEqual(result['larger_than_one'], [1] + [0]*12)
            self.assertEqual(result['maximum_channel_differences'], [2] + [0]*12)
            frame.save(right/'Shuttle-rest.png')
            with self.assertRaisesRegex(ValueError, 'saved digest'):
                compare(left, right)
            scene['steps'][0][0] = 100
            (right/'result.json').write_text(json.dumps(record))
            with self.assertRaisesRegex(ValueError, 'mouse steps'):
                compare(left, right)

    def test_shuttle_poses_hash_only_the_model_and_release_the_mouse(self):
        from PIL import Image
        poses = self.timing()['shuttle_poses']
        guest = Mock()
        frame = Image.new('RGB', (350, 350))
        with patch('time.sleep'):
            def sample(label):
                frame.putpixel((49, 49), (len(label), 0, 0))
                if label.startswith('pose'):
                    frame.putpixel((50, 50), (int(label[-2:]), 0, 0))
                return frame

            result = poses(guest, sample, 50, 50)
            hashes = result['pose_rgb_sha256']
            self.assertEqual(len(hashes), 13)
            self.assertEqual(hashes[0], hashlib.sha256(bytes(300*300*3)).hexdigest())
            self.assertEqual(hashes[0], hashes[1])
            self.assertEqual(len(set(hashes)), 12)
            guest.monitor.assert_called_with('ps2 mouse 0 0 0')
            with self.assertRaisesRegex(ValueError, 'distinct'):
                poses(guest, lambda label: frame, 50, 50)
            broken = Mock(side_effect=[frame, OSError('capture failed')])
            guest.reset_mock()
            with self.assertRaises(OSError):
                poses(guest, broken, 50, 50)
            guest.monitor.assert_called_with('ps2 mouse 0 0 0')

    def test_shuttle_poses_retry_stale_and_partial_redraws(self):
        from PIL import Image

        guest = Mock()
        poses = self.timing()['shuttle_poses']
        frame = Image.new('RGB', (300, 300))
        # Two captures of the old pose, one partial image, then a pair
        # with the new model. Only the final pair should be reported.
        first_move = iter([0, 0, 123, 1, 1])

        def capture(label):
            number = 0 if label == 'rest' else int(label[-2:])
            if number == 1:
                number = next(first_move)
            frame.putpixel((0, 0), (number, 0, 0))
            return frame

        with patch('time.sleep'):
            result = poses(guest, capture, 0, 0)
        expected = hashlib.sha256(b'\x01' + bytes(300*300*3 - 1)).hexdigest()
        self.assertEqual(result['pose_rgb_sha256'][2], expected)
        self.assertIsNone(next(first_move, None))
        guest.monitor.assert_called_with('ps2 mouse 0 0 0')

    def test_scene_motion_requires_visible_models_and_an_interior_change(self):
        from PIL import Image

        check = self.timing()['check_motion']
        for name, origin, colour, box in (
                ('Shuttle', (32, 32), (8, 93, 97), (140, 110, 180, 150)),
                ('Shuttle', (32, 32), (33, 123, 131), (140, 110, 180, 150)),
                ('OctaneIntro', (100, 100), (150, 100, 100), (500, 400, 540, 440))):
            with self.subTest(name=name, colour=colour):
                first = Image.new('RGB', (1280, 1024), colour)
                last = first.copy()
                last.paste('white', (0, 0, 1280, 32))
                with self.assertRaisesRegex(ValueError, 'did not visibly move'):
                    check(name, first, last, *origin)
                last.paste('black', box)
                self.assertEqual(check(name, first, last, *origin), 1600)
                with self.assertRaisesRegex(ValueError, 'model missing'):
                    check(name, first, Image.new('RGB', first.size), *origin)

    def test_texture_keeps_its_drag_and_rgb_threshold(self):
        rotate = self.timing()['rotate']
        guest, move = Mock(), Mock()
        observe = Mock(return_value=780)
        rgb = Mock(return_value={'changes': 123})
        with TemporaryDirectory() as work, patch.dict(
                rotate.__globals__, move=move, observe=observe, visible_rgb=rgb):
            out = Path(work)
            self.assertEqual(rotate(guest, out, 'observe', 10, 20),
                             {'events': 780, 'changes': 123})
            move.assert_called_once_with(guest, 390, 244)
            observe.assert_called_once_with(guest, out, 'observe', out/'observed',
                                            70, 106, 13, 60)
            rgb.assert_called_once_with(out/'observed', seconds=12, minimum=100)

    def test_resident_checks_each_demo_and_requires_counter_evidence(self):
        check = self.timing()['check_resident']
        counters = dict(frames=10, deferred=10, superseded=90, downloads=10)
        scenes = {name: dict(ge=counters.copy()) for name in ('Shuttle', 'OctaneIntro')}
        check(scenes)
        for bad in (dict(frames=10), dict(counters, deferred=9), dict(counters, downloads=90),
                    dict(counters, frames=0, deferred=0), dict(counters, downloads=-1)):
            scenes['OctaneIntro']['ge'] = bad
            with self.assertRaisesRegex(ValueError, 'OctaneIntro'):
                check(scenes)

    def test_board_sample_confirms_rasterizer(self):
        sample = self.timing()['board_sample']
        guest = Mock()
        with TemporaryDirectory() as work:
            trace = Path(work)/'Shuttle.trace'
            guest.lab.args.raster = 'cpu'
            guest.monitor.return_value = 'DMA: register writes 123'
            sample(guest, trace, 'begin')
            self.assertEqual((trace.parent/'Shuttle-begin-stats').read_text(), guest.monitor.return_value)
            guest.lab.args.raster = 'wgpu'
            with self.assertRaisesRegex(ValueError, 'wgpu'):
                sample(guest, trace, 'end')
            guest.monitor.return_value += '\nGPU unit: 235 records'
            sample(guest, trace, 'end')
            self.assertEqual((trace.parent/'Shuttle-end-stats').read_text(), guest.monitor.return_value)
            guest.lab.args.raster = 'cpu'
            with self.assertRaisesRegex(ValueError, 'cpu'):
                sample(guest, trace, 'end')

    def test_cli_passes_external_drag_to_the_desktop_and_keeps_both_readings(self):
        main = self.timing()['main']
        probe = Mock()
        lab = probe.Lab.return_value
        lab.process.poll.return_value = 0
        record = dict(irix='6.5.30', board='highimpact', components={})
        lab.outside = dict(scene={'changes': 130}, cursor={'changes': 750})

        def run(guest_lab, *args):
            self.assertIs(guest_lab.drag_outside, True)
            self.assertEqual(guest_lab.scene_seconds, 23)
            guest_lab.cursor_results['drag'] = {'changes': 749}
            return dict(board='highimpact', scenes={'Shuttle': {'ge': {}}})

        with TemporaryDirectory() as work:
            out = Path(work)/'run'
            program = ['measure-texture', '--emulator', '.', '--bundle', '.',
                       '--observer', '.', '--output', str(out), '--scene', 'Shuttle',
                       '--seconds', '23', '--cursor-motion', '--drag-outside']
            with patch.object(sys, 'argv', program), patch.dict(main.__globals__,
                    verified_profile=Mock(return_value=(probe, record, {})),
                    copy_bundle=Mock(return_value='ci = true'),
                    catalog=Mock(return_value={'texture': (), 'Shuttle': ()}),
                    exercise=run), patch('signal.signal'), patch.dict('os.environ'), patch('sys.stdout'):
                main()
            result = json.loads((out/'result.json').read_text())
            self.assertEqual(result['outside'], lab.outside)
            self.assertEqual(result['cursor']['drag']['changes'], 749)
            lab.close.assert_called_once()

    def test_outside_drag_needs_a_moving_demo_and_a_pointer_beyond_the_view(self):
        timing = self.timing()
        outside = timing['outside_drag']
        guest = Mock()
        vc3 = Mock(SECONDS=10)
        vc3.track.return_value = {'changes': 720}
        with TemporaryDirectory() as work, patch.dict(sys.modules, vc3_motion=vc3):
            out = Path(work)
            path = out/'outside-cursor.json'
            path.write_text(json.dumps(dict(origin=[671, 530], samples=[[0, 671, 530]])))

            def capture(*args, during):
                during()
                (out/'outside.trace').write_text('us hash red green blue\n' +
                    ''.join(f'{i*1000000} {i//2:016x} 3 2 1\n' for i in range(12)))

            with patch.dict(outside.__globals__, observe=capture, move=Mock(), time=Mock()):
                result = outside(guest, out, 'observer', 32, 32)
                self.assertEqual(result['cursor']['changes'], 720)
                self.assertGreater(result['scene']['changes'], 0)
                vc3.track.assert_called_once_with(guest, out, 'outside', 1, held=True)
                path.write_text(json.dumps(dict(origin=[671, 530], samples=[[0, 490, 410]])))
                with self.assertRaisesRegex(ValueError, 'lower right'):
                    outside(guest, out, 'observer', 32, 32)
                vc3.track.side_effect = TimeoutError
                with self.assertRaises(TimeoutError):
                    outside(guest, out, 'observer', 32, 32)
                guest.monitor.assert_called_with('ps2 mouse 0 0 0')

    def test_animation_leaves_mouse_alone_and_failed_drag_releases_it(self):
        observe = self.timing()['observe']
        guest = Mock()
        with TemporaryDirectory() as work, patch('subprocess.Popen') as start:
            out = Path(work)
            (out/'emulator.pid').write_text('123\n')
            args = (guest, out, 'observe', out/'trace', 452, 326, 24)
            process = start.return_value
            process.wait.return_value = 0
            with patch('time.sleep') as wait:
                self.assertEqual(observe(*args, rate=0), 0)
                wait.assert_called_once_with(24)
            self.assertEqual(start.call_args.args[0], ['observe', '123', '452', '326',
                                                       '25', '--gears'])
            guest.monitor.assert_not_called()
            process.poll.return_value = None
            guest.lab.args.shuttle_path = 'orbit'
            drag = Mock(side_effect=ValueError('bad acknowledgement'))
            with patch.dict(observe.__globals__, drag=drag):
                with self.assertRaisesRegex(ValueError, 'bad acknowledgement'):
                    observe(*args, rate=24)
            drag.assert_called_once_with(guest.lab, rate=24, seconds=24, path='orbit')
            process.kill.assert_called_once()
            self.assertEqual([call.args[0] for call in guest.monitor.call_args_list],
                             ['ps2 mouse 0 0 1', 'ps2 mouse 0 0 0'])

    def test_demos_follow_catalog_order_and_wrap(self):
        catalog = runpy.run_path(str(LAB/'demo_check.py'))['catalog']
        self.assertEqual(catalog([]), {'maze': (96, 82)})
        components = ['impact/launch-demo']
        standard = catalog(components)
        self.assertEqual(list(standard), ['SceneViewer', 'maze', 'noodle', 'perfly', 'texture'])
        components.append('demos/usr/demos/OCTANE2/Sphere/sphere_demo')
        extended = catalog(components)
        self.assertEqual(extended['maze'], (696, 82))
        self.assertEqual(extended['perfly'], (156, 160))
        self.assertEqual(extended['texture'], (276, 160))

    def test_noodle_waits_for_the_cylinder(self):
        from PIL import Image
        rendered = runpy.run_path(str(LAB/'demo_check.py'))['rendered']
        model = Image.new('RGB', (160, 160), (206,)*3)
        self.assertEqual(rendered('noodle', model), 0)
        for x in range(160):
            model.paste((210-abs(x-80),)*3, (x, 0, x+1, 160))
        self.assertEqual(rendered('noodle', model), 160*160)

    def test_intro_needs_motion_and_board_specific_geometry(self):
        from PIL import Image
        check = runpy.run_path(str(LAB/'demo_check.py'))['check_intro']
        logo = Image.new('RGB', (160, 160), (95, 55, 55))
        moved = logo.copy()
        moved.paste((0, 0, 0), (0, 0, 60, 120))
        hardware = dict(frames=1, blended=1000, textured=2000)
        software = dict.fromkeys(hardware, 0)
        self.assertEqual(check('highimpact', hardware, logo, moved), 7200)
        self.assertEqual(check('solidimpact', software, logo, moved), 7200)
        for key in hardware:
            with self.assertRaisesRegex(ValueError, 'High IMPACT'):
                check('highimpact', {**hardware, key: 0}, logo, moved)
        with self.assertRaisesRegex(ValueError, 'unexpected textured'):
            check('solidimpact', hardware, logo, moved)
        with self.assertRaisesRegex(ValueError, 'did not rotate'):
            check('highimpact', hardware, logo, logo)
        with self.assertRaisesRegex(ValueError, 'lost the logo'):
            check('highimpact', hardware, logo, Image.new('RGB', logo.size))

    def test_clipped_and_moved_windows(self):
        check = runpy.run_path(str(LAB/'glx_check.py'))
        expected = check['expected']
        self.assertEqual(expected('covered').getpixel((121, 105)), (254, 254, 254))
        self.assertEqual(expected('patch flip').getpixel((155, 277)), (19, 229, 52))
        self.assertEqual(expected('moved before redraw').getbbox(), (480, 364, 781, 664))
        self.assertIsNone(expected('closed').getbbox())

    def test_vc3_shape_hotspot_and_transparent_pixels(self):
        cursor = runpy.run_path(str(LAB/'glx_check.py'))['cursor_reference']
        inside, edge = cursor(83, 79), cursor(0, 0)
        self.assertEqual(inside.getbbox(), (80, 78, 96, 82))
        self.assertEqual(inside.getpixel((80, 78)), (225, 35, 73))
        self.assertEqual(inside.getpixel((81, 78)), (22, 167, 203))
        self.assertEqual(inside.getpixel((87, 78)), (0, 0, 0))
        self.assertEqual(inside.getpixel((95, 78)), (225, 35, 73))
        self.assertEqual(edge.getbbox(), (0, 0, 13, 3))
        self.assertEqual(edge.crop((0, 0, 13, 3)).tobytes(),
                         inside.crop((83, 79, 96, 82)).tobytes())

    def test_display_ramp_requires_all_three_channels_and_the_upper_half(self):
        from PIL import Image

        match = runpy.run_path(str(LAB/'glx_check.py'))['gamma_matches']
        linear = (1, 1, 1)
        frame = Image.new('RGB', (1280, 1024))
        for i in range(256):
            frame.putpixel((5*i + 2, 512), (i, 255-i, (73*i + 17) & 255))
        self.assertTrue(match(frame, linear))
        self.assertFalse(match(frame, (1.7, 1.2, 2)))
        for channel in range(3):
            bad = frame.copy()
            last = list(frame.getpixel((1277, 512)))
            last[channel] ^= 1
            bad.putpixel((1277, 512), tuple(last))
            self.assertFalse(match(bad, linear))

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

    def test_warmup_ignores_initial_cursor_and_restarts_image_confirmation(self):
        measure = runpy.run_path(str(LAB/'glx_check.py'))['visible_rgb']
        with TemporaryDirectory() as work:
            trace = Path(work)/'observed'

            def sample(frames):
                trace.write_text('us hash red green blue\n' + ''.join(
                    f'{i*1000000} {n:016x} 0 0 0\n' for i, n in enumerate(frames)))
                return measure(trace, seconds=5, minimum=0, warmup=4)

            # One poll on either side of the boundary cannot confirm frame 2.
            with self.assertRaises(ValueError):
                sample([1, 1, 1, 2, 2, 3, 3, 3, 3, 3])
            with self.assertRaises(ValueError):
                sample([1, 1, 2, 2, 3, 3, 4, 4, 4])
            self.assertEqual(sample([1, 1, 2, 2, 3, 3, 4, 4, 4, 5]),
                             dict(changes=1, seconds=5, samples=5, visible_fps=.2))

    def test_return_to_start_needs_substantial_confirmed_motion(self):
        from PIL import Image

        timing = self.timing()
        frame = Image.new('RGB', (1280, 1024), (8, 93, 97))
        with TemporaryDirectory() as work:
            path = Path(work)/'observed'

            def cycle(peak):
                counts = [6282, 6282, 12000, peak, peak, 6282, 6282, 6282]
                path.write_text('us hash red green blue\n' + ''.join(
                    f'{i*1000000} {n:016x} 0 0 {n}\n' for i, n in enumerate(counts)))
                motion = timing['visible_rgb'](path, seconds=7, minimum=0, report_span=True)
                self.assertEqual(motion['changes'], 2)
                self.assertEqual(motion['channel_span'], peak-6282)
                return timing['check_motion']('Shuttle', frame, frame, 32, 32,
                                              motion['channel_span'])

            # A single transient sample of 12,000 cannot prove rotation.
            with self.assertRaisesRegex(ValueError, 'did not visibly move'):
                cycle(6296)
            self.assertEqual(cycle(8239), 0)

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
