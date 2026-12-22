#!/usr/bin/env python3
"""Cold-boot a private Octane three times to check clock, serial, network and xdm."""
import argparse
from contextlib import closing
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import random
import re
import signal
import subprocess
import sys
import time
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'scripts'))
from xiri_lab import Guest, load_probe, sha256
from xiri_lab.io_services import Services


SEED_OFFSET = 17 * 60
SAVED_OFFSET = (6 * 60 + 31) * 60
MIB = 1024 * 1024
GATEWAY = '192.168.0.1'


def check_clock(guest, offset):
    log = guest.lab.serial_text()
    if ('iocrtc0 at mainbus0' not in log or any(w in log for w in
            ('using filesystem time', 'no TOD clock', 'preposterous TOD clock time'))):
        raise ValueError('guest did not start from the IOC3 clock')
    guest.command('! pgrep -x ntpd')
    start = int(time.time())
    dates = guest.read_text('date -u +%s; sleep 2; date -u +%s')
    first, last = map(int, dates.split())
    end = int(time.time())
    # Allow for differences between guest and host timer rates while booting.
    if not start + offset - 60 <= first < last <= end + offset + 60:
        raise ValueError(f'expected host UTC + {offset}s, got {dates!r} at {start}')
    return dict(source='iocrtc0', ntpd=False, expected_offset_seconds=offset,
                host_epoch=[start, end], guest_epoch=[first, last],
                utc=[datetime.fromtimestamp(t, timezone.utc).isoformat() for t in (first, last)])


def check_serial(lab):
    # A complete burst can reach the UART interrupt threshold even with a
    # competing console poller. Send individual bytes and never retry one.
    token = '1234567890abcdefghijklmnopqrst'
    for speed in (9600, 1200, 38400, 9600):
        if lab.command(f'stty {speed}', 15):
            raise RuntimeError(f'stty {speed} failed')
        lab.offset = len(lab.serial_text())
        for ch in 'echo ' + token:
            lab.send(ch, False)
            time.sleep(.14)
        lab.send('')
        lab.wait(r'\n' + token + r'\nxiri-indy# ', 15)
    return dict(port='ttyC0', baud=[9600, 1200, 38400, 9600],
                payload_bytes=4*len(token), retries=0)


def counters(text):
    rows = re.findall(r'^iec0\s+\d+\s+<Link>\s+\S+\s+([0-9 ]+)$', text, re.M)
    packets, octets = [list(map(int, row.split())) for row in rows]
    heart = re.search(r'^heart 17\s+(\d+)\b', text, re.M)
    if not heart:
        raise ValueError('no HEART interrupt 17 count')
    names = ('ipackets', 'ierrors', 'opackets', 'oerrors', 'collisions',
             'ibytes', 'obytes', 'heart17')
    return dict(zip(names, packets + octets + [int(heart[1])], strict=True))


def link_status(info, online):
    fields = dict(re.findall(r'^\s*(status|media): (.+)$', info, re.M))
    if fields.keys() != {'media', 'status'}:
        raise ValueError(f'missing link information: {info}')
    status, media = fields['status'], fields['media']
    address = re.search(r'^\s*inet (\S+)', info, re.M)
    route = re.search(r'^default\s+(\S+).*\s+(\S+)[ \t]*$', info, re.M)
    result = dict(status=status, media=media, ipv4=address[1] if address else None,
                  gateway=route[1] if route else None)
    if online:
        if (status != 'active' or '100baseTX full-duplex' not in media
                or result['ipv4'] != '192.168.0.2/24' or result['gateway'] != GATEWAY
                or route[2] != 'iec0'):
            raise ValueError(f'unexpected live network: {result}')
    elif status != 'no carrier' or route or address:
        raise ValueError(f'unexpected disconnected network: {result}')
    return result


def transfer(guest, out, index, size, previous):
    stats = 'netstat -inI iec0; netstat -ibnI iec0; vmstat -i'
    before = counters(guest.read_text(stats))
    payload = out/'share'/'payload.bin'
    payload.parent.mkdir()
    payload.write_bytes(random.Random(0x10c300 + index).randbytes(size))
    digest = sha256(payload)
    target = f'/root/octane-io-{index}.bin'
    with closing(Services(out)) as services:
        start = time.monotonic()
        guest.command(f'ftp -V -q 45 -o {target} '
                      f'http://{GATEWAY}:{services.http.server_port}/payload.bin', 300)
        downloaded = guest.read_text('sha256 -q ' + target).strip()
        if downloaded != digest:
            raise ValueError('download digest differs from the host source')
        # On reboot, send the first file back after checking its on-disk hash.
        original = '/root/octane-io-0.bin'
        if previous and guest.read_text('sha256 -q ' + original).strip() != previous:
            raise ValueError('the first download did not survive the cold boot')
        guest.command(f'nc -N -w 45 {GATEWAY} {services.upload.server_address[1]} <{original}', 300)
        if not services.upload_done.wait(10) or services.upload_error:
            raise RuntimeError(f'upload failed: {services.upload_error}')
        uploaded = sha256(out/'tcp-upload.bin')
        if uploaded != (previous or digest):
            raise ValueError('upload digest differs from the first host source')
        elapsed = round(time.monotonic() - start, 2)
    after = counters(guest.read_text(stats))
    delta = {key: value - before[key] for key, value in after.items()}
    if (any(delta[k] < size for k in ('ibytes', 'obytes')) or
            any(delta[k] <= 0 for k in ('ipackets', 'opackets', 'heart17')) or
            any(after[k] for k in ('ierrors', 'oerrors', 'collisions'))):
        raise ValueError(f'bad iec0 counters: {before}, {after}')
    return dict(bytes_each_direction=size, seconds_including_hashes=elapsed,
                download_sha256=digest, upload_sha256=uploaded,
                retained_file_checked=bool(previous), counters_before=before, delta=delta)


