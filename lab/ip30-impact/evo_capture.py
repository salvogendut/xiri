#!/usr/bin/env python3
"""Boot a private Octane with the EVO test pattern or check an empty slot."""

import argparse
import json
from pathlib import Path
import re
import signal
import subprocess
from types import SimpleNamespace

from wsconsole import load_probe, sha256
from xiri_lab.vino import BARS


def config(board, present):
    """The test has its own SCSI disk. Never select a host capture device."""
    text = f'''nvram = "nvram.bin"
banks = [512, 0, 0, 0]
headless = true
no_audio = true
ci = true
[machine]
profile = "octane_ip30"
cpu = "r10000"
cpus = 1
[octane]
flash = "flash.bin"
[graphics]
board = "{board}"
[scsi.1]
path = "disk.chd"
overlay = true
[network]
mode = "nat"
tftp_dir = "tftp"
'''
    if present:
        text += '''
[scsi.2]
path = "capture.raw"
scratch = true
size_mb = 32
overlay = false
[scsi.3]
cdrom = true
path = "reader.iso"
[[devices]]
type = "personal_video"
at = "slot_b"
[[devices]]
type = "camera"
at = "slot_b/video"
backend = "test_pattern"
standard = "ntsc"
'''
    return text


def capture(lab, present, frames):
    lab.wait(r'Option\?', 150)
    lab.send('5')
    lab.wait(r'\n>> ', 20)
    lab.send('boot -f bootp():netbsd --s')
    if lab.wait(r'Enter pathname of shell|panic:|Option\?', 240)[0] != 'Enter pathname of shell':
        raise RuntimeError('kernel did not reach single-user mode')
    lab.send('')
    lab.wait(r'\n# ', 30)
    text = re.sub(r'^\[ *[0-9.]+\] ', '', lab.serial_text(), flags=re.M)
    if 'XIRI_IP30_DESKTOP' not in text or 'root on sd0a' not in text:
        raise ValueError('unexpected kernel or root disk')
    lines = [line for line in text.splitlines() if re.match(r'^(evo|video)\d', line)]
    print(lines, flush=True)
    if not present:
        if lines:
            raise ValueError('spurious attachment with an empty slot')
        return lines
    if not (re.search(r'evo0 at .*OCTANE Personal Video rev 2, XIO widget \d+', text)
            and 'video0 at evo0' in text):
        raise ValueError('EVO or video(4) did not attach')
    if not re.search(r'sd1 at scsibus0 target 2 lun 0:', text):
        raise ValueError('private scratch disk did not attach at target 2')
    # Use a private file to pad just the last disk sector. Avoid overwriting
    # the volume header or label. The source disk itself has a COW overlay.
    for cmd in ('mount -u -w /',
                'cd /dev && { test -c video0 || sh MAKEDEV video0; }',
                'mknod -r -m 600 /dev/evoctl0 c evoctl 0',
                'mount -r -t cd9660 /dev/cd0a /cdrom',
                'umask 077; testdir=$(mktemp -d /tmp/evo.XXXXXX) && cd "$testdir"',
                f'/cdrom/evo-read {frames} >frames',
                'dd if=frames of=/dev/rsd1c bs=4096 seek=256 conv=sync,notrunc',
                'cd / && umount /cdrom'):
        lab.send(cmd + '; echo EVO_RC=$?')
        if lab.wait(r'\nEVO_RC=(\d+)\n', 75)[1] != '0':
            raise RuntimeError(f'{cmd} failed')
    return lines


