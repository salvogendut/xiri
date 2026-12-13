"""Shared inventories for xdm image preparation and cold-boot checks."""
import json

from . import sha256


def support_files(bundle, seed):
    files = {f['netbsd_destination']: f['sha256'] for f in
             json.loads((bundle/'copy-ledger.json').read_text())['files']
             if f['type'] == 'file'}
    files.update(seed['staged'])
    if seed.get('desktop_services'):
        assert sha256(bundle/'bitmap-copy-ledger.json') == seed['bitmap_ledger_sha256']
        files.update({f['netbsd_destination']: f['sha256'] for f in
                      json.loads((bundle/'bitmap-copy-ledger.json').read_text())['files']
                      if f['type'] == 'file'})
    files.update(seed['installed_files'])
    # Native rc.d regenerates the kernel-version prefix at each boot. The
    # preparation record retains its initial hash, not an immutable contract.
    files.pop('/etc/motd', None)
    # Native account administration is reflected at boot by xiri-sync-users.
    # These are generated lookup tables, not imported immutable payload.
    if '/usr/local/sbin/xiri-sync-users' in seed['installed_files']:
        files.pop('/emul/irix/etc/passwd', None)
        files.pop('/emul/irix/etc/group', None)
    return files


def runtime_files():
    paths = ['/usr/local/bin/'+s for s in ('xiri-desktop','xiri-session','xiri-launch','xiri-logout')]
    paths += ['/usr/local/libexec/xiri/'+s for s in ('session-guard','x11-check','save-session','drop-bridge','desktop-clients.sh','setup-pty.sh')]
    paths += ['/usr/local/sbin/xiri-update-filetypes', '/usr/local/share/xiri/netbsd.ftr',
              '/usr/local/share/xiri/applications.ftr',
              '/emul/irix/usr/lib/filetype/desktop.otr']
    paths += ['/usr/local/sbin/xiri-sync-users', '/usr/local/bin/xiri-account-map',
              '/usr/local/libexec/xiri/sgi-colours.awk']
    paths += ['/emul/irix/usr/sbin/schemebr']
    paths += ['/usr/libexec/xiri-shell','/etc/xiri/session.conf','/etc/xiri/fam.conf',
              '/etc/xiri/Xresources',
              '/etc/xiri/xdm/Xservers','/etc/xiri/xdm/Xresources',
              '/usr/local/share/xiri/xdm.xsession', '/usr/local/share/xiri/xdm-logo.xpm',
              '/usr/local/share/xiri/desktop-Xresources',
              '/usr/people/xiritest/.xsession',
              '/etc/ttys','/etc/motd']
    paths += ['/usr/local/libexec/xiri/stop-sessions', '/usr/local/libexec/xiri/cdromd',
              '/usr/local/libexec/xiri/cd-player.sh', '/usr/local/libexec/xiri/recorder-microphone',
              '/usr/local/libexec/xiri/recorder-audio.so', '/usr/local/libexec/xiri/videod-local.so',
              '/usr/local/libexec/xiri/videod-peer.so', '/usr/local/bin/videoin', '/usr/local/bin/mediarecorder',
              '/usr/local/bin/mediaplayer',
              '/usr/local/libexec/xiri/videoin-x11.so',
              '/usr/local/share/xiri/microphone', '/usr/local/share/xiri/camera']
    services = ('xiri_devices','xiri_famd','xiri_sessions','xiri_cdrom','xiri_videod')
    paths += ['/etc/rc.d/'+s for s in services]
    paths += ['/etc/rc.conf.d/'+s for s in (*services,'rpcbind','xdm')]
    return paths
