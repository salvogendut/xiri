"""Install through the SGI desktop on a disposable, freshly prepared Indy."""
import re
import secrets
import time

from xiri_lab import sha256

WINDOWS = 'xwininfo -root -tree'
GAME = '/emul/irix/usr/freeware/bin/xmahjongg'
HISTORY = '/emul/irix/var/inst/hist'
LINK = '/emul/irix/usr/lib/desktop/iconcatalog/pages/C/Freeware/xmahjongg'


def create_accounts(native, guest, release):
    """Confirm real account creation on the installed CD profile, after ejecting the media."""
    machine = guest.lab
    created = {}
    # A bare Return must leave the account and privilege database untouched.
    guest.command('group_hash=$(sha256 -q /etc/group)')
    machine.offset = len(machine.serial_text())
    machine.send(f'/usr/local/sbin/xiriprep --cds {release} --user declined; echo CANCEL_RC=$?')
    machine.wait(r'Create NetBSD account declined [^\n]*\[y/N\]', 60)
    native.enter(machine)
    machine.wait(r'\nCANCEL_RC=1\n', 45)
    guest.command('! id declined >/dev/null 2>&1 && test ! -e /usr/people/declined && '
                  'test "$group_hash" = "$(sha256 -q /etc/group)"')
    admin_password = 'User7' + secrets.token_hex(7)
    for login, options, groups in (
            ('deskadm', '', {'wheel', 'operator'}),
            ('deskop', ' --no-wheel', {'operator'}),
            ('deskapp', ' --no-shutdown', {'wheel'}),
            ('deskuser', ' --no-wheel --no-shutdown', set())):
        command = f'/usr/local/sbin/xiriprep --cds {release} --user {login}{options}'
        guest.command(f'! id {login} >/dev/null 2>&1')
        preview = guest.command(command + ' --check')
        machine.offset = len(machine.serial_text())
        machine.send(command + '; echo CREATE_RC=$?')
        prompt = machine.wait(r'Create NetBSD account [^\n]*\[y/N\]', 60)[0]
        for group in ('wheel', 'operator'):
            if any((group + ' access' in message) != (group in groups) for message in (preview, prompt)):
                raise ValueError(f'Unexpected {group} grant for {login}')
        native.enter(machine, 'y')
        password = admin_password if login == 'deskadm' else 'User7' + secrets.token_hex(7)
        machine.wait('New [Pp]assword:', 90)
        native.enter(machine, password)
        machine.wait(r'(?i)retype [^\n]*password:', 45)
        native.enter(machine, password)
        if machine.wait(r'\nCREATE_RC=(\d+)\n', 120)[1] != '0':
            raise RuntimeError(f'Could not create {login}')
        actual = set(guest.read_text('id -Gn ' + login).split()) & {'wheel', 'operator'}
        if actual != groups:
            raise ValueError(f'Unexpected desktop groups for {login}: {actual}')
        test = 'test' if 'operator' in groups else 'test !'
        guest.command(f"su -f {login} -c '{test} -x /sbin/shutdown' && test -x /usr/people/{login}/.xsession")
        created[login] = sorted(actual)
    return created, admin_password


def set_root_password(native, machine):
    # The disposable sysinst test normally uses an empty local console
    # password. Set a random password so accidentally skipping su fails.
    password = 'Test7' + secrets.token_hex(7)
    machine.offset = len(machine.serial_text())
    machine.send('passwd root; echo PASS_RC=$?')
    machine.wait('New [Pp]assword:', 60)
    native.enter(machine, password)
    machine.wait(r'(?i)retype [^\n]*password:', 45)
    native.enter(machine, password)
    if machine.wait(r'\nPASS_RC=(\d+)\n', 45)[1] != '0':
        raise RuntimeError('Could not set a temporary root password')
    return password


