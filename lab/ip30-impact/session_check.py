"""Verify the saver panel and the two 4Dwm shutdown paths with PS/2 input."""
import time

from desktop_check import click, login, move, saver
from xiri_lab import sha256


def open_panel(guest):
    guest.command('xset m 1/1 0')
    x, y = saver.position(guest, 'Icon Catalog:')
    click(guest, x+760, y-14)
    click(guest, x+315, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: ControlPanels"', 60)
    time.sleep(3)
    click(guest, x+638, y+148, 2)
    panel = '"ScreenSaver"[)] +300x420'
    guest.wait_for("xwininfo -root -tree | grep -Eq '" + panel + "'", 60)
    time.sleep(2)
    return saver.position(guest, panel)


def select(guest, x, y):
    click(guest, x, y)
    time.sleep(1)


def check_session(guest, out, record):
    """Run after the optical test has left the display at the greeter."""
    lab = guest.lab
    components = record['components']
    for name, path in (('session-guard', '/usr/local/libexec/xiri/session-guard'),
                       ('desktop-clients.sh', '/usr/local/libexec/xiri/desktop-clients.sh'),
                       ('toolchest.chestrc', '/usr/local/share/xiri/toolchest.chestrc'),
                       ('xiri-poweroff', '/usr/local/bin/xiri-poweroff'),
                       ('libextmod.so.0', '/usr/X11R7/lib/modules/extensions/libextmod.so.0')):
        guest.command(f'test "$(sha256 -q {path})" = {components[name]}')
    guest.command("""su -f xiritest -c 'test -x /sbin/shutdown' && """
                  """su -f netbsdtest -c 'test ! -x /sbin/shutdown'""")
    groups = guest.read_text('id -Gn xiritest').split()
    if set(groups) != {'xiritest', 'xiritest-extra', 'operator'}:
        raise ValueError(f'Unexpected groups for xiritest: {groups}')
    result = saver.check_session(guest, check_next_login=True, login=login,
                                 panel=open_panel, select=select)
    for name in ('settings', 'demo', 'idle', 'next-login'):
        for src in lab.directory.glob(name+'*.png'):
            if src.parent != out:
                src.rename(out/src.name)
    saver.login_catalog(guest, saver.desktop.greeter, login)
    guest.command('xset m 1/1 0 && xset q | grep -Eq "timeout: +0 " && '
                  'grep -q /usr/local/bin/xiri-poweroff "$job/4Dwmrc"')
    result['groups'] = groups
    confirm = 'desktop' if record['irix'] == '6.5.22' else 'toolchest'
    menu_shutdown(guest, out, confirm)
    result['confirmed'] = confirm
    result['cancelled'] = 'toolchest' if confirm == 'desktop' else 'desktop'
    result['screenshots'] = {p.name: sha256(p) for p in sorted(out.glob('*.png'))}
    return result


def menu_shutdown(guest, out, confirm):
    """Cancel one request, then power down from the other menu."""
    def mouse(dx, dy, buttons):
        guest.monitor(f'ps2 mouse {dx} {dy} {buttons}')
        time.sleep(.65)

    def choose(menu, button):
        if menu == 'toolchest':
            x, y = saver.position(guest, 'Toolchest')
            click(guest, x+5, y-12)
            move(guest, x+77, y+113)
            mouse(0, 0, 1)
            mouse(86, 5, 1)
            mouse(0, 225, 1)
        else:
            move(guest, 985, 330)
            mouse(0, 0, 2)
            mouse(71, 65, 2)
        guest.monitor('screen shot ' + str(out/(menu+'-menu.png')))
        mouse(0, 0, 0)
        guest.wait_for('xwininfo -root -tree | grep -q "Shut Down System"', 45)
        x, y = saver.position(guest, '"Shut Down System"')
        guest.monitor('screen shot ' + str(out/(menu+'-dialog.png')))
        click(guest, x+button, y+37)

    choose('toolchest' if confirm == 'desktop' else 'desktop', 33)
    guest.wait_for('! xwininfo -root -tree | grep -q "Shut Down System"', 45)
    guest.command('test -s "$job/handoff" && test ! -f "$job/poweroff" && '
                  'test ! -f "$job/logout" && xwininfo -root -tree | grep -q "Icon Catalog:"')
    choose(confirm, 108)
    lab = guest.lab
    # A shutdown started by xdm has no controlling serial terminal.
    # Check the kernel's sync and unmount messages and IRIS's power event.
    lab.wait(r'syncing disks\.\.\. done', 180)
    lab.logged_in = False
    lab.wait('unmounting done', 120)
    lab.wait('powering off', 60)
    for _ in range(120):
        if 'Machine: soft power-off' in (lab.directory/'emulator.log').read_text(errors='replace'):
            lab.clean_shutdown = True
            return
        time.sleep(.5)
    raise RuntimeError('IRIS did not observe a soft power-off')
