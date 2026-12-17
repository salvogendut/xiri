#!/usr/bin/env python3
"""Make a supplemental CD for an Indy installed from revision 05."""
import argparse
from pathlib import Path
import subprocess
import tarfile
import tempfile

from build_plan import RELEASES, ROOT, sha256
from xiri_lab.native_sources import SOFTWARE_SOURCES

PREP = ROOT / 'packaging/xiriprep'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', type=Path, required=True, help='NetBSD mipseb cross compiler')
    parser.add_argument('--sysroot', type=Path, required=True)
    parser.add_argument('--plans', type=Path, default=PREP / 'plans')
    parser.add_argument('--release', choices=RELEASES,
                        help='package just this release if you only have one disc set')
    parser.add_argument('--output', type=Path, required=True, help='new tools CD file')
    args = parser.parse_args()
    if args.output.exists() or args.output.is_symlink():
        parser.error('refusing to overwrite an existing tools CD')
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        reader = work / 'xiri-cd-read'
        # A relative sysroot can silently omit the NetBSD ELF notes with
        # the mipseb cross linker. Use the same startup files in both cases.
        sysroot = args.sysroot.resolve(strict=True)
        subprocess.run([args.cc, '--sysroot=' + str(sysroot), '-O2', '-Wall', '-Wextra',
                        '-Werror', '-s', '-o', reader, PREP / 'cd-read.c', '-larchive'], check=True)
        helper = PREP / 'read-cds.sh'
        entries = {
            'share/xiri/plans/iris.fonts': PREP / 'plans/iris.fonts',
            'sbin/xiriprep': PREP / 'xiriprep',
            'libexec/xiri/install-shared.sh': PREP / 'install-shared.sh',
            'libexec/xiri/read-cds.sh': helper,
            'libexec/xiri/build-cd-filetypes.sh': PREP / 'build-cd-filetypes.sh',
            'libexec/xiri/xiri-cd-read': reader,
        }
        for source in SOFTWARE_SOURCES:
            entries['libexec/xiri/software/' + Path(source).name] = ROOT / source
        releases = (args.release,) if args.release else RELEASES
        for release in releases:
            plan = args.plans / (release + '.cds')
            if f'{plan.name}) expected={sha256(plan)} ;;' not in helper.read_text():
                raise ValueError(f'Unrecognized CD profile {plan}')
            entries['share/xiri/plans/' + plan.name] = plan
        archive = work / 'cd-tools.tgz'
        with tarfile.open(archive, 'w:gz') as tar:
            for name, path in entries.items():
                entry = tar.gettarinfo(str(path), arcname='usr/local/' + name)
                if not entry.isfile():
                    raise ValueError(f'Expected a regular file: {path}')
                entry.uid, entry.gid = 0, 0
                entry.uname, entry.gname = 'root', 'wheel'
                entry.mode = 0o444 if name.endswith(('.cds', '.fonts')) or '/software/' in name else 0o555
                with path.open('rb') as src:
                    tar.addfile(entry, src)
        image = work / 'tools.iso'
        subprocess.run(['genisoimage', '-quiet', '-R', '-V', 'XIRI_CD_TOOLS',
                        '-o', image, archive], check=True)
        args.output.hardlink_to(image)
    print(sha256(args.output), args.output)


if __name__ == '__main__':
    main()
