# Octane GE11 triangle and Z test

NetBSD submitted a complete frame through the Octane's HQ4 command FIFO.
The kernel used a single context, the PROM video timing and two disjoint
400×300 windows. This runs before Xorg. The test kernel excludes hq4fb so
no other writer can affect the result. IRIS models GE11 commands directly.
Physical boards would also need their own initialization and microcode.

![Two triangular overlap tests captured from the emulated Octane](2026-12-18-octane-geometry.png)

Blue is nearer and drawn first. The left window has depth testing disabled.
On the right the depth test preserves blue across 9,749 overlapping pixels.
The [checker](../../lab/ip30-impact/geometry.py) computes the two projected
masks with integer edge equations at pixel centres. It checks every colour
and the entire background separately.

| Board | Private disk base | HQ4 submissions | Bad interior / exterior pixels | Depth wins |
| --- | --- | ---: | ---: | ---: |
| Solid IMPACT | 6.5.22 | 1 | 0 / 0 | 9,749 |
| High IMPACT | 6.5.30 | 1 | 0 / 0 | 9,749 |
| No graphics | 6.5.22 | 0 | — | — |

All three reached a native single-user shell with read-only root and halted
cleanly. Both boards reported widget 12, ID `0xc003555`. The PNG files
were byte-identical. The test used the IRIS tree documented in
[the HQ4 upload run](2026-12-18-octane-uploads.md). The IRIX payloads were
idle. Only native NetBSD code ran.

The next test runs [indirect GLX in a 4Dwm window](2026-12-18-octane-glx.md).

Build `sys/arch/sgimips/conf/XIRI_IP30_HQ4_GL` with the Octane kernel
toolchain. Use a fresh output directory for each board.

```sh
python3 lab/ip30-impact/check.py --geometry --board solidimpact \
  --kernel "$kernel" --firmware "$serial_firmware" --emulator "$iris_bin" \
  --disk "$octane22" --output "$results/solid"
```

Repeat with `highimpact` and the 6.5.30 disk, then `none` and the
6.5.22 disk. The recorded kernel SHA-256 was
`396d8572617be78c0738e6a18dc6e71608142eaba3ed560086391173f9b01a4e`.
The captured PNG SHA-256 was
`053635095d1604ef3265c181a784dccd9e076b4bea7883c00ad72c50df0ba7e8`.
