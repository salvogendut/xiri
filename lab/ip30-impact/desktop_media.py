"""Backport the optical desktop and SGI Clock to the two qualified IP30 disks."""
import json
from pathlib import Path
import re

from xiri_lab import ROOT, sha256
from xiri_lab.clock_fonts import extract_release_fonts


# The v6 desktop has the older Mesa ABI. Keep the two GLX components together.
NATIVE = {
    'Xorg': '860032d8f89f1301f189280091493d529a9f794c636c96d15cf0806a58ad76bc',
    'libglx.so.0': 'c276e620c2555f4d2094ac61518dfb8aac28200d111fd4dbeb528aa7c45e5370',
    'cdromd': '1b101071a186e6dd9dd0ed3a6da2eac78e8ef2c326ecbf604279ac77e7b352aa',
}


def optical_files(out):
    # Keep the older session supervisor. Only take the CD link and its types
    # from today's desktop, without also enabling Indy audio and camera actions.
    runtime = ROOT/'runtime'
    clients = (runtime/'libexec/desktop-clients.sh').read_text()
    link = re.search(r'^hosticons=.*?^fi\n', clients, re.M | re.S)
    if not link or '/var/run/xiri-cdrom/CDROM' not in link[0]:
        raise ValueError('Missing CD-ROM login code')
    rules = (runtime/'etc/applications.ftr').read_text()
    blocks = [block for block in rules.split('\n\n') if re.search(r'^TYPE XiriCDROM', block, re.M)]
    names = re.findall(r'^TYPE (\w+)', '\n'.join(blocks), re.M)
    if names != ['XiriCDROMEmpty', 'XiriCDROMData', 'XiriCDROMMusic', 'XiriCDROMOther']:
        raise ValueError('Unexpected CD-ROM filetype rules')
    # The Octane profile has no sound device. Retain the music artwork and eject.
    rules = '\n\n'.join(blocks).replace('/usr/local/libexec/xiri/cd-player.sh',
        '/usr/X11R7/bin/xmessage -center -title CDROM -buttons OK "This Octane has no audio output."')
    rules = re.sub(r'^    MENUCMD "SGI CD Player" .*\n', '', rules, flags=re.M)
    (out/'cd-icon.sh').write_text(link[0])
    (out/'cdrom.ftr').write_text(rules + '\n')
    return {'cd-icon.sh': out/'cd-icon.sh', 'cdrom.ftr': out/'cdrom.ftr',
            'xiri_cdrom': runtime/'rc.d/xiri_cdrom'}


def prepare_desktop(out, disk, tools, overlay):
    receipt = json.loads((disk.parent/'qualification.json').read_text())
    versions = {receipt[k] for k in ('irix', 'release') if k in receipt}
    if (len(versions) != 1 or not versions <= {'6.5.22', '6.5.30'}
            or receipt.get('model') != 'ip30' or not receipt.get('passed')
            or receipt['chd_sha256'] != sha256(disk)):
        raise ValueError('Expected a qualified IP30 reference disk')
    files = {'desktop.sh': Path(__file__).with_name('prepare-desktop.sh')}
    for name, digest in NATIVE.items():
        if sha256(tools/name) != digest:
            raise ValueError('Wrong IP30 desktop component: ' + name)
        files[name] = tools/name
    fonts = extract_release_fonts(versions.pop() + 'f', overlay, tools/'instigator', out)
    files.update({path.name: path for path in fonts.values()})
    files.update(optical_files(out))
    return files
