#!/usr/bin/env python3
"""Extract the private Octane demo profile from the owner's SGI CDs."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT/'scripts'), str(ROOT/'lab/ip30-impact')]
from graphics_media import checked, demo_layers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', choices=('6.5.22', '6.5.30'), required=True)
    parser.add_argument('--instigator', type=Path, required=True)
    for name in ('foundation1', 'overlay1', 'overlay2', 'overlay3', 'octane'):
        parser.add_argument('--' + name, type=Path, metavar='ISO',
                            required=name in ('foundation1', 'overlay1', 'overlay3'))
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.release == '6.5.22' and not args.overlay2:
        parser.error('6.5.22 Inventor needs --overlay2')
    if os.path.lexists(args.output):
        parser.error('use a new output directory')
    layers = demo_layers(args.release, bool(args.octane))
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as work:
        root = Path(work)
        dest = root/'vendor'
        for layer, files in layers.items():
            image = getattr(args, layer)
            if not image.is_file() or not image.stat().st_size:
                parser.error(f'missing or empty {layer} image')
            cmd = [args.instigator.resolve(), 'extract', '--name', layer]
            if layer == 'octane':
                cmd.extend(['--dist', 'install'])
            if layer in ('overlay2', 'overlay3'):
                # The 6.5.30 disc also has developer variants at the
                # Inventor library paths. Select the runtime products.
                for subsystem in ('inventor_eoe.*', 'performer_demo.*',
                                  'performer_eoe.*', 'shader_eoe.*'):
                    cmd.extend(['--subsystem', subsystem])
            for name in files:
                cmd.extend(['--path', name])
            # A failed Octane extraction can otherwise echo 73 paths
            # and hide the diagnostic that identifies the wrong disc.
            try:
                subprocess.run([*cmd, image.resolve(), root], check=True)
            except subprocess.CalledProcessError as exc:
                parser.exit(1, f'{layer}: extraction from {image} failed '
                               f'(Instigator exit {exc.returncode})\n')
            except OSError as exc:
                parser.exit(1, f'cannot run Instigator: {exc}\n')
            for name, digest in files.items():
                try:
                    source = checked(root/layer, name, digest)
                except ValueError as exc:
                    parser.exit(1, f'{args.release} {layer} ({image}): {exc}\n')
                target = dest/name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, target)
        dest.rename(args.output)
    print(f'{args.release} demo files verified in {args.output}')


if __name__ == '__main__':
    main()