def check_network(guest, online):
    log = guest.lab.serial_text()
    mac = re.search(r'iec0: address ([0-9a-f:]{17}), (\d+) KB SSRAM, xbridge pin 2', log)
    if not mac or 'icsphy0 at iec0 phy 1: ICS1890' not in log:
        raise ValueError('missing Octane onboard Ethernet or PHY')
    # dhcpcd sets per-process titles such as "dhcpcd: iec0 [ip4]".
    guest.command("ps axww | grep -q '[d]hcpcd: iec0 '")
    if online:
        guest.wait_for("netstat -rn -f inet | grep -q '^default .*iec0$'", 45)
    info = guest.read_text('ifconfig iec0; netstat -rn -f inet')
    result = link_status(info, online)
    result.update(mac=mac[1], ssram_kib=int(mac[2]), bridge_pin=2, phy='ICS1890')
    if online:
        ping = guest.command(f'ping -n -c 5 -w 10 {GATEWAY}')
        if '5 packets transmitted, 5 packets received' not in ping:
            raise ValueError(f'packet loss on the private network: {ping}')
        result['gateway_replies'] = 5
    return result


def exercise(lab, out, record, phase, size, previous, require_dma):
    """Keep the saved RTC sidecar and writable disk across process restarts."""
    from xdm_login import qualify

    first = phase == 'seed'
    started = time.monotonic()
    lab.start(boot=False)
    lab.wait(r'Bootstrap, Revision', 150)
    lab.wait(r'file /netbsd\.ip30', 150)
    lab.wait(r'NetBSD [^\n]+\(XIRI_IP30_DESKTOP\)', 150)
    lab.wait(r'/dev/rsd0a: file system is clean', 180)
    lab.wait(r'Starting xdm\.', 300)
    lab.wait(r'login: ', 300)
    result = dict(login_seconds=round(time.monotonic() - started, 1), root_clean=True)
    lab.send('root')
    lab.wait(r'xiri-indy# ', 25)
    lab.logged_in = True
    guest = Guest(lab)
    guest.command('test "$(sysctl -n hw.model)" = IP30 && test "$(tty)" = /dev/ttyC0')
    paths = ('/netbsd.ip30 /usr/mdec/ip30boot '
             '$(sysctl -n kern.module.path)/compat_irix_o32/compat_irix_o32.kmod')
    hashes = guest.read_text('sha256 -q ' + paths).splitlines()
    if hashes != [record['components'][key] for key in ('kernel', 'loader', 'module')]:
        raise ValueError(f'wrong installed system components: {hashes}')
    result['components_verified'] = True
    if require_dma:
        from uploads import counters
        if 'hq4fb0: HQ4 DMA uploads enabled' not in lab.serial_text():
            raise ValueError('the Octane booted without HQ4 DMA')
        events = counters(guest.read_text("vmstat -ev | grep '^hq4fb0 '"))
        if not (events['DMA uploads'] and events['DMA bytes']):
            raise ValueError('no completed DMA uploads at xdm')
        result['hq4'] = events
    result['greeter_logo'] = (guest.read_text('sha256 -q /usr/local/share/xiri/xdm-logo.xpm')
                              .strip() == sha256(ROOT/'runtime/etc/xiri-logo.xpm'))
    result['clock'] = check_clock(guest, SEED_OFFSET if first else SAVED_OFFSET)
    result['serial'] = check_serial(lab)
    result['network'] = check_network(guest, phase != 'offline')
    if phase != 'offline':
        result['transfer'] = transfer(guest, out, 0 if first else 1, size, previous)
    if first:
        if 'cdromd' in record['components']:
            from desktop_check import check_desktop
            result['desktop'] = check_desktop(guest, out, record['components'], record['board'])
        # A distinct time set by NetBSD must survive a fresh IRIS process
        # without an rtc_offset override or network time synchronization.
        now = int(time.time()) + SAVED_OFFSET
        stamp = datetime.fromtimestamp(now, timezone.utc).strftime('%Y%m%d%H%M.%S')
        guest.command('date -u ' + stamp)
        result['clock']['set_epoch'] = now
        if 'session-guard' in record['components']:
            from session_check import check_session
            result['session'] = check_session(guest, out, record)
            result['clean_halt'] = lab.clean_shutdown
            return result
        lab.send('halt')
    else:
        lab.send('exit')
        lab.wait('login: ', 60)
        lab.logged_in = False
        result['xdm'] = qualify(lab, out, xdm_started=True)
    lab.logged_in = False
    lab.wait('unmounting done', 150)
    lab.wait(r'Option\?', 120)
    lab.clean_shutdown = result['clean_halt'] = True
    return result


