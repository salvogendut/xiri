#!/usr/bin/env python3
"""Build the Indy revision 05 CD from the qualified native release and updates."""
import argparse
from datetime import date
import gzip
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab.native_iso import SYSTEM_SETS, DONOR_FILES, assemble, digest, installer_filename
from xiri_lab.native_sources import git

# These are the complete inputs. No donor or desktop CD is a build input.
INPUTS = {
    'base': ('images/xiribsd-11.99.11-04-2026-12-05.iso',
             '9df23f80648fcd595c198844f13ca0515d409b6c3d87c4d4115dfd2582197fec'),
    'efs': ('builds/indy-efs-20261212/indy-efs-update.iso',
            'a6cac0b4274dab29fcad247a059560c9d76e91dd5abb20b1acd18790d79a9417'),
    'xorg': ('builds/indy-inventor-20261213/indy-xorg-swrast-update.iso',
             '01ff0f74533ab37b37082af2b63634c43721cd9564014eedabc4301c9f050ac3'),
    'newport': ('builds/indy-maze-rows-native-20261215.tar.gz',
                'f75fd63ba16e7ba639d01860297b86c107c403cc3b6d0ac57002fa45c30c527a'),
}
FORK = '060462d9d8ff211afb1facf8ff6e25fbb09ce850'
DRI = 'usr/X11R7/lib/modules/dri'
LAB = ROOT / 'lab/native-iso'


def member(iso, name):
    return subprocess.check_output(['isoinfo', '-R', '-i', iso, '-x', '/' + name])


def put(path, data):
    if not data:
        raise ValueError(f'Empty native input for {path}')
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def rewrite(source, dest, replacements, additions, stamp, *, newport=False):
    """Keep the original tar metadata, including Xorg's mode and all hard links."""
    pending = dict(replacements)
    extra = dict(additions)
    link = DRI + '/swrast_dri.so' if newport else None
    with tarfile.open(fileobj=source) as old, dest.open('xb') as raw, \
            gzip.GzipFile(filename='', fileobj=raw, mode='wb', mtime=stamp) as zipfile, \
            tarfile.open(fileobj=zipfile, mode='w|') as new:
        for entry in old:
            name = entry.name.removeprefix('./')
            data = old.extractfile(entry) if entry.isfile() else None
            if name in extra:
                raise ValueError(f'Existing member {name}')
            if name in pending:
                body = pending.pop(name)
                if not entry.isfile() or not body:
                    raise ValueError(f'Invalid replacement for {name}')
                entry.size, entry.mtime = len(body), stamp
                data = io.BytesIO(body)
            if name == link:
                if not entry.issym() or entry.linkname != 'gallium_dri.so':
                    raise ValueError('Unexpected standard swrast link')
                entry.linkname, entry.mtime = 'xiri-swrast.so.0', stamp
                link = None
            new.addfile(entry, data)
        if pending or link:
            raise ValueError(f'Missing release entries: {list(pending)}, {link}')
        for name, (mode, body) in sorted(extra.items()):
            if not body:
                raise ValueError(f'Empty addition for {name}')
            entry = tarfile.TarInfo('./' + name)
            entry.uname, entry.gname = 'root', 'wheel'
            entry.mode, entry.size, entry.mtime = mode, len(body), stamp
            new.addfile(entry, io.BytesIO(body))


