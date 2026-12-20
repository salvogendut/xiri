#!/usr/bin/env python3
"""Package a halted Octane installation for manual IRIS use."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'scripts'))
from xiri_lab import sha256


def check_parent(baseline, release, recorded_hash, disk):
    # Older receipts name the release differently. Reject conflicting labels
    # even if one of them matches the release requested on the command line.
    versions = {baseline[k] for k in ('release', 'irix') if k in baseline}
    if (versions != {release}
            or baseline['chd_sha256'] != recorded_hash
            or sha256(disk) != recorded_hash):
        raise ValueError('release or parent disk does not match the installation')


def installed_components(baseline, run):
    added = run.get('components', {})
    # The 3D overlay upgrades an already qualified desktop. Carry over
    # its components so check_io still checks the CD, Clock and sessions.
    if 'impact/xorg-impact' in added:
        return {**baseline.get('components', {}), **added}
    return added


def write_configuration(dest, release, board, *, session=False, impact_iris=None,
                        maze=False, demos=False, octane=False):
    port = 20722 if release == '6.5.22' else 20730
    (dest/'iris.toml').write_text(f'''nvram = "nvram.bin"
banks = [512, 0, 0, 0]
headless = false
ci = false
no_audio = true
serial_log = "serial.log"
serial_log_overwrite = true
monitor_port = {port}
serial_port_a = {port + 1}
serial_port_b = {port + 2}
[machine]
profile = "octane_ip30"
cpu = "r10000"
cpus = 1
[octane]
flash = "flash.bin"
[graphics]
board = "{board}"
[scsi.1]
path = "netbsd-xiri.chd"
overlay = true
[[devices]]
name = "optical"
type = "cdrom"
at = "scsi1/t6"
''')
    shutil.copy2(Path(__file__).with_name('run-disk.sh'), dest/'run-iris.sh')
    controls = '''
In 4Dwm, choose Icon Catalog -> ControlPanels -> screensaver.
Turn Screen Saver on, leave locking off, select Qix and try Demo. Space
wakes the display. Close the panel to save the settings for the next login.
To power off, choose Shut Down System from Toolchest -> System or from
the desktop right-click menu and confirm. Only xiritest was added to the
NetBSD operator group. This group can also read raw disks.
''' if session else ''
    if impact_iris:
        (dest/'iris.sha256').write_text(impact_iris + '\n')
        controls += '''
The launcher uses the tested IRIS IMPACT build with two raster threads.
Use IRIS_MGRAS_ENGINES=1 ./run-iris.sh for the single-thread comparison.
Set XIRI_IRIS to choose another emulator. To restore software rendering, create
/etc/xiri/disable-impact-glx as root and restart xdm.
'''
    if maze:
        controls += '''
Open Icon Catalog -> Demos -> maze or type /emul/irix/usr/demos/Inventor/maze
in winterm. Keep the board uncovered and drag it with the left button.
'''
    if demos:
        controls += '''
The Demos page also has noodle (try Circle), SceneViewer (Jack in the Box),
texture (drag the model) and perfly (the red Esprit). To start one in
winterm, type its exact name after /emul/irix/usr/demos/xiri/.

Keep the window fully visible. To accelerate the texture demo on High
IMPACT for one boot, run
./run-iris.sh --device impact@slot_a,model=high

For comparison, Solid IMPACT draws the texture demo in software.
./run-iris.sh --device impact@slot_a,model=solid
'''
    if octane:
        controls += '''
The optional Octane disc adds OctaneIntro, Shuttle, Sphere and VKI.
Use High IMPACT for the textured logo in OctaneIntro and for Shuttle.
Keep each window fully visible. Wait for the model before dragging it
with the left mouse button. Solid IMPACT renders these scenes in software.

The private Octane X server starts with linear colours. To try the
brightness of the IRIX 6.5.30f reference desktop, run this in winterm

    /usr/X11R7/bin/xgamma -gamma 1.7

This affects the whole screen. To restore the starting colours, run

    /usr/X11R7/bin/xgamma -gamma 1.0
'''
    (dest/'README.txt').write_text(f'''Xiri for Octane R10000, IRIX {release}, {board}.

Run ./run-iris.sh to boot from SCSI disk 1. If IRIS is paused, press Ctrl-P.
The onboard iec0 uses DHCP on the private IRIS network. For a disconnected
boot, run ./run-iris.sh --device none@ethernet with the qualified IRIS build.
At xdm, use xiritest / xiritest for 4Dwm or netbsdtest / netbsdtest for ctwm.{controls}
The empty CD-ROM drive is external SCSI ID 6. To start with a data disc use
./run-iris.sh --device "optical:cdrom@scsi1/t6,path=/absolute/path/to/disc.iso"
Serial administration is on localhost port {port + 1} (IOC3 port A).
Run shutdown -h now as root and wait for the PROM menu before closing IRIS.
IRIS keeps manual changes in a separate CHD overlay next to the image.
''')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('installation', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--release', required=True, choices=('6.5.22', '6.5.30'))
    parser.add_argument('--chdman', default='chdman')
    args = parser.parse_args()
    src, dest = args.installation.resolve(), args.output.resolve()
    run = json.loads((src/'result.json').read_text())
    if run['mode'] != 'install' or not all(run[k] for k in
            ('passed', 'clean_halt', 'stopped', 'originals_unchanged')):
        raise ValueError('installation must have stopped after a successful clean halt')
    disk, overlay = src/'disk.chd', src/'disk.chd.diff.chd'
    original, = [Path(p) for p in run['inputs'] if p.endswith('.chd')]
    baseline = json.loads((original.parent/'qualification.json').read_text())
    parent_hash = run['inputs'][str(original)]
    check_parent(baseline, args.release, parent_hash, disk)
    dest.mkdir(parents=True, exist_ok=False)
    image = dest/'netbsd-xiri.chd'
    subprocess.run([args.chdman, 'copy', '-i', overlay, '-ip', disk, '-o', image,
                    '-c', 'zlib', '-np', '2'], check=True)
    subprocess.run([args.chdman, 'verify', '-i', image], check=True)
    for name in ('nvram.bin', 'flash.bin'):
        shutil.copyfile(src/name, dest/name)
    components = installed_components(baseline, run)
    accelerated = 'impact/xorg-impact' in components
    write_configuration(dest, args.release, run["board"],
                        session='session-guard' in components,
                        impact_iris=components['iris'] if accelerated else None,
                        maze='inventor/usr/demos/Inventor/maze' in components,
                        demos='impact/launch-demo' in components,
                        octane='demos/usr/demos/OCTANE2/Sphere/sphere_demo' in components)
    record = dict(model='ip30', irix=args.release, board=run['board'],
                  parent_chd_sha256=parent_hash, chd_sha256=sha256(image),
                  components=components)
    (dest/'installation.json').write_text(json.dumps(record, indent=2) + '\n')
    print(f'{args.release} {record["chd_sha256"]}  {image}')


if __name__ == '__main__':
    main()
