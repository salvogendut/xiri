#!/usr/bin/env python3
"""Build a native CD selection table. The output contains metadata only."""
import argparse
from collections import defaultdict, Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab import sha256
from xiri_lab.irix_import import PREFIX, absolute, destination, validate_parents

RELEASES = ('6.5.22f', '6.5.30f')
INSTALLER = ROOT / 'lab/irix-installer'
INSTALLER_FILES = ('sbin/stat', 'usr/sbin/iconcatalogedit', 'usr/sbin/inst',
                   'usr/sbin/showfiles', 'usr/sbin/showprods', 'usr/sbin/versions',
                   'var/inst/machfile')
# Recompile the file-type tables from the selected packages. The generic
# tables on the discs predate the Applications rules and device artwork.
GENERATED = {f'usr/lib/filetype/{d}/{name}'
             for d in ('default', 'install', 'local', 'system')
             for name in ('.FTI_FILES', '.FTR_FILES', 'Makefile', d + '.otr')}
GENERATED.update('usr/lib/filetype/' + name + '.otr' for name in ('desktop', 'devices', 'cports'))


def media(release):
    # Reuse the hashes from the original installation audits, never the disks.
    results = ROOT / 'docs/results'
    if release == '6.5.22f':
        audit = json.loads((results / '2026-11-14-irix-donor-audit.json').read_text())
        labels = ('foundation1', 'foundation2', 'overlay1', 'overlay2', 'overlay3', 'applications')
        files = {label: (row['relative_path'], row['original']['sha256'])
                 for label, row in zip(labels, audit['source_media'], strict=True)}
    elif release == '6.5.30f':
        audit = json.loads((results / '2026-11-14-irix-6.5.30-audit.json').read_text())
        files = {label: ('/'.join(Path(row['path']).parts[-2:]), row['sha256'])
                 for label, row in audit['source_media'].items()}
    else:
        raise ValueError('Unsupported CD release')
    labels = ['foundation1', 'applications', 'overlay1', 'overlay2']
    if release == '6.5.30f':
        labels.append('overlay3')
    return {label: files[label] for label in labels}


def selections(release):
    rows = {}
    groups = ['plan', 'audio', 'fonts']
    if release == '6.5.22f':
        groups.extend(('video', 'recorder'))
    for group in groups:
        filename = 'iris.fonts' if group == 'fonts' else f'{release}.{group}'
        profile = ROOT / 'packaging/xiriprep/plans' / filename
        for line in profile.read_text().splitlines():
            kind, mode, src, dest, value = line.split('|')
            dest = destination(dest or PREFIX + src)
            name = absolute(src)[1:]
            if name in GENERATED:
                continue
            if dest in rows:
                raise ValueError('Duplicate target ' + dest)
            rows[dest] = dict(type={'f': 'file', 's': 'symlink', 'd': 'directory'}[kind],
                              source=name, mode=mode, value=value)
            if group == 'fonts':
                rows[dest]['disc'] = 'overlay1'
    # Xinet.image.ftr includes this by absolute name. Donors already have
    # compiled rules and don't need the extra compiler input at runtime.
    icon = 'usr/adm/appletalk/icons/XINETImage.fti'
    rows[PREFIX + '/' + icon] = dict(
        type='file', source=icon, mode='0444',
        value='a8162b988be53e500b67649b1a69c1cd0ba4e310d92d538a59f2f9d848efbe9c')
    # These are original disc records. The installed executables on a donor
    # have gone through rqs and need not be byte-identical.
    for name in INSTALLER_FILES:
        rows[PREFIX + '/' + name] = dict(
            type='file', source=name, mode='0444' if name == 'var/inst/machfile' else '0555',
            disc='foundation1' if name == 'usr/sbin/iconcatalogedit' else 'overlay1', value=None)
    validate_parents(rows)
    return rows


def alternate(name, release):
    # The installed paths are aliases. These targets are not themselves
    # entries in the desktop profiles.
    if name.startswith('usr/lib32/dmedia/') and 'converters/' in name:
        isa = 'mips3' if release == '6.5.22f' else 'mips4'
        return name.replace('lib32/', 'lib32/' + isa + '/')
    if name.startswith('usr/lib32/libpam'):
        return name.removeprefix('usr/')
    return name