def compose(work, src, tools, inputs, output):
    base = inputs['base']
    inventory = json.loads(member(base, 'native-media.json'))
    sources = inventory['sources']
    if inventory['kernel_release'] != '11.99.11' or git(src, 'rev-parse', 'HEAD') != FORK:
        raise ValueError('Use the revision 04 release and the matching NetBSD-xiri revision')
    stamp = int(git(src, 'show', '-s', '--format=%ct', FORK))
    (work / 'src').symlink_to(src, target_is_directory=True)
    (work / 'tools32').symlink_to(tools, target_is_directory=True)
    release = work / 'release/sgimips/binary'
    sets = release / 'sets'
    sets.mkdir(parents=True)
    for name in ('ip2xboot', 'aoutboot'):
        put(work / 'dest32/usr/mdec' / name, member(base, name))
    put(release / 'kernel/netbsd-INSTALL32_IP2x.gz', member(base, 'ip2x'))
    for name, target in [('netbsd', 'kernel64/kernel/netbsd'),
                         ('netbsd.boot', 'kernel64/kernel/netbsd.elf32'),
                         ('module', 'module64/module/compat_irix_o32.kmod')]:
        put(work / target, member(inputs['efs'], name))
    with tarfile.open(fileobj=io.BytesIO(member(base, 'sgimips/binary/sets/kern-GENERIC32_IP2x.tgz'))) as kernel:
        for name in DONOR_FILES:
            put(work / 'xiriprep-stage' / name, kernel.extractfile('./' + name).read())
        put(release / 'kernel/netbsd-GENERIC32_IP2x.gz',
            gzip.compress(kernel.extractfile('./netbsd.stock').read(), mtime=stamp))

    with tarfile.open(inputs['newport']) as bundle:
        # Keep the distribution Mesa and Newport driver available for recovery.
        additions = {
            DRI + '/xiri-swrast.so.0': (0o444, bundle.extractfile('./gallium_dri.so.0').read()),
            'usr/local/libexec/xiri/xorg-newport': (0o555, (LAB / 'xorg-newport').read_bytes()),
            'usr/local/sbin/xiri-newport': (0o555, (LAB / 'xiri-newport').read_bytes()),
        }
        for name in ('modules/drivers/newport_drv.so', 'modules/extensions/libglx.so'):
            additions['usr/local/lib/xiri-newport-glx/' + name] = (0o444, bundle.extractfile('./' + name).read())

    for name in SYSTEM_SETS:
        archive = sets / (name + '.tgz')
        source = member(base, 'sgimips/binary/sets/' + archive.name)
        if name == 'etc':
            rewrite(io.BytesIO(source), archive, {'dev/MAKEDEV': member(inputs['efs'], 'MAKEDEV')}, {}, stamp)
        elif name == 'xserver':
            rewrite(io.BytesIO(source), archive, {
                'usr/X11R7/bin/Xorg': member(inputs['xorg'], 'Xorg'),
                'usr/X11R7/lib/modules/extensions/libglx.so.0': member(inputs['xorg'], 'libglx.so.0'),
            }, additions, stamp, newport=True)
        else:
            put(archive, source)
    (sets / 'SHA512').write_text(''.join(f'SHA512 ({p.name}) = {digest(p, "sha512")}\n'
                                        for p in sorted(sets.glob('*.tgz'))))

    servers = (ROOT / 'runtime/etc/xdm-Xservers').read_bytes()
    if servers.count(b'/usr/X11R7/bin/Xorg') != 1:
        raise ValueError('Unexpected Xservers layout')
    servers = servers.replace(b'/usr/X11R7/bin/Xorg', b'/usr/local/libexec/xiri/xorg-newport')
    sources['composition'] = {
        'base_installer': base.name, 'base_sha256': INPUTS['base'][1],
        'inherited': 'Revision 04 sysinst, loaders, stock kernel, userland, desktop runtime and xiriprep',
        'kernel_and_module': FORK, 'xiri_recipe': git(ROOT, 'rev-parse', 'HEAD'),
        'newport': 'accelerated', 'input_sha256': {path: sha for path, sha in INPUTS.values()},
        'recipe_sha256': {str(p.relative_to(ROOT)): digest(p, 'sha256') for p in (
            Path(__file__).resolve(), LAB / 'xorg-newport', LAB / 'xiri-newport',
            ROOT / 'scripts/xiri_lab/native_iso.py', ROOT / 'runtime/etc/xdm-Xservers')},
    }
    assemble(work, output, sources, xservers=servers, xiriprep_files=DONOR_FILES)
    Path(str(output) + '.sources.json').write_text(json.dumps(sources, sort_keys=True, indent=2) + '\n')
    Path(str(output) + '.sha256').write_text(f'{digest(output, "sha256")}  {output.name}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inputs', type=Path, default=ROOT / '.work')
    parser.add_argument('--src', type=Path, default=ROOT.parent / 'NetBSD-xiri')
    parser.add_argument('--tools', type=Path, required=True, help='NetBSD TOOLDIR containing bin/nbsgivol')
    parser.add_argument('--output-dir', type=Path, default=ROOT / '.work/images')
    args = parser.parse_args()
    src = args.src.resolve()
    output = args.output_dir.resolve() / installer_filename(src, 5, date.today())
    if any(p.exists() or p.is_symlink() for p in (output, Path(str(output)+'.sources.json'), Path(str(output)+'.sha256'))):
        parser.error(f'Installer or sidecar exists at {output}')
    inputs = {}
    for key, (name, sha) in INPUTS.items():
        path = args.inputs.resolve() / name
        if digest(path, 'sha256') != sha:
            parser.error(f'Incorrect native input: {path}')
        inputs[key] = path
    output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        compose(Path(tmp), src, args.tools.resolve(), inputs, output)


if __name__ == '__main__':
    main()