def exercise_manager(lab, guest, output, password, login):
    """Use the active 4Dwm session. Verify both the root transaction and the user launch."""
    def position(title):
        return lab.saver.position(guest, title)

    def shown(title, timeout=90):
        guest.wait_for(f"{WINDOWS} | grep -q '{title}'", timeout)
        time.sleep(2)

    def send(command):
        guest.monitor(command)
        time.sleep(.5)

    def enter(value, *, private=False):
        if private:
            # Keep even this temporary password out of monitor.log.
            guest.lab.monitor_command('key type ' + value)
            time.sleep(.5)
        else:
            send('key type ' + value)
        send('key Return')
        time.sleep(1)

    def capture(name):
        guest.lab.ci('screenshot', str(output / (name + '.png')))

    def choose(row, target):
        x, y = position('Toolchest')
        send(f'ptr move {x+77} {y+row}')
        send('ptr down left')
        send(f'ptr move {x+160} {y+row}')
        send(f'ptr move {x+160} {y+target}')
        send('ptr up left')

    guest.wait_for('test -f /CDROM/dist/fw_xmahjongg.idb', 60)
    guest.command(f'test ! -e {GAME} && test ! -L {LINK} && test -s {HISTORY}')
    choose(113, 209)  # System > Software Manager
    prompt = 'Software Manager authorization'
    shown(prompt)
    x, y = position(prompt)
    send(f'ptr click {x+98} {y+43} left')
    # Never type the credential into an administrator-name or product field.
    guest.wait_for("ps -axww -o args | grep -q '^/usr/bin/su - root -c /usr/local/libexec/xiri-software/manage'", 30)
    capture('manager-password')
    enter(password, private=True)
    shown('Software Manager media')
    enter('fw_xmahjongg')
    enter('install')

    main = 'Software Manager 4.1 -'
    shown(main, 180)
    x, y = position(main)
    send(f'ptr click {x+310} {y+152} left')
    shown('Software Manager 4.1 - Custom Installations')
    capture('manager-selection')
    send(f'ptr click {x+43} {y+513} left')
    dialog = 'askUser_popup.*550x244'
    window = f"$({WINDOWS} | awk '/{dialog}/ {{print $1; exit}}')"
    guest.wait_for(f'test -n "{window}" && xwininfo -id "{window}" | grep -q IsViewable', 360)
    capture('manager-complete')
    x, y = position(dialog)
    send(f'ptr click {x+25} {y+155} left')
    send(f'ptr click {x+508} {y+209} left')
    guest.wait_for(f'! {WINDOWS} | grep -q "Software Manager media"', 180)
    shown('"Software Manager"')
    capture('manager-new-page')
    guest.command(f'test -x {GAME} && test "$(readlink {LINK})" = {GAME} && '
                  'test -f /emul/irix/var/inst/xiri-filetypes/xmahjongg && '
                  '/emul/irix/usr/sbin/versions -r /emul/irix | '
                  """awk '$1=="I" && $2=="fw_xmahjongg.sw.xmahjongg" {game=1} """
                  """$1=="I" && $2=="fw_common.sw.index" {notes=1} END {exit !(game && notes)}'""")
    x, y = position('Software Manager"')
    send(f'ptr click {x+22} {y+62} left')
    guest.wait_for(f"""! {WINDOWS} | grep -q '"Software Manager"'""", 35)

    # A running catalog does not acquire tabs created by package hooks.
    x, y = position('Icon Catalog:')
    send(f'ptr click {x+248} {y-12} left')
    send('key ctrl+q')
    guest.wait_for(f'! {WINDOWS} | grep -q "Icon Catalog:"', 45)
    choose(94, 184)  # Find > Icon Catalog
    shown('Icon Catalog:')
    x, y = position('Icon Catalog:')
    send(f'ptr click {x+550} {y+461} left')
    shown('Icon Catalog: Freeware')
    capture('manager-freeware')
    send(f'ptr click {x+215} {y+80} left 2')
    shown('XMahjongg', 150)
    capture('manager-game')
    process = guest.read_text("ps -axww -o user,args | grep '/xmahjongg' | grep -v grep")
    if not re.search(r'^' + re.escape(login) + r'\s+\S*/xmahjongg\s*$', process, re.M):
        raise RuntimeError('Game ran under an unexpected account: ' + process)
    return dict(user=login, root_password_prompts=1, package='fw_xmahjongg.sw.xmahjongg',
                icon=LINK, game_sha256=guest.read_text('sha256 -q ' + GAME).strip(),
                screenshot=sha256(output / 'manager-game.png'))


def install_game(lab, guest, output, release, *, donor):
    password = set_root_password(lab.native, guest.lab)
    saver = lab.saver
    if donor:
        user = 'xiritest'
        saver.login_catalog(guest, saver.desktop.greeter, saver.desktop.login)
    else:
        user = 'deskadm'
        accounts, credential = create_accounts(lab.native, guest, release)

        def login(session, name):
            for value in (name, credential):
                session.lab.monitor_command('key type ' + value)
                time.sleep(.5)
                session.monitor('key Return')
                time.sleep(.5)

        saver.login_catalog(guest, saver.desktop.greeter, login, user=user)
    result = exercise_manager(lab, guest, output, password, user)
    guest.command(f'sha256 {HISTORY} {GAME} /etc/group /usr/people/{user}/.xsession >/root/game.sha')
    if not donor:
        result['created_accounts'] = accounts
        guest.command(f'/usr/local/sbin/xiriprep --cds {release} --user {user}')
    guest.command('/usr/local/sbin/xiriprep --software-cds && sha256 -c /root/game.sha')
    return result


def menu_poweroff(lab, guest, output):
    """Cancel Toolchest's request, then confirm the 4Dwm desktop menu request."""
    def send(command):
        guest.monitor(command)
        time.sleep(.65)

    def confirm(name, button):
        guest.wait_for(f'{WINDOWS} | grep -q "Shut Down System"', 45)
        x, y = lab.saver.position(guest, '"Shut Down System"')
        guest.lab.ci('screenshot', str(output / name))
        send(f'ptr click {x+button} {y+37} left')

    x, y = lab.saver.position(guest, 'XMahjongg')
    send(f'ptr click {x+975} {y+30} left')  # Quit on the game board
    guest.wait_for(f'! {WINDOWS} | grep -q XMahjongg', 45)
    x, y = lab.saver.position(guest, 'Toolchest')
    send(f'ptr move {x+77} {y+113}')
    send('ptr down left')
    send(f'ptr move {x+163} {y+118}')
    send(f'ptr move {x+163} {y+343}')
    send('ptr up left')
    confirm('cancel.png', 33)
    guest.wait_for(f'! {WINDOWS} | grep -q "Shut Down System"', 45)
    guest.command('test -s "$job/handoff" && test ! -f "$job/poweroff" && '
                  f'{WINDOWS} | grep -q "Icon Catalog:"')

    # Unobstructed desktop between winterm and the device icons at 1280x1024.
    send('ptr move 985 330')
    send('ptr down right')
    send('ptr move 1056 395')
    send('ptr up right')
    confirm('confirm.png', 108)
    deadline = time.monotonic() + 180
    while time.monotonic() < deadline:
        if 'Machine: soft power-off' in (guest.lab.directory / 'emulator.log').read_text(errors='replace'):
            guest.lab.logged_in = False
            return
        time.sleep(.5)
    raise RuntimeError('No power-off after confirmation on the desktop')
