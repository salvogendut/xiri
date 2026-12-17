#!/usr/bin/env python3
"""Make an update CD for an existing Indy from the tools in a native XiriBSD ISO."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile

from xiri_lab.native_iso import (CD_FILES, DONOR_FILES, IRIS_FONTS, SOFTWARE_FILES,
                                 XIRIPREP_FILES, XIRIPREP_PROGRAMS, write_set)

# Early donor-only installers predate some profiles and supplements.
LEGACY_OPTIONAL = ('-ip28.plan', '-ip30.plan', '/6.5.22m.plan', '.audio', '.video', '.recorder',
                   '/install-supplement.sh', '/install-audio.sh')


def member(iso, name):
    return subprocess.check_output(['isoinfo', '-R', '-i', iso, '-x', '/' + name])


def installer_files(iso):
    inventory = json.loads(member(iso, 'native-media.json'))
    kernel_set, = (k for k in inventory['sha256'] if '/kern-GENERIC32_IP2x.' in k)
    data = member(iso, kernel_set)
    if hashlib.sha256(data).hexdigest() != inventory['sha256'][kernel_set]:
        raise ValueError('Installer kernel set checksum mismatch')
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        files = {}
        cd_files = set(CD_FILES)
        declared = cd_files.intersection(inventory['kernel_set_files'])
        provided = cd_files.intersection(name.removeprefix('./') for name in archive.getnames())
        if declared != provided or (declared and declared != cd_files):
            raise ValueError('Incomplete installer CD tools')
        # Revisions 06 and 07 have the CD reader but no Software Manager
        # bootstrap. New media must carry every part of the bootstrap together.
        tools = set(SOFTWARE_FILES)
        manager = tools.intersection(inventory['kernel_set_files'])
        present = tools.intersection(name.removeprefix('./') for name in archive.getnames())
        if manager != present or (manager and (not declared or manager != tools)):
            raise ValueError('Missing installer entry: incomplete Software Manager tools')
        required = XIRIPREP_FILES if declared else DONOR_FILES
        for name in required:
            if name in tools and not manager:
                continue
            if name not in inventory['kernel_set_files']:
                # Revision 06 has complete CD tools but predates the donor font plan.
                if name == IRIS_FONTS and './' + name not in archive.getnames():
                    continue
                if not declared and name.endswith(LEGACY_OPTIONAL):
                    continue
                raise ValueError(f'Missing installer entry: {name}')
            try:
                entry = archive.getmember('./' + name)
            except KeyError as exc:
                raise ValueError(f'Missing installer entry: {name}') from exc
            if not entry.isfile() or entry.uid or entry.gid or entry.mode != (0o555 if name in XIRIPREP_PROGRAMS else 0o444):
                raise ValueError(f'Unexpected installer entry: {name}')
            files[name] = archive.extractfile(entry).read()
    return files


def package(iso, output):
    if output.exists() or output.is_symlink():
        raise ValueError(f'Output already exists: {output}')
    files = installer_files(iso)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        tools = work / 'xiriprep.tgz'
        write_set(tools, files, 0, executables=XIRIPREP_PROGRAMS)
        candidate = work / 'tools.iso'
        subprocess.run(['genisoimage', '-quiet', '-R', '-V', 'XIRIPREP', '-o', candidate, tools], check=True)
        if member(candidate, tools.name) != tools.read_bytes():
            raise ValueError('Tools CD readback differs')
        candidate.rename(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('installer', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    package(args.installer, args.output)
