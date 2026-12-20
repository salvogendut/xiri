"""Assemble the optional IMPACT overlay for a verified private Octane."""
import json
from pathlib import Path
import re

from xiri_lab import sha256

LAB = Path(__file__).resolve().parents[1] / 'impact-glx'
# The original IP30 X server advertised five loader versions but only
# supplied the three v1 callbacks. Even software Maze needs the fixed pair.
# Pin Xorg independently of the bundle manifest as it installs setuid.
SERVER = {
    'Xorg': '71009b86fe997eda7e6d8c25a516c077ddc817f760c85dcd333189658806e2c5',
    'libglx.so.0': '8f7b74aa4e364e2dfc9e6bfd51dd7e653029d992d46ff098ce94cebd2665f617',
}
MODULES = ('modules/dri/swrast_dri.so', 'modules/drivers/wsfb_drv.so',
           'modules/extensions/libglx.so')


def checked(root, name, digest):
    path = root / name
    # Only the three fixed module names and the files in our own release
    # manifest can enter the CD. Never graft an entire vendor directory.
    if (path.is_symlink() or not path.is_file()
            or root.resolve() not in path.resolve().parents
            or sha256(path) != digest):
        raise ValueError(f'wrong or missing IMPACT component: {name}')
    return path


def demo_layers(release, octane):
    """SGI moved Inventor from disc 2 to disc 3 between the two releases."""
    maze = json.loads((LAB / 'maze.json').read_text())[release]
    profile = json.loads((LAB / 'demos.json').read_text())
    layers = {key: profile[key] for key in ('foundation1', 'overlay1', 'overlay3')}
    layers['overlay3'].update(profile[release])
    layers['overlay1']['usr/lib32/internal/libFL.so'] = maze.pop('usr/lib32/internal/libFL.so')
    inventor = layers.setdefault('overlay2' if release == '6.5.22' else 'overlay3', {})
    inventor.update(maze)
    inventor.update(profile['inventor'])
    if octane:
        layers['octane'] = profile['octane']
    return layers


def prepare_graphics(disk, board, bundle, inventor=None, demos=None):
    info = json.loads((disk.parent / 'qualification.json').read_text())
    release = info.get('irix')
    profiles = json.loads((LAB / 'maze.json').read_text())
    if (info.get('model') != 'ip30' or info.get('board') != board
            or release not in profiles or not info.get('passed')
            or info.get('chd_sha256') != sha256(disk)):
        raise ValueError('expected a qualified IP30 disk with matching board and release')

    vendor = demos or inventor
    files = bundle_files(bundle, timing=bool(vendor), demos=bool(demos))
    if vendor:
        files['impact/maze-check.sh'] = LAB / 'maze-check.sh'
        for path, digest in profiles[release].items():
            files['inventor/' + path] = checked(vendor, path, digest)
    if demos:
        octane = any((demos/'usr/demos'/name).exists() for name in ('OCTANE', 'OCTANE2'))
        for group in demo_layers(release, octane).values():
            for path, digest in group.items():
                if path not in profiles[release]:
                    files['demos/' + path] = checked(demos, path, digest)
        files['impact/install-demos.sh'] = LAB / 'install-demos.sh'
    return files


def bundle_files(bundle, *, timing=False, tests=False, demos=False):
    files = {'impact/install.sh': LAB / 'install.sh', 'impact/xorg-impact': LAB / 'xorg-impact'}
    for name, digest in SERVER.items():
        files[name] = checked(bundle, 'server/' + name, digest)
    checks = (bundle / 'SHA256').read_text().splitlines()
    required = (*MODULES, 'checks/glx-timing') if timing else MODULES
    if demos:
        required += ('checks/launch-demo',)
    if tests:
        files['impact/check.sh'] = LAB / 'check.sh'
        required += ('checks/glx-color', 'checks/glx-depth32', 'checks/glx-mixed',
                     'checks/glx-rows', 'checks/glx-materials', 'checks/glx-packed',
                     'checks/window-cycle', 'checks/gamma-ramp')
    for path in required:
        matches = [m[1] for line in checks
                   if (m := re.fullmatch(r'([a-f0-9]{64})  ' + re.escape(path), line))]
        if len(matches) != 1:
            raise ValueError(f'missing or duplicate module digest for {path}')
        files['impact/' + Path(path).name] = checked(bundle, path, matches[0])
    return files
