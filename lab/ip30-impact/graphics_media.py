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


def prepare_graphics(disk, board, bundle, inventor=None):
    info = json.loads((disk.parent / 'qualification.json').read_text())
    release = info.get('irix')
    profiles = json.loads((LAB / 'maze.json').read_text())
    if (info.get('model') != 'ip30' or info.get('board') != board
            or release not in profiles or not info.get('passed')
            or info.get('chd_sha256') != sha256(disk)):
        raise ValueError('expected a qualified IP30 disk with matching board and release')

    files = bundle_files(bundle, timing=bool(inventor))
    if inventor:
        files['impact/maze-check.sh'] = LAB / 'maze-check.sh'
        for path, digest in profiles[release].items():
            files['inventor/' + path] = checked(inventor, path, digest)
    return files


def bundle_files(bundle, *, timing=False, tests=False):
    files = {'impact/install.sh': LAB / 'install.sh', 'impact/xorg-impact': LAB / 'xorg-impact'}
    for name, digest in SERVER.items():
        files[name] = checked(bundle, 'server/' + name, digest)
    checks = (bundle / 'SHA256').read_text().splitlines()
    required = (*MODULES, 'checks/glx-timing') if timing else MODULES
    if tests:
        files['impact/check.sh'] = LAB / 'check.sh'
        required += ('checks/glx-color', 'checks/glx-depth32', 'checks/glx-mixed',
                     'checks/glx-rows', 'checks/window-cycle')
    for path in required:
        matches = [m[1] for line in checks
                   if (m := re.fullmatch(r'([a-f0-9]{64})  ' + re.escape(path), line))]
        if len(matches) != 1:
            raise ValueError(f'missing or duplicate module digest for {path}')
        files['impact/' + Path(path).name] = checked(bundle, path, matches[0])
    return files
