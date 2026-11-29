#!/usr/bin/env python3
"""Boot the installed NetBSD/sgimips Indy with the VINO driver kernel, confirm
vino0/video0 attach, and capture two UYVY frames from /dev/video0 into host
files via the VINO test pattern.  Native-capture milestone for the video
handover step 2.  The installed disk is read through a disposable overlay."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import subprocess
import sys
import time
from xiri_lab.vino import FRAME_BYTES, verify_frames

ROOT = Path(__file__).resolve().parent.parent
SCRATCH_SECTOR = (2048, 4096)        # 1 MiB and 2 MiB into the scratch disk


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--disk', type=Path, default=ROOT / '.work/indy-netbsd-kernel/disk.raw')
    p.add_argument('--nvram', type=Path, default=ROOT / '.work/indy-netbsd-kernel/nvram.bin')
    p.add_argument('--tftp', type=Path, default=ROOT / '.work/netbsd-11.0/tftp')
    p.add_argument('--boot-file', default='netbsd-XIRI_INDY-VINO',
                   help='kernel in --tftp built from the NetBSD-xiri vino(4) commits')
    p.add_argument('--iris', type=Path,
                   default=ROOT / '.work/emulators/iris-xiri-355b1de2/accelerated/iris')
    p.add_argument('--ci', type=Path,
                   default=ROOT / '.work/emulators/iris-xiri-355b1de2/accelerated/iris-ci')
    p.add_argument('--output-directory', type=Path, required=True)
    p.add_argument('--hold', action='store_true', help='keep running after capture')
    args = p.parse_args()

    out = args.output_directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    iris, client = args.iris.resolve(), args.ci.resolve()
    disk = args.disk.resolve()
    shutil.copyfile(args.nvram, out / 'nvram.bin')

    rs = [socket.socket() for _ in range(3)]
    for s in rs:
        s.bind(('127.0.0.1', 0))
    ports = [s.getsockname()[1] for s in rs]
    for s in rs:
        s.close()
    sock = out / 'iris.sock'

    config = f'''nvram = {json.dumps(str(out/'nvram.bin'))}
banks = [128, 128, 0, 0]
headless = true
no_audio = true
scsi_deferred_int = true
ci = true
ci_socket = {json.dumps(str(sock))}
serial_log = {json.dumps(str(out/'serial.log'))}
monitor_port = {ports[0]}
serial_port_a = {ports[1]}
serial_port_b = {ports[2]}
nat_subnet = "192.168.231.0/24"
[machine]
profile = "indy_ip24"
cpu = "r4400"
[graphics]
board = "newport"
[scsi.1]
path = {json.dumps(str(disk))}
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
mac = "08:00:69:12:34:57"
tftp_dir = {json.dumps(str(args.tftp.resolve()))}
[vino]
source = "test_pattern"
standard = "ntsc"
'''
    (out / 'iris.toml').write_text(config)
    result = {'status': 'incomplete', 'commands': [], 'observations': {}}
    scratch_written = [False]
    env = dict(os.environ, IRIS_NO_IDLE='1', IRIS_REX_JIT_PROFILE=str(out / 'rexjit.bin'))

    def ignore_exit_signals():
        import signal as _sig
        for _s in (_sig.SIGINT, _sig.SIGTERM, _sig.SIGHUP):
            _sig.signal(_s, _sig.SIG_IGN)

    log = (out / 'emulator.log').open('wb')
    proc = subprocess.Popen([str(iris), '--config', str(out / 'iris.toml')], cwd=out, env=env,
                            stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                            start_new_session=True, preexec_fn=ignore_exit_signals)
    (out / 'emulator.pid').write_text(str(proc.pid) + '\n')

    def ci(*a, check=True, timeout=90):
        r = subprocess.run([str(client), '--socket', str(sock), *map(str, a)],
                           text=True, capture_output=True, timeout=timeout)
        result['commands'].append({'args': list(map(str, a)), 'rc': r.returncode,
                                   'out': r.stdout, 'err': r.stderr})
        if check and r.returncode:
            raise RuntimeError('iris-ci ' + str(a) + ': ' + r.stderr)
        return r

    def sh(cmd, timeout=60):
        # NetBSD root shell is sh; iris-ci put/get speak IRIX device paths, so
        # run commands inline over the serial console instead.
        return ci('run', cmd, '--shell', 'sh', '--timeout', str(timeout),
                  timeout=timeout + 20).stdout


    try:
        deadline = time.monotonic() + 45
        while not sock.exists():
            if proc.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError('emulator did not start; see emulator.log')
            time.sleep(.2)
        ci('status', '--wait-ready', '10')
        ci('start')
        print('Booting NetBSD over TFTP...', flush=True)
        ci('serial-wait', 'Option', '--timeout', '40')
        ci('serial-send', '5')
        ci('serial-wait', '>>', '--timeout', '20')
        ci('serial-send', f'boot -f bootp()/{args.boot_file}')
        ci('serial-wait', 'login:', '--timeout', '300', timeout=320)
        ci('serial-send', 'root')
        ci('serial-wait', '# ', '--timeout', '30')
        time.sleep(1)
        print('NetBSD login reached', flush=True)

        # Attach evidence.
        def try_sh(cmd, timeout=60):
            try:
                return sh(cmd, timeout)
            except Exception as e:
                return f'(command failed: {e})'
        result['observations']['vino_dmesg'] = try_sh(
            "dmesg | grep -iE 'vino|video' || echo none", 60)
        result['observations']['uname'] = try_sh('uname -a', 60)
        print('vino dmesg:', result['observations']['vino_dmesg'].strip()[:200], flush=True)

        if args.hold:
            # Make the node and start a capture in the background so it arms VINO
            # without blocking the control channel, then hold for monitor probing.
            try_sh('cd /dev && { [ -c video0 ] || sh MAKEDEV video0 2>&1; }; ls -l /dev/video0', 30)
            try_sh('(dd if=/dev/video0 of=/tmp/frame1.uyvy bs=614400 count=1 >/tmp/dd.log 2>&1 &); '
                   'echo armed', 30)
            print('ARMED capture in background. socket:', sock, 'monitor:', ports[0], flush=True)
            while proc.poll() is None:
                time.sleep(2)
            return 0

        # Ensure a /dev/video0 node exists.
        result['observations']['makedev'] = sh(
            'cd /dev && { [ -c video0 ] || sh MAKEDEV video0 2>&1 || sh MAKEDEV video 2>&1; }; '
            'ls -l /dev/video0 2>&1', 30)
        # Capture two frames a moment apart (the test pattern's ramp animates).
        cap = sh(
            'dd if=/dev/video0 of=/tmp/frame1.uyvy bs=614400 count=1 2>&1; '
            'sleep 1; '
            'dd if=/dev/video0 of=/tmp/frame2.uyvy bs=614400 count=1 2>&1; '
            'ls -l /tmp/frame1.uyvy /tmp/frame2.uyvy 2>&1; '
            'cksum /tmp/frame1.uyvy /tmp/frame2.uyvy 2>&1', 120)
        result['observations']['capture'] = cap
        print('capture:\n' + cap, flush=True)

        # The serial console moves ~2 KB/s, far too slow for 600 KB frames.
        # Write them raw onto the scratch disk (sd1, raw partition c) at fixed
        # sector offsets; the host reads scratch.raw after the emulator exits.
        result['observations']['guest_md5'] = sh(
            'md5 /tmp/frame1.uyvy /tmp/frame2.uyvy', 60)
        result['observations']['scratch_write'] = sh(
            f'dd if=/tmp/frame1.uyvy of=/dev/rsd1c bs=512 seek={SCRATCH_SECTOR[0]} conv=notrunc 2>&1; '
            f'dd if=/tmp/frame2.uyvy of=/dev/rsd1c bs=512 seek={SCRATCH_SECTOR[1]} conv=notrunc 2>&1; sync', 120)
        scratch_written[0] = True

        if args.hold:
            print('READY (hold). socket:', sock, 'monitor:', ports[0], flush=True)
            while proc.poll() is None:
                time.sleep(2)
    except BaseException as e:
        result.update(status='failed', error=f'{type(e).__name__}: {e}')
        print(result['error'], flush=True)
    finally:
        if proc.poll() is None:
            try:
                ci('quit', check=False, timeout=20)
                proc.wait(timeout=15)
            except Exception:
                os.killpg(proc.pid, signal.SIGKILL)
        if scratch_written[0] and (out / 'scratch.raw').exists():
            import hashlib
            raw = (out / 'scratch.raw').read_bytes()
            for i, sector in enumerate(SCRATCH_SECTOR, start=1):
                data = raw[sector * 512:sector * 512 + FRAME_BYTES]
                (out / f'frame{i}.uyvy').write_bytes(data)
                result.setdefault('host_md5', {})[f'frame{i}'] = hashlib.md5(data).hexdigest()
            guest = result['observations'].get('guest_md5', '')
            result['md5_match'] = all(h in guest for h in result['host_md5'].values())
            if not result['md5_match']:
                result['status'] = 'extract-mismatch'
            else:
                try:
                    result['pattern'] = verify_frames([(out / f'frame{i}.uyvy').read_bytes()
                                                       for i in (1, 2)])
                    result['status'] = 'captured'
                except ValueError as error:
                    result.update(status='invalid-frame', error=str(error))
        for n in ('frame1.uyvy', 'frame2.uyvy'):
            pth = out / n
            if pth.exists():
                result.setdefault('artifacts', {})[n] = pth.stat().st_size
        (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    return 0 if result['status'] == 'captured' else 1


if __name__ == '__main__':
    raise SystemExit(main())
