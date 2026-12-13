/* Exercise the process assumptions of SGI Media Recorder without a video device.
 * The controller collects a byte from the orphan after its intermediate parent
 * exits. The presence of a pipe reader or a sleeping PID cannot pass the test. */
typedef unsigned int word;
struct reply { word value, second, error; };
extern void probe_call(word, const word *, struct reply *);
extern void spawn_call(word, const word *, struct reply *);
extern void child_entry(void);
word entry_regs[12];
static volatile word nested, intermediate, heap_address;
static word gates[2];

static struct reply
call(word nr, word a, word b, word c)
{
    word args[6] = { a, b, c, 0, 0, 0 };
    struct reply r;
    probe_call(nr, args, &r);
    return r;
}

static int
gate(word op, unsigned index)
{
    static const word request[2][16] = {
        { 1002, 0, 0, (word)&gates[0], 2U << 16 },
        { 1002, 0, 0, (word)&gates[1], 2U << 16 }
    };
    struct reply r = call(1223, op, (word)request[index], 0);
    return r.error ? (int)r.value : 0;
}

static int
parent_exit(int arm)
{
    struct reply result = call(1042, 0, 0, 0);
    struct reply ready = call(1042, 0, 0, 0);
    struct reply family = call(1002, 0, 0, 0);
    char byte = 0;
    word info[32];
    if (result.error || ready.error || family.error)
        return 10;
    if (!family.second) {
        call(1006, result.second, 0, 0);
        call(1006, ready.value, 0, 0);
        call(1006, ready.second, 0, 0);
        word wait[6] = { 0, family.value, (word)info, 1, 0, 0 };
        struct reply reaped;
        probe_call(1170, wait, &reaped);
        if (reaped.error || info[5])
            return 16;
        struct reply end = call(1003, result.value, (word)&byte, 1);
        return end.error || end.value != 1 || byte != 'Y' ? 11 : 0;
    }
    call(1006, result.value, 0, 0);
    if (call(1130, 12, 0, 0).error)
        return 12;
    struct reply leaf = call(1002, 0, 0, 0);
    if (leaf.error)
        return 13;
    if (!leaf.second) {
        call(1006, ready.second, 0, 0);
        struct reply end = call(1003, ready.value, (word)&byte, 1);
        return !end.error && end.value == 1 && byte == 'R' ? 0 : 14;
    }
    static const word mask[4] = { 1 }, action[8] = { 0 };
    word wait_args[6] = { 1, (word)action, 0, 0, 0, 0 };
    struct reply disposition;
    probe_call(1162, wait_args, &disposition);
    if (disposition.error || call(1164, 1, (word)mask, 0).error ||
        (arm && call(1130, 12, 0, 0).error))
        return 15;
    call(1006, ready.value, 0, 0);
    call(1004, ready.second, (word)"R", 1);
    word timeout[2] = { arm ? 5 : 1, 0 };
    struct reply hup = call(1166, (word)mask, (word)info, (word)timeout);
    byte = (arm ? !hup.error && info[0] == 1 : hup.error && hup.value == 11) ? 'Y' : 'N';
    call(1004, result.second, (word)&byte, 1);
    return 0;
}

static int
worker(word depth)
{
    word args[6] = { (word)child_entry, 0x7f, depth, 0, 0, 0 }, status[32];
    struct reply r;
    spawn_call(1129, args, &r);
    if (r.error)
        return 21;
    word wait[6] = { 0, r.value, (word)status, 1, 0, 0 };
    probe_call(1170, wait, &r);
    return r.error ? 22 : status[5];
}

int
child_main(void *arg)
{
    word pid = call(1020, 0, 0, 0).value;
    if (pid != *(volatile word *)0x200e00)
        return 23;
    if ((word)arg == 3)
        return gate(2, 0) || gate(4, 1) || gate(4, 1) ? 27 : 0;
    if ((word)arg == 2) {
        nested = pid;
        if (call(1130, 14, 0, 0).value != 3 ||
            *(volatile word *)heap_address != 0x1234)
            return 24;
        *(volatile word *)heap_address = 0x5678;
        return 0;
    }
    intermediate = pid;
    if (call(1017, heap_address + 8192, 0, 0).error)
        return 25;
    *(volatile word *)heap_address = 0x1234;
    return worker(2);
}

int
main(int argc, char **argv)
{
    if (argc != 2)
        return 1;
    if (argv[1][0] == 'c') {
        struct reply flush = call(1150, (word)gates, sizeof(gates), 2);
        struct reply invalid = call(1150, (word)gates, sizeof(gates), 99);
        return flush.error || flush.value || !invalid.error || invalid.value != 22 ? 32 : 0;
    }
    if (argv[1][0] == 'h')
        return parent_exit(1);
    if (argv[1][0] == 'i')
        return parent_exit(0);
    if (argv[1][0] == 's') {
        word args[6] = { (word)child_entry, 0x7f, 3, 0, 0, 0 }, status[32];
        struct reply r;
        spawn_call(1129, args, &r);
        if (r.error)
            return 28;
        if (gate(4, 0) || gate(2, 1))
            return 29;
        word wait[6] = { 0, r.value, (word)status, 1, 0, 0 };
        probe_call(1170, wait, &r);
        if (r.error || status[5])
            return 30;
        return gate(2, 1) ? 31 : 0;
    }
    if (argv[1][0] != 't')
        return 2;
    heap_address = 0x804000; /* beyond the probe's one RW segment at 0x800000 */
    int result = worker(1);
    if (result)
        return result;
    return nested && intermediate && nested != intermediate &&
        *(volatile word *)heap_address == 0x5678 ? 0 : 26;
}
