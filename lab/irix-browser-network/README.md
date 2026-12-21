# IRIX stream socket probes

Build on the host with the NetBSD MIPS64 tools. The script writes two
freestanding executables for each vendor ABI.

```sh
lab/irix-browser-network/build-probes.sh .work/netbsd-octane-build/tools .work/socket-error-probes
```

## Local and TCP buffer sizes

Copy `buf-o32` and `buf-n32` into an executable directory in the guest.
Each can run as an ordinary user. These probes open unconnected streams.

```sh
./buf-o32 > buf-o32.out && od -An -td4 buf-o32.out
./buf-n32 > buf-n32.out && od -An -td4 buf-n32.out
```

Each 512-byte output contains sixteen records of eight big-endian signed
32-bit words. Each record gives the domain, option, requested bytes, set
status, get status, returned bytes, returned length and a reserved zero.
A zero request reads the initial value without setting it. The remaining
requests set 8192, 65536 and 131072 bytes in sequence. Both status words
should be zero, the returned length four and the returned byte count the
requested size.

| Stream and option | IRIX 6.5.22f and 6.5.30f | XiriBSD Octane with the updated module |
|---|---:|---:|
| Local (1), send (4097) and receive (4098) | 131072 | 131072 |
| TCP (2), send and receive | 61440 | 32768 |

These are initial byte counts. The module requests the local defaults on
`socket(1,2,0)` subject to native limits. Native sockets, TCP defaults
and `socketpair` keep their existing settings. Connected streams can
report different values as data moves.

## Pending errors

Copy `so-o32` and `so-n32` to an executable directory in the guest. Run each
under an ordinary account, with TCP port 40849 unused on the guest loopback
interface. Each executable writes sixteen big-endian 32-bit words. On IRIX
or NetBSD/sgimips, inspect them with the following command.

```sh
./so-o32 > o32.out && od -An -td4 o32.out
./so-n32 > n32.out && od -An -td4 n32.out
```

Both programs produced the following values on original IRIX 6.5.22f and
both updated Xiri Indys.

```text
0 0 4 0
-150 1 0 146
0 0 0 16777215
1 -14 -9 0
```

The first line checks a new socket and enables nonblocking mode. The second
records the connect, readiness and pending refusal. The third reads the error
again, then requests one byte in a four-byte word initialized to all ones. The
fourth records the one-byte length and the return values for a null length
pointer, invalid descriptor and null value pointer. A recorded negative
value represents an IRIX errno.

[Browser diagnosis and image qualification](../../docs/results/2026-11-25-mozilla-http.md).