def copy_bundle(bundle, work):
    config = (bundle/'iris.toml').read_text()
    config = re.sub(r'^(?:monitor_port|serial_port_[ab]|serial_log).*?\n', '', config, flags=re.M)
    # CI runs offscreen. The separate headless option unplugs the PS/2 keyboard.
    config = config.replace('ci = false', 'ci = true')
    if 'headless = false' not in config:
        raise ValueError('xdm qualification needs the emulated keyboard')
    if 'overlay = true' not in config or 'path = "netbsd-xiri.chd"' not in config:
        raise ValueError('expected an Octane bundle with a private SCSI overlay')
    for path in ('nvram.bin', 'flash.bin', 'netbsd-xiri.chd'):
        subprocess.run(['cp', '--reflink=auto', '--', bundle/path, work/path], check=True)
    return config


def run(probe, bundle, work, record, result, size, require_dma):
    config = copy_bundle(bundle, work)
    previous = None
    for phase in ('seed', 'online', 'offline'):
        print(f'{phase}: {record["irix"]} {record["board"]}', flush=True)
        out = work/phase
        out.mkdir()
        cfg = config
        if phase == 'seed':
            cfg += f'\n[rtc_offset]\nminutes = {SEED_OFFSET // 60}\n'
        extra = ['--device', 'none@ethernet'] if phase == 'offline' else []
        lab = probe.Lab(SimpleNamespace(mode='ci', debugger=False), work, config_text=cfg,
                        extra_iris_args=extra, working_directory=work, scsi1_from_config=True)
        try:
            checks = exercise(lab, out, record, phase, size, previous, require_dma)
            if re.search(r'HQ4 (?:FIFO|upload|presentation|readback|page flip) timeout', lab.serial_text()):
                raise ValueError('framebuffer updates stopped during ' + phase)
        finally:
            lab.close()
            for name in ('serial.log', 'emulator.log', 'emulator-command.json', 'iris.toml'):
                if (work/name).exists():
                    (work/name).rename(out/name)
        if lab.process.poll() is None or not (work/'nvram.bin.clock').is_file():
            raise RuntimeError('IRIS did not stop or no clock state was saved')
        if phase == 'seed':
            previous = checks['transfer']['download_sha256']
        result[phase] = checks
        (out/'checks.json').write_text(json.dumps(checks, indent=2) + '\n')
        print(f'{phase}: passed, IRIS stopped', flush=True)


def verified_profile(bundle, emulator, *, raster=False):
    record = json.loads((bundle/'installation.json').read_text())
    probe = load_probe()
    probe.TOOLBOX = []
    probe.IRIS = emulator.resolve()/'iris'
    probe.CI = emulator.resolve()/'iris-ci'
    inputs = {path: sha256(bundle/path) for path in
              ('iris.toml', 'flash.bin', 'nvram.bin', 'netbsd-xiri.chd')}
    # A reference disk can predate IRIS's GPU rasterizer. Only explicitly
    # selected raster tests may use the separately recorded pair.
    digests = record['components']
    if raster:
        digests = record.get('raster_emulator', digests)
    if (record['chd_sha256'] != inputs['netbsd-xiri.chd'] or
            digests.get('iris') != sha256(probe.IRIS) or
            digests.get('iris-ci') != sha256(probe.CI)):
        raise ValueError('use the recorded installation disk and IRIS binaries')
    return probe, record, inputs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'bundle', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--size-mib', type=int, default=32)
    parser.add_argument('--require-dma', action='store_true',
                        help='require completed hq4fb DMA uploads at xdm on every boot')
    args = parser.parse_args()
    if not 1 <= args.size_mib <= 128:
        parser.error('choose a transfer size between 1 and 128 MiB')
    work, bundle = args.output.resolve(), args.bundle.resolve()
    probe, record, inputs = verified_profile(bundle, args.emulator)
    work.mkdir(parents=True, exist_ok=False)
    os.environ.pop('IRIS_CHD_DIFF_DIR', None)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    result = dict(**record, passed=False)
    try:
        run(probe, bundle, work, record, result, args.size_mib*MIB, args.require_dma)
    except BaseException as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        raise
    finally:
        result['originals_unchanged'] = all(sha256(bundle/p) == h for p, h in inputs.items())
        result['passed'] = 'error' not in result and result['originals_unchanged']
        (work/'result.json').write_text(json.dumps(result, indent=2) + '\n')
    if not result['passed']:
        raise RuntimeError('Octane qualification failed')


if __name__ == '__main__':
    main()
