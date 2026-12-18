"""Build private updates for the two qualified IP30 desktop disks."""
import json
from pathlib import Path
import re
import subprocess

from xiri_lab import ROOT, sha256
from xiri_lab.clock_fonts import extract_release_fonts


# The v6 desktop has the older Mesa ABI. Keep the two GLX components together.
NATIVE = {
    'Xorg': '860032d8f89f1301f189280091493d529a9f794c636c96d15cf0806a58ad76bc',
    'libglx.so.0': 'c276e620c2555f4d2094ac61518dfb8aac28200d111fd4dbeb528aa7c45e5370',
    'cdromd': '1b101071a186e6dd9dd0ed3a6da2eac78e8ef2c326ecbf604279ac77e7b352aa',
}
GUARD_SHA256 = 'a6296be308b199344a08a38daa0cc7118e4adfbc01d875de9e423a5b1dcd79a6'


def optical_files(out, *, legacy_session=True):
    runtime = ROOT/'runtime'
    files = {'cdrom.ftr': out/'cdrom.ftr', 'xiri_cdrom': runtime/'rc.d/xiri_cdrom'}
    if legacy_session:
        # Reproduce the earlier CD-ROM update with the original v6 supervisor.
        clients = (runtime/'libexec/desktop-clients.sh').read_text()
        link = re.search(r'^hosticons=.*?^fi\n', clients, re.M | re.S)
        if not link or '/var/run/xiri-cdrom/CDROM' not in link[0]:
            raise ValueError('Missing CD-ROM login code')
        (out/'cd-icon.sh').write_text(link[0])
        files['cd-icon.sh'] = out/'cd-icon.sh'
    rules = (runtime/'etc/applications.ftr').read_text()
    blocks = [block for block in rules.split('\n\n') if re.search(r'^TYPE XiriCDROM', block, re.M)]
    names = re.findall(r'^TYPE (\w+)', '\n'.join(blocks), re.M)
    if names != ['XiriCDROMEmpty', 'XiriCDROMData', 'XiriCDROMMusic', 'XiriCDROMOther']:
        raise ValueError('Unexpected CD-ROM filetype rules')
    # The Octane profile has no sound device. Retain the music artwork and eject.
    rules = '\n\n'.join(blocks).replace('/usr/local/libexec/xiri/cd-player.sh',
        '/usr/X11R7/bin/xmessage -center -title CDROM -buttons OK "This Octane has no audio output."')
    rules = re.sub(r'^    MENUCMD "SGI CD Player" .*\n', '', rules, flags=re.M)
    (out/'cdrom.ftr').write_text(rules + '\n')
    return files


def session_files(out, release, tools, disc):
    """Take only the selected profiles' files from the matching savers-v2 CD."""
    profiles = ROOT/'profiles'
    profile = json.loads((profiles/f'irix-{release}-xlock-savers-v1.json').read_text())
    native = json.loads((profiles/'netbsd-sgimips-indy-11.99.11-saver-v1.json').read_text())
    extmod = native['artifacts']['extmod']['sha256']
    read = ['isoinfo', '-R', '-i', disc, '-x']
    if (profile['release'] != release or
            subprocess.check_output([*read, '/release']).strip() != release.encode()):
        raise ValueError('Expected the savers-v2 CD for IRIX ' + release)
    if sha256(tools/'session-guard') != GUARD_SHA256:
        raise ValueError('Wrong IP30 desktop session supervisor')
    runtime = ROOT/'runtime'
    files = {'session-guard': tools/'session-guard',
             'desktop-clients.sh': runtime/'libexec/desktop-clients.sh',
             'toolchest.chestrc': runtime/'etc/toolchest.chestrc',
             'xiri-poweroff': runtime/'bin/xiri-poweroff',
             'install-xorg.sh': ROOT/'lab/sgi-saver/install-xorg.sh',
             'session.sh': Path(__file__).with_name('prepare-session.sh')}

    def extract(name, digest):
        target = out/name
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open('xb') as stream:
            subprocess.run([*read, '/' + name], stdout=stream, check=True)
        if sha256(target) != digest:
            raise ValueError('Unexpected saver component: ' + name)
        files[name] = target

    extract('libextmod.so.0', extmod)
    (out/'module.sha256').write_text(extmod + '\n')
    files['module.sha256'] = out/'module.sha256'
    # These v6 references predate xiriprep receipts. Use only our manifest
    # and installer, never commands, permissions or path lists from the disc.
    inventory = []
    for path, entry in profile['paths'].items():
        extract('files' + path, entry['sha256'])
        mode = '444' if path.startswith('/usr/lib/X11/savers/defaults/') else '555'
        inventory.append(f'{mode} {path[1:]}\n')
    (out/'savers.list').write_text(''.join(inventory))
    files['savers.list'] = out/'savers.list'
    return files


def prepare_desktop(out, disk, tools, overlay, savers=None):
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
    release = versions.pop() + 'f'
    if savers:
        files.update(session_files(out, release, tools, savers))
    fonts = extract_release_fonts(release, overlay, tools/'instigator', out)
    files.update({path.name: path for path in fonts.values()})
    files.update(optical_files(out, legacy_session=not savers))
    return files
