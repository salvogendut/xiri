#!/usr/bin/env python3
"""Boot the original IRIX 6.5.22f donor with VINO's test pattern and establish a
Video-In capture reference: identity, vlinfo, videod state, two vidtomem stills,
and a best-effort Video In window screenshot. Evidence only; the donor is read
through a disposable overlay and never modified."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import subprocess
import tempfile
import time

from PIL import Image, ImageChops

from xiri_lab.donor import sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--donor', type=Path,
                        default=Path('.work/donors/irix-6.5.22f-original-media'),
                        help='original-media donor bundle directory')
    parser.add_argument('--iris', type=Path,
                        default=Path('.work/emulators/iris-xiri-355b1de2/accelerated/iris'))
    parser.add_argument('--ci', type=Path,
                        default=Path('.work/emulators/iris-xiri-355b1de2/accelerated/iris-ci'))
    parser.add_argument('--output-directory', type=Path, required=True)
    parser.add_argument('--timeout', type=int, default=1200)
    args = parser.parse_args()

    donor = args.donor.resolve()
    chd = donor / 'irix-donor.chd'
    nvram = donor / 'nvram.bin'
    login_golden = donor / 'login-golden.png'
    iris, client = args.iris.resolve(), args.ci.resolve()
    out = args.output_directory.resolve()
    out.mkdir(parents=True, exist_ok=False)

    result = {'schema': 1, 'status': 'incomplete', 'release': '6.5.22f', 'cpu': 'r4400',
              'vino_source': 'test_pattern', 'clean_shutdown': False,
              'chd_sha256': sha256(chd), 'nvram_source_sha256': sha256(nvram),
              'iris': str(iris), 'iris_sha256': sha256(iris),
              'ci_sha256': sha256(client), 'login_golden_sha256': sha256(login_golden),
              'script_sha256': sha256(Path(__file__).resolve()),
              'started_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
              'commands': [], 'observations': {}}

    subprocess.run(['cp', '--reflink=auto', '--sparse=always', '--', str(chd),
                    str(out / 'boot.chd')], check=True)
    shutil.copyfile(nvram, out / 'nvram.bin')

    reserved = [socket.socket() for _ in range(3)]
    for stream in reserved:
        stream.bind(('127.0.0.1', 0))
    ports = [s.getsockname()[1] for s in reserved]
    for stream in reserved:
        stream.close()

    control_dir = Path(tempfile.mkdtemp(prefix='xiri-vino-ci-'))
    config = f'''nvram = {json.dumps(str(out/'nvram.bin'))}
banks = [128, 0, 0, 0]
headless = false
no_audio = true
ci = true
ci_socket = {json.dumps(str(control_dir/'iris.sock'))}
serial_log = {json.dumps(str(out/'serial.log'))}
monitor_port = {ports[0]}
serial_port_a = {ports[1]}
serial_port_b = {ports[2]}
scsi_deferred_int = true
nat_subnet = "192.168.0.0/24"
[machine]
profile = "indy_ip24"
cpu = "r4400"
[graphics]
board = "newport"
[scsi.1]
path = {json.dumps(str(out/'boot.chd'))}
cdrom = false
overlay = true
[scsi.2]
path = {json.dumps(str(out/'scratch.raw'))}
cdrom = false
overlay = false
scratch = true
size_mb = 128
[network]
mode = "nat"
mac = "08:00:69:12:34:56"
[vino]
source = "test_pattern"
standard = "ntsc"
'''
    (out / 'iris.toml').write_text(config)
    result['config_sha256'] = sha256(out / 'iris.toml')
    process = monitor = None
    env = dict(os.environ, IRIS_NO_IDLE='1', IRIS_REX_JIT_PROFILE=str(out / 'rex-jit-profile.bin'))

    def ci(*arguments, check=True, timeout=60):
        command = [str(client), '--socket', str(control_dir / 'iris.sock'), *map(str, arguments)]
        r = subprocess.run(command, text=True, capture_output=True, timeout=timeout)
        result['commands'].append({'arguments': list(map(str, arguments)), 'status': r.returncode,
                                   'stdout': r.stdout, 'stderr': r.stderr})
        if check and r.returncode:
            raise RuntimeError('iris-ci ' + str(arguments) + ': ' + r.stderr)
        return r

    step = [0]

    def guest(cmd, *, timeout=60):
        # The donor's root shell is csh; run our sh snippets by staging a script
        # and invoking /bin/sh, so iris-ci's default csh ($status) marker holds.
        step[0] += 1
        local = out / f'cmd{step[0]:02d}.sh'
        local.write_text('umask 077\n' + cmd + '\n')
        gpath = f'/tmp/xiri-vino-cmd{step[0]:02d}.sh'
        ci('put', str(local), '--to', gpath, timeout=40)
        return ci('run', f'/bin/sh {gpath}', '--timeout', str(timeout), timeout=timeout + 20).stdout

    def reply():
        data = b''
        while not re.search(rb'(^|\n)> $', data):
            part = monitor.recv(65536)
            if not part:
                raise RuntimeError('monitor disconnected')
            data += part
        return data.decode('latin1')

    def command(text):
        monitor.sendall((text + '\n').encode())
        text_out = reply()
        with (out / 'monitor.log').open('a') as log:
            log.write(text + '\n' + text_out + '\n')
        return text_out

    def ignore_exit_signals():
        # iris installs its flush-and-exit handler only for signals not already
        # SIG_IGN; inheriting these ignored keeps a stray harness SIGTERM from
        # stopping the machine mid-run and tearing down the VINO capture pump.
        import signal as _sig
        for _s in (_sig.SIGINT, _sig.SIGTERM, _sig.SIGHUP):
            _sig.signal(_s, _sig.SIG_IGN)

    try:
        with (out / 'emulator.log').open('wb') as log:
            process = subprocess.Popen([str(iris), '--config', str(out / 'iris.toml')],
                                       cwd=out, env=env, stdin=subprocess.DEVNULL, stdout=log,
                                       stderr=subprocess.STDOUT, start_new_session=True,
                                       preexec_fn=ignore_exit_signals)
        (out / 'emulator.pid').write_text(str(process.pid) + '\n')
        result['pid'] = process.pid
        deadline = time.monotonic() + 45
        while not (control_dir / 'iris.sock').exists():
            if process.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError('emulator did not start; see emulator.log')
            time.sleep(.2)
        monitor = socket.create_connection(('127.0.0.1', ports[0]), timeout=20)
        monitor.settimeout(30)
        reply()
        ci('start')
        print('Cold boot started; emulator PID', process.pid, flush=True)

        # The shipped nvram stops at the graphical PROM menu; pick Start System
        # (item 1) by keyboard, as the donor README and its own probe direct.
        time.sleep(12)
        ci('screenshot', str(out / 'prom.png'), check=False)
        command('key type 1')
        command('key Return')
        result['observations']['prom_start_system'] = True

        logged_prompt = False
        for attempt in range(max(1, (args.timeout + 29) // 30)):
            if ci('serial-wait', 'login:', '--timeout', '30', check=False).returncode == 0:
                logged_prompt = True
                break
            ci('serial-send', '')
            print('Waiting for IRIX login', attempt + 1, flush=True)
        if not logged_prompt:
            raise RuntimeError('IRIX login did not appear')
        ci('login', 'root', timeout=90)

        identity = guest('uname -R; hinv; nvram console; df -k /', timeout=40)
        result['observations']['identity'] = identity
        if '6.5 6.5.22f' not in identity:
            raise RuntimeError('unexpected donor release')
        vino_line = next((ln.strip() for ln in identity.splitlines()
                          if re.search(r'vino', ln, re.I)), None)
        result['observations']['hinv_vino'] = vino_line
        print('IRIX 6.5.22f serial login passed; hinv VINO:', vino_line, flush=True)

        # Reach the 4Dwm desktop through the graphical greeter (root, empty pw).
        ci('screen-wait', str(login_golden), '--timeout', '180',
           '--actual', str(out / 'login.png'), '--diff', str(out / 'login-diff.png'),
           '--max-pixels', '512', timeout=200)
        result['observations']['graphical_login_verified'] = True
        command('key type root')
        command('key Return')
        for _ in range(30):
            running = guest('ps -ef | grep -E "4Dwm|toolchest|Xsgi" | grep -v grep', timeout=30)
            if re.search(r'\s(?:/usr/bin/X11/)?4Dwm(?:\s|$)', running):
                result['observations']['desktop_processes'] = running
                break
            time.sleep(3)
        else:
            raise RuntimeError('graphical root login did not start 4Dwm')
        time.sleep(8)
        command('disp compositor gl')
        command('disp compositor sw')
        command('screen wait 500 10000')
        ci('screenshot', str(out / 'desktop.png'))
        print('4Dwm desktop reached', flush=True)

        # --- VINO video service state -------------------------------------
        result['observations']['vlinfo'] = guest(
            'PATH=/usr/sbin:/usr/bin:$PATH; which vlinfo vidtomem videoin 2>&1; '
            'echo ===VLINFO===; vlinfo -a 2>&1 || vlinfo 2>&1', timeout=40)
        videod_state = guest('ps -ef | grep -i videod | grep -v grep; echo ===; '
                             'ls -l /usr/etc/videod 2>&1', timeout=30)
        result['observations']['videod_before'] = videod_state
        if '/usr/etc/videod' in videod_state and not re.search(r'\d+.*videod', videod_state):
            # Present but not running: start it once, as the handover directs.
            guest('/usr/etc/videod >/tmp/videod.log 2>&1 &', timeout=15)
            time.sleep(4)
            result['observations']['videod_after'] = guest(
                'ps -ef | grep -i videod | grep -v grep; echo ---; cat /tmp/videod.log 2>&1', timeout=20)

        # --- Two independent stills from the capture path -----------------
        # vidtomem opens a VL path; on a build without field delivery it blocks,
        # so each call runs under an in-guest 20 s watchdog and can never hang
        # the probe. On a delivering build it returns a 640x480 SGI RGB frame.
        stills = guest(
            'PATH=/usr/sbin:/usr/bin:$PATH; cd /tmp; rm -f vino-a*.rgb vino-b*.rgb\n'
            'cap() {\n'
            '  ( vidtomem -f "$1" -v 0 -c 1 ) >"$1.out" 2>&1 & p=$!\n'
            '  ( sleep 20; kill -9 $p 2>/dev/null; echo "[watchdog killed]" >>"$1.out" ) & w=$!\n'
            '  wait $p 2>/dev/null; echo "$1 rc=$?"; kill $w 2>/dev/null; cat "$1.out"\n'
            '}\n'
            'cap /tmp/vino-a\n'
            'sleep 1\n'
            'cap /tmp/vino-b\n'
            'echo ===FILES===; ls -l /tmp/vino-a*.rgb /tmp/vino-b*.rgb 2>&1\n'
            'echo ===FILE===; file /tmp/vino-a*.rgb /tmp/vino-b*.rgb 2>&1', timeout=70)
        result['observations']['vidtomem'] = stills
        for tag in ('a', 'b'):
            got = guest(f'ls /tmp/vino-{tag}*.rgb 2>/dev/null | head -1', timeout=15).strip()
            if got:
                ci('get', got, '--to', str(out / f'vino-{tag}.rgb'), timeout=60, check=False)
        result['observations']['stills_pulled'] = sorted(
            p.name for p in out.glob('vino-*.rgb'))
        ramps = []
        bars = [(255,255,255), (255,255,0), (0,255,255), (0,255,0),
                (255,0,255), (255,0,0), (0,0,255), (0,0,0)]
        for tag in ('a', 'b'):
            with Image.open(out / f'vino-{tag}.rgb') as frame:
                if frame.format != 'SGI' or frame.size != (640, 480):
                    raise ValueError(f'Unexpected SGI frame {tag}: {frame.format} {frame.size}')
                rgb = frame.convert('RGB')
                for i, expected in enumerate(bars):
                    actual = rgb.getpixel((i * 80 + 40, 100))
                    if any(abs(a - b) > 4 for a, b in zip(actual, expected)):
                        raise ValueError(f'Wrong colour in frame {tag}, bar {i}: {actual}')
                ramps.append(rgb.crop((0, 322, 640, 476)))
        if ImageChops.difference(*ramps).getbbox() is None:
            raise ValueError('The ramp in the two SGI stills did not change')
        result['observations']['moving_stills'] = True

        # --- Open Video In on the console and screenshot the window -------
        # Root's console session (DISPLAY :0) accepts local clients without an
        # explicit cookie. Launch detached; a delivering build maps a preview
        # window, a blocking one leaves videoin alive with no X client.
        try:
            vin = guest(
                'DISPLAY=:0; export DISPLAY\n'
                'PATH=/usr/sbin:/usr/bin:/usr/bin/X11:$PATH\n'
                'rm -f /tmp/videoin.log\n'
                '/usr/sbin/videoin >/tmp/videoin.log 2>&1 </dev/null &\n'
                'echo videoin_pid=$!\n'
                'sleep 12\n'
                'echo ===CLIENTS===; xlsclients 2>&1\n'
                'echo ===WININFO===; xwininfo -root -tree 2>&1 '
                '| grep -iE "video|vino|capture|camera" || echo "(no video window)"\n'
                'echo ===ALIVE===; ps -ef | grep "[v]ideoin"\n'
                'echo ===LOG===; cat /tmp/videoin.log 2>&1', timeout=60)
            result['observations']['videoin_launch'] = vin
            result['observations']['videoin_mapped_window'] = bool(
                re.search(r'^\s*0x[\da-f]+ "video input".*\d+x\d+', vin, re.M | re.I))
            command('screen wait 500 10000')
            ci('screenshot', str(out / 'videoin.png'), check=False)
            time.sleep(2)   # second shot to judge whether the preview animates
            ci('screenshot', str(out / 'videoin-2.png'), check=False)
        except Exception as error:  # GUI is best-effort; stills are the backbone.
            result['observations']['videoin_error'] = f'{type(error).__name__}: {error}'

        # --- Clean shutdown ----------------------------------------------
        ci('serial-send', 'sync; shutdown -p -g0 -y')
        for _ in range(18):
            text = (out / 'serial.log').read_text(errors='replace')
            if ('Machine: soft power-off' in (out / 'emulator.log').read_text(errors='replace')
                    or re.search(r'Okay to power off|System is shut down|powering down', text, re.I)):
                result['clean_shutdown'] = True
                break
            if process.poll() is not None:
                break
            time.sleep(5)
        if not result['clean_shutdown']:
            ci('screenshot', str(out / 'shutdown.png'), check=False)
            result['shutdown_needs_visual_check'] = True
        result['status'] = 'booted'
    except BaseException as error:
        result.update(status='failed', error=f'{type(error).__name__}: {error}')
        print(result['error'], flush=True)
    finally:
        if monitor:
            monitor.close()
        if process and process.poll() is None:
            try:
                ci('quit', check=False, timeout=20)
                process.wait(timeout=15)
            except (OSError, subprocess.TimeoutExpired):
                os.killpg(process.pid, signal.SIGTERM)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait(timeout=10)
        result['emulator_stopped'] = process is None or process.poll() is not None
        result['emulator_exit'] = None if process is None else process.returncode
        result['source_chd_unchanged'] = sha256(chd) == result['chd_sha256']
        result['source_nvram_unchanged'] = sha256(nvram) == result['nvram_source_sha256']
        for name in ('desktop.png', 'videoin.png', 'videoin-2.png', 'vino-a.rgb', 'vino-b.rgb'):
            p = out / name
            if p.exists():
                result.setdefault('artifacts', {})[name] = sha256(p)
        (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        shutil.rmtree(control_dir, ignore_errors=True)
    return 0 if result['status'] == 'booted' else 1


if __name__ == '__main__':
    raise SystemExit(main())
