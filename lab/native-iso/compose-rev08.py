#!/usr/bin/env python3
"""Build the Indy revision 08 CD offline using the verified revision 05 release."""
import argparse
from datetime import date
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab.native_iso import (XIRIPREP_FILES, XIRIPREP_PROGRAMS, build_readers, digest,
                                 installer_filename, publish, write_set)
from xiri_lab.native_package import archive_tree
from xiri_lab.native_sources import RECIPE, SOFTWARE_SOURCES, git

BASE = 'xiribsd-11.99.11-05-2026-12-16.iso'
BASE_SHA256 = '40770586d8f78f65d2214f486b14cc6796c63a27d361f3ace881b92883057253'
KERNEL = 'sgimips/binary/sets/kern-GENERIC32_IP2x.tgz'
BUNDLE = 'usr/local/share/xiri/xiriprep-source.tgz'
RUNTIME = 'usr/local/share/xiri/desktop-runtime.tgz'
RUNTIME_SCRIPTS = ('bin/xiri-session', 'sbin/xiri-update-filetypes')


def refresh_runtime(work, data):
    """Retain the base release's native binaries and refresh the login scripts."""
    tree = work / 'runtime'
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        archive.extractall(tree, filter='data')
    for name in RUNTIME_SCRIPTS:
        if not (tree / name).is_file() or (tree / name).is_symlink():
            raise ValueError(f'Unexpected runtime entry: {name}')
        shutil.copyfile(ROOT / 'runtime' / name, tree / name)
    target = work / 'desktop-runtime.tgz'
    archive_tree(tree, target)
    return target


def compose(work, base, tools, output):
    if digest(base, 'sha256') != BASE_SHA256:
        raise ValueError(f'Expected the qualified {BASE}')
    read = ['isoinfo', '-R', '-i', base, '-x']
    inventory = json.loads(subprocess.check_output([*read, '/native-media.json']))
    if not output.name.startswith('xiribsd-' + inventory['kernel_release'] + '-08-'):
        raise ValueError('NetBSD source version differs from the base ISO')
    cd = work / 'cd'
    for name, expected in inventory['sha256'].items():
        path = cd / name
        if path.name in ('MD5', 'SHA512'):
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open('xb') as stream:
            subprocess.run([*read, '/' + name], stdout=stream, check=True)
        if digest(path, 'sha256') != expected:
            raise ValueError(f'Base ISO checksum mismatch for {name}')

    # Use the release's own headers, libraries, codec and XFS source tree.
    for name in ('base', 'comp'):
        with tarfile.open(cd / 'sgimips/binary/sets' / (name + '.tgz')) as archive:
            selected = (e for e in archive if e.name.startswith(('./lib/', './usr/include/', './usr/lib/')))
            archive.extractall(work / 'dest32', members=selected, filter='data')
    with tarfile.open(cd / KERNEL) as archive:
        files = {e.name.removeprefix('./'): archive.extractfile(e).read() for e in archive}
        stamp = archive.getmember('./netbsd').mtime
    with tarfile.open(fileobj=io.BytesIO(files[BUNDLE])) as archive:
        archive.extractall(work, filter='data')
    (work / 'src').symlink_to(work / 'sources/NetBSD-xiri', target_is_directory=True)
    (work / 'tools32').symlink_to(tools, target_is_directory=True)
    build_readers(work, 4, libchdr=work / 'sources/libchdr')
    for name in XIRIPREP_FILES:
        if name != RUNTIME:
            files[name] = work / 'xiriprep-stage' / name
    files[RUNTIME] = refresh_runtime(work, files[RUNTIME])
    write_set(cd / KERNEL, files, stamp, executables=XIRIPREP_PROGRAMS)
    inventory['kernel_set_files'] = sorted(files)
    sources = inventory['sources']
    recipe = [p for p in RECIPE if p.startswith(('packaging/xiriprep/', 'profiles/irix-',
                                                'scripts/setup-xiri-user.sh', 'scripts/xiri_lab/native_'))]
    recipe.extend(SOFTWARE_SOURCES)
    recipe.extend("runtime/" + name for name in RUNTIME_SCRIPTS)
    recipe.append(str(Path(__file__).resolve().relative_to(ROOT)))
    sources['xiriprep'] = {
        'base_installer': BASE, 'base_sha256': BASE_SHA256, 'xiri_recipe': git(ROOT, 'rev-parse', 'HEAD'),
        'recipe_sha256': {p: digest(ROOT / p, 'sha256') for p in recipe},
        'compiler_sha256': digest(tools / 'bin/mipseb--netbsd-gcc', 'sha256'),
        'inputs': ['donor', '6.5.22f.cds', '6.5.30f.cds'],
    }
    publish(work, output, tools / 'bin', inventory)
    Path(str(output) + '.sources.json').write_text(json.dumps(sources, sort_keys=True, indent=2) + '\n')
    Path(str(output) + '.sha256').write_text(f'{digest(output, "sha256")}  {output.name}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', type=Path, default=ROOT / '.work/images' / BASE)
    parser.add_argument('--src', type=Path, default=ROOT.parent / 'NetBSD-xiri')
    parser.add_argument('--tools', type=Path, required=True, help='NetBSD mipseb TOOLDIR with nbsgivol')
    parser.add_argument('--output-dir', type=Path, default=ROOT / '.work/images')
    args = parser.parse_args()
    output = args.output_dir.resolve() / installer_filename(args.src.resolve(), 8, date.today())
    if any(p.exists() or p.is_symlink() for p in (output, Path(str(output)+'.sources.json'), Path(str(output)+'.sha256'))):
        parser.error(f'Installer or sidecar exists at {output}')
    output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        compose(Path(tmp), args.base.resolve(), args.tools.resolve(), output)


if __name__ == '__main__':
    main()