def select(row, paths, candidates, release):
    # Other spellings of a byte-identical installed file include /bin/sh,
    # libGL and the unversioned DSO names. Never follow extracted symlinks.
    src, digest = row['source'], row['value']
    names = (paths[digest] if digest else set()) | {alternate(src, release)}
    options = [e for name in names for e in candidates.get(name, [])
               if e.get('mach') != 'CPUARCH=R8000']
    if 'disc' in row:
        options = [e for e in options if e['disc'] == row['disc'] and
                   e['installPath'] == src and (not digest or e['sha256'] == digest)]
    if not options:
        raise ValueError('No disc file for ' + src)
    # First prefer identical installed bytes. For files modified at install
    # time (including requickstarted ELF), prefer the matching updates.
    # Overlay 3 also contains standalone products. In particular its
    # sysadm_base libsaauth.so differs from Applications' sysadmdesktop.
    def rank(e):
        return (e['sha256'] == digest, e['installPath'] == src,
                e['disc'] in ('overlay1', 'overlay2'), e['disc'] == 'applications',
                e['disc'] == 'overlay3')
    best = max(map(rank, options))
    matches = [e for e in options if rank(e) == best]
    if len({e['sha256'] for e in matches}) != 1:
        raise ValueError('Ambiguous disc variants for ' + src)
    return min(matches, key=lambda e: (e['disc'], e['product'], e['installPath'], e['subsystem']))


def inventory(text):
    """Index the numeric fields of the pinned IDBs. Never interpret script attributes."""
    offsets = defaultdict(lambda: 13)  # 13-byte im001 header per archive
    index = defaultdict(list)
    for line in text.splitlines():
        if not line.startswith('f '):
            continue
        fields = line.split()
        name = fields[4]
        subsystem = next((f for f in fields[6:] if re.fullmatch(r'[\w+-]+\.\w+\.[\w.+-]+', f)), None)
        if not subsystem:
            continue
        image = subsystem.split('.')[1]
        numbers = {k: int(v) for k, v in re.findall(r' (off|size|cmpsize)\((\d+)\)', line)}
        size = numbers['size']
        compressed = numbers.get('cmpsize', 0)
        start = numbers.get('off', offsets[image])
        offsets[image] = start + 2 + len(name) + (compressed or size)
        match = re.search(r' mach\(([^)]*)\)', line)
        index[name, subsystem, match[1] if match else ''].append((start, size, compressed))
    return index


def disc_records(work, image, disc, selected, instigator):
    indexes = {}
    files = []
    for dest, mode, e in selected:
        product, sub = e['product'], e['subsystem']
        if not re.fullmatch(r'[\w+.-]+', product):
            raise ValueError('Invalid product ' + product)
        if product not in indexes:
            name = product + '.idb'
            subprocess.run([instigator, 'dump', image, 'dist/' + name, work],
                           check=True, stdout=subprocess.DEVNULL)
            indexes[product] = inventory((work / name).read_text(encoding='latin1'))
        key = (e['installPath'], sub, e.get('mach', ''))
        records = indexes[product][key]
        if len(records) != 1:
            raise ValueError(f'Expected one IDB record for {disc}/{product} {key}, got {records}')
        offset, size, compressed = records[0]
        archive = product + '.' + sub.split('.')[1]
        files.append((archive, offset, size, compressed, e['installPath'], e['sha256'], mode, dest))
    if not files:
        raise ValueError(f'No files selected on {disc}')
    # Teleffect is identical on the two Applications CDs. imgtools differs.
    marker = ('imgtools' if disc == 'applications' else sorted(indexes)[0]) + '.idb'
    yield ('disc', disc, image.stem, marker, sha256(work / marker))
    for record in sorted(files):
        kind = 'tool' if record[4] in INSTALLER_FILES else 'f'
        yield (kind, disc, *record)