def ramp_row(width, phase):
    """IRIS samples 720 pixels on EVO before the optional scaler."""
    data = bytearray()
    for x in range(width):
        first, end = x * 720 // width, (x + 1) * 720 // width
        count = end - first
        luma = sum((p + phase) % 256 for p in range(first, end))
        data.extend((128, (luma + count // 2) // count))
    return bytes(data)


def check_stream(raw, width, height, frames):
    # The source has 243 lines per field, including 162 rows of colour bars.
    # A one-line swap has the same overall picture, but the wrong relationship
    # between the two field counters.
    bars = b''.join(bytes(bar) * (width // 16) for bar in BARS) * 324
    phases = []
    size = 2 * width * height
    for n in range(frames):
        data = raw.read(size)
        if len(data) != size or not data.startswith(bars):
            raise ValueError(f'frame {n}: incomplete frame or invalid colour bars')
        phase = data[len(bars) + width * 2 + 1]
        pair = ramp_row(width, phase + 1) + ramp_row(width, phase)
        if data[len(bars):] != pair * ((height - 324) // 2):
            raise ValueError(f'frame {n}: bad field parity, chroma or luma')
        if phases and phases[-1] == phase:
            raise ValueError(f'frame {n}: stationary pattern')
        phases.append(phase)
    return dict(bytes_per_frame=size, colour_bar_rows=324, field_phases=phases)


def check_data(path, frames):
    with path.open('rb') as raw:
        raw.seek(1024 * 1024)
        return {f'{w}x{h}': check_stream(raw, w, h, frames)
                for w, h in ((720, 486), (640, 480), (640, 486))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('emulator', 'firmware', 'disk', 'kernel', 'output'):
        parser.add_argument('--' + key, type=Path, required=True)
    parser.add_argument('--board', choices=('highimpact', 'solidimpact'), required=True)
    parser.add_argument('--absent', action='store_true', help='leave the slot empty')
    parser.add_argument('--frames', type=int, default=6, choices=range(2, 17))
    parser.add_argument('--trace', action='store_true', help='log VGI1 register traffic')
    parser.add_argument('--reader', type=Path, help='native sgimips evo-read binary')
    args = parser.parse_args()
    if not args.absent and args.reader is None:
        parser.error('capture requires --reader')
    out = args.output.resolve()
    out.mkdir(mode=0o700, parents=True, exist_ok=False)
    (out / 'tftp').mkdir()
    probe = load_probe()
    probe.TOOLBOX = []
    probe.IRIS = args.emulator.resolve() / 'iris'
    probe.CI = args.emulator.resolve() / 'iris-ci'
    sources = {args.kernel: 'tftp/netbsd', args.disk: 'disk.chd'}
    for name in ('flash.bin', 'nvram.bin'):
        sources[args.firmware / name] = name
    inputs = {str(p.resolve()): sha256(p) for p in [*sources, probe.IRIS, probe.CI]}
    for src, name in sources.items():
        subprocess.run(['cp', '--reflink=auto', '--', src, out / name], check=True)

    if not args.absent:
        inputs[str(args.reader.resolve())] = sha256(args.reader)
        subprocess.run(['genisoimage', '-quiet', '-R', '-o', out/'reader.iso',
                        '-graft-points', 'evo-read=' + str(args.reader.resolve())], check=True)

    lab = probe.Lab(SimpleNamespace(mode='ci', debugger=False), out,
                    config_text=config(args.board, not args.absent), working_directory=out,
                    extra_iris_args=['--log', 'evo'] if args.trace else [], scsi1_from_config=True)
    result = dict(board=args.board, present=not args.absent, inputs=inputs, passed=False)

    def interrupt(signum, frame):
        raise KeyboardInterrupt

    previous = signal.signal(signal.SIGTERM, interrupt)
    try:
        try:
            lab.start(boot=False)
            result['devices'] = capture(lab, not args.absent, args.frames)
            lab.send('shutdown -h now')
            lab.wait('unmounting done', 150)
            lab.wait(r'Option\?', 90)
            result['clean_halt'] = True
        finally:
            lab.close()
        if not args.absent:
            result['frames'] = check_data(out / 'capture.raw', args.frames)
        result['originals_unchanged'] = all(sha256(p) == h for p, h in inputs.items())
        if not result['originals_unchanged']:
            raise ValueError('inputs changed')
        result['passed'] = True
    except BaseException as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        raise
    finally:
        signal.signal(signal.SIGTERM, previous)
        result['stopped'] = lab.process is None or lab.process.poll() is not None
        (out/'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('Octane Personal Video check passed', flush=True)


if __name__ == '__main__':
    main()
