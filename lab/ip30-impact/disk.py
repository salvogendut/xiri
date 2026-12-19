#!/usr/bin/env python3
"""Install or cold-boot an Octane desktop disk on a private overlay."""
import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
from types import SimpleNamespace

from wsconsole import framed_capture, load_probe, sha256

from xdm_login import qualify


def prepare_media(out, kernel, module, loader, desktop):
    resources = Path(__file__).resolve().parents[2]/'runtime/etc'
    files = {'netbsd': kernel, 'compat_irix_o32.kmod': module, 'ip30boot': loader,
             'xdm-Xresources': resources/'xdm-Xresources',
             'xdm-logo.xpm': resources/'xiri-logo.xpm',
             'prepare.sh': Path(__file__).with_name('prepare-disk.sh'), **desktop}
    hashes = out / 'SHA256'
    hashes.write_text(''.join(f'SHA256 ({name}) = {sha256(path)}\n' for name, path in files.items()))
    # Private NetBSD cd9660 media. Preserve the Octane texture tree below
    # the usual ISO9660 nesting limit when grafting individual files.
    depth = ['-D'] if any(len(Path(name).parents) > 8 for name in files) else []
    subprocess.run(['genisoimage', '-quiet', '-R', *depth, '-o', out/'install.iso', '-graft-points',
                    f'SHA256={hashes}', *(f'{k}={v.resolve()}' for k, v in files.items())], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('install', 'qualify'))
    for key in ('emulator', 'firmware', 'disk', 'output', 'kernel', 'module', 'loader'):
        parser.add_argument('--' + key, type=Path, required=True)
    parser.add_argument('--board', choices=('solidimpact', 'highimpact'), required=True)
    parser.add_argument('--desktop-tools', type=Path,
                        help='directory with the sgimips Xorg pair, cdromd and host instigator')
    parser.add_argument('--impact-glx', type=Path, metavar='BUNDLE',
                        help='install the private IMPACT modules on a qualified Octane desktop')
    vendor = parser.add_mutually_exclusive_group()
    vendor.add_argument('--inventor', type=Path, metavar='IRIX_ROOT',
                        help='add the matching owner-supplied Maze demo and libraries')
    vendor.add_argument('--demos', type=Path, metavar='IRIX_ROOT',
                        help='include Maze, Inventor, Performer and optional Octane demos')
    parser.add_argument('--overlay1', type=Path, help='matching original IRIX Overlay 1 for SGI Clock')
    parser.add_argument('--xiritest-session', type=Path, dest='savers', metavar='SAVERS_ISO',
                        help='install the matching savers-v2 CD and shutdown menus, '
                             'and add xiritest to the operator group')
    parser.add_argument('--measure-redraw', action='store_true',
                        help='time visible 4Dwm window raises on a qualification boot')
    parser.add_argument('--maze-observer', type=Path, metavar='PROGRAM',
                        help='exercise Maze in 4Dwm using observe-window on a private X display')
    parser.add_argument('--maze-software', action='store_true',
                        help='restart xdm with stock modules on this test overlay and require zero GE frames')
    parser.add_argument('--frame-netbsd', type=Path, metavar='NETBSD_SRC',
                        help='verify live boot text against the original Indy artwork')
    args = parser.parse_args()
    if args.maze_observer and args.mode != 'qualify':
        parser.error('--maze-observer requires qualify')
    if args.maze_software and not args.maze_observer:
        parser.error('--maze-software requires --maze-observer')
    if (args.inventor or args.demos) and not args.impact_glx:
        parser.error('--inventor and --demos require --impact-glx')
    if args.impact_glx and (args.mode != 'install' or args.desktop_tools):
        parser.error('--impact-glx requires install on an existing desktop')
    if bool(args.desktop_tools) != bool(args.overlay1) or (args.desktop_tools and args.mode != 'install'):
        parser.error('--desktop-tools and --overlay1 are used together for install')
    if args.savers and not args.desktop_tools:
        parser.error('--xiritest-session requires --desktop-tools with session-guard and --overlay1')
    if args.measure_redraw and args.mode != 'qualify':
        parser.error('--measure-redraw requires qualify')
    if args.frame_netbsd and args.mode != 'qualify':
        parser.error('--frame-netbsd requires qualify')
    os.environ.pop('IRIS_CHD_DIFF_DIR', None)
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    paths = [args.disk, args.kernel, args.module, args.loader]
    if args.maze_observer:
        paths.append(args.maze_observer)
    desktop = {}
    if args.desktop_tools:
        from desktop_media import prepare_desktop
        desktop = prepare_desktop(out, args.disk.resolve(), args.desktop_tools, args.overlay1, args.savers)
        paths.extend([*desktop.values(), args.overlay1, args.desktop_tools/'instigator'])
        if args.savers:
            paths.append(args.savers)
    if args.impact_glx:
        from graphics_media import prepare_graphics
        desktop = prepare_graphics(args.disk.resolve(), args.board, args.impact_glx,
                                   args.inventor, args.demos)
        paths.extend(desktop.values())
    for name in ('flash.bin', 'nvram.bin'):
        src = args.firmware / name
        paths.append(src)
        shutil.copyfile(src, out / name)
    probe = load_probe()
    probe.TOOLBOX = []
    probe.IRIS = args.emulator.resolve() / 'iris'
    probe.CI = args.emulator.resolve() / 'iris-ci'
    inputs = {str(p.resolve()): sha256(p) for p in [*paths, probe.IRIS, probe.CI]}
    subprocess.run(['cp', '--reflink=auto', '--', args.disk, out/'disk.chd'], check=True)
    config = f'''nvram = "nvram.bin"
banks = [512, 0, 0, 0]
headless = {json.dumps(args.mode == 'install')}
no_audio = true
ci = true
[machine]
profile = "octane_ip30"
cpu = "r10000"
cpus = 1
[octane]
flash = "flash.bin"
[graphics]
board = "{args.board}"
[scsi.1]
path = "disk.chd"
overlay = true
'''
    if args.maze_observer:
        config = config.replace('ci = true', 'ci = true\nci_display = true')
    if args.mode == 'install':
        prepare_media(out, args.kernel, args.module, args.loader, desktop)
        config += ('[scsi.2]\ncdrom = true\npath = "install.iso"\n[network]\nmode = "nat"\n'
                   f'tftp_dir = {json.dumps(str(args.kernel.resolve().parent))}\n')
    lab = probe.Lab(SimpleNamespace(mode='ci', debugger=False), out, config_text=config,
                    working_directory=out, scsi1_from_config=True)
    result = dict(mode=args.mode, board=args.board, inputs=inputs, passed=False)
    if args.mode == 'install':
        result['components'] = {
            name: inputs[str(path.resolve())]
            for name, path in [('kernel', args.kernel), ('module', args.module),
                               ('loader', args.loader), ('iris', probe.IRIS), ('iris-ci', probe.CI)]
        }
        if desktop:
            result['components'].update({name: inputs[str(path.resolve())] for name, path in desktop.items()})
            if args.overlay1:
                result['components']['overlay1'] = inputs[str(args.overlay1.resolve())]
            if args.savers:
                result['components']['savers_iso'] = inputs[str(args.savers.resolve())]

    def prompt(command):
        lab.send(command)
        lab.wait(r'\n>> ', 20)

    def interrupt(signum, frame):
        raise KeyboardInterrupt
    previous = signal.signal(signal.SIGTERM, interrupt)
    try:
        lab.start(boot=False)
        if args.mode == 'install':
            lab.wait(r'Option\?', 150)
            lab.send('5')
            lab.wait(r'\n>> ', 20)
            for var, value in [('SystemPartition', 'scsi(0)disk(1)rdisk(0)partition(8)'),
                               ('OSLoadPartition', 'scsi(0)disk(1)rdisk(0)partition(0)'),
                               ('OSLoader', 'boot'), ('OSLoadFilename', '/netbsd.ip30'),
                               ('OSLoadOptions', 'auto'), ('AutoLoad', 'Yes')]:
                prompt(f'setenv {var} {value}')
            lab.send('boot -f bootp():' + args.kernel.name + ' --s')
            lab.wait('Enter pathname of shell', 240)
            lab.send('')
            lab.wait(r'\n# ', 30)
            lab.send('mount -r -t cd9660 /dev/cd0a /cdrom && sh /cdrom/prepare.sh && umount /cdrom; echo OCTANE_RC=$?')
            if lab.wait(r'\nOCTANE_RC=(\d+)\n', 240)[1] != '0':
                raise RuntimeError('disk installation failed: ' + lab.serial_text()[-2000:])
            lab.send('shutdown -h now')
        else:
            lab.wait('Bootstrap, Revision', 150)
            lab.wait(r'file /netbsd\.ip30', 150)
            lab.wait(r'NetBSD [^\n]+\(XIRI_IP30_DESKTOP\)', 150)
            if args.frame_netbsd:
                lab.wait('Starting root file system check', 180)
                result['boot_frame'] = framed_capture(
                    lab, probe.CI, out, args.frame_netbsd, 'boot-frame',
                    ['root on sd0a', 'Starting root file system check'])
            result['xdm'] = qualify(lab, out, measure_redraw=args.measure_redraw,
                                    maze_observer=args.maze_observer, maze_software=args.maze_software)
        lab.wait('unmounting done', 150)
        lab.wait(r'Option\?', 90)
        result['clean_halt'] = True
    except BaseException as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        raise
    finally:
        try:
            lab.close()
        finally:
            signal.signal(signal.SIGTERM, previous)
            result['stopped'] = lab.process is None or lab.process.poll() is not None
            result['originals_unchanged'] = all(sha256(p) == h for p, h in inputs.items())
            result['passed'] = all(result.get(k) for k in ('clean_halt', 'stopped', 'originals_unchanged'))
            (out/'result.json').write_text(json.dumps(result, indent=2) + '\n')
    if not result['passed']:
        raise RuntimeError('Octane check failed')


if __name__ == '__main__':
    main()