def installer_records(directory, image, disc, instigator, paths):
    """Keep the original offsets for the few records inst -Y will read."""
    spec = json.loads((INSTALLER / 'base-media.json').read_text()).get(
        '/'.join(image.parts[-2:]))
    if spec is None:
        if disc in ('applications', 'overlay3'):
            return
        raise ValueError(f'Missing installer products for {image}')
    directory.mkdir(exist_ok=True)
    for product in spec['products']:
        for suffix in ('', '.idb', '.sw'):
            name = product + suffix
            subprocess.run([instigator, 'dump', image, 'dist/' + name, directory],
                           check=True, stdout=subprocess.DEVNULL)
            path = directory / name
            size = path.stat().st_size
            if suffix == '.idb':
                rows = inventory(path.read_text('latin1'))
            if suffix != '.sw':
                spans = [(0, size)]
            else:
                # im001 header plus the selected length/name/payload records.
                spans = [(0, 13)]
                for (target, sub, _), records in rows.items():
                    if target in paths and '.sw.' in sub:
                        for offset, plain, compressed in records:
                            spans.append((offset, 2 + len(target) + (compressed or plain)))
            with path.open('rb') as stream:
                for offset, count in sorted(spans):
                    stream.seek(offset)
                    data = stream.read(count)
                    if len(data) != count or not 0 < count <= 16 * 1024**2:
                        raise ValueError(f'Bad installer range in {name} at {offset}')
                    yield ('part', disc, name, offset, count, size, hashlib.sha256(data).hexdigest())
            path.unlink()


def build(release, directory, instigator, work):
    rows = selections(release)
    paths = defaultdict(set)
    names = set()
    for row in rows.values():
        if row['type'] == 'file':
            name = row['source']
            if row['value']:
                paths[row['value']].add(name)
            names.update((name, alternate(name, release)))
    filters = [item for name in sorted(names) for item in ('--path', name)]
    candidates = defaultdict(list)
    discs = media(release)
    for disc, (filename, digest) in discs.items():
        image = directory / filename
        if sha256(image) != digest:
            raise ValueError('Wrong disc image: ' + filename)
        subprocess.run([instigator, 'extract', '--name', disc, *filters, image, work],
                       check=True, stdout=subprocess.DEVNULL)
        for line in (work / (disc + '.jsonl')).read_text().splitlines():
            e = json.loads(line)
            if e.get('type') == 'f' and e.get('sha256') and e['installPath'] in names:
                candidates[e['installPath']].append(dict(e, disc=disc))

    chosen = defaultdict(list)
    metadata = []
    counts = Counter()
    for dest, row in rows.items():
        if row['type'] == 'file':
            e = select(row, paths, candidates, release)
            chosen[e['disc']].append((dest, row['mode'], e))
            counts['exact' if row['value'] == e['sha256'] else 'cd-specific'] += 1
        else:
            metadata.append((row['type'][0], 'tree', dest, row['value']))
            counts[row['type']] += 1
    records = []
    selected_paths = (INSTALLER / 'base-paths').read_text().split()
    for disc, (filename, _) in discs.items():
        records.extend(disc_records(work / ('index-' + disc), directory / filename,
                                    disc, chosen[disc], instigator))
        records.extend(installer_records(work / 'installer', directory / filename,
                                         disc, instigator, selected_paths))
        print(disc, len(chosen[disc]))
    records.extend(sorted(metadata))
    print(release, dict(counts))
    return ''.join('|'.join(map(str, record)) + '\n' for record in records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', choices=RELEASES, required=True)
    parser.add_argument('--media', type=Path, required=True)
    parser.add_argument('--instigator', default='instigator')
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    args.output_dir.mkdir(exist_ok=True, parents=True)
    output = args.output_dir / (args.release + '.cds')
    with tempfile.TemporaryDirectory(dir=args.output_dir) as tmp:
        plan = build(args.release, args.media, args.instigator, Path(tmp))
        with output.open('x') as out:
            out.write(plan)
    print(sha256(output), output)


if __name__ == '__main__':
    main()
