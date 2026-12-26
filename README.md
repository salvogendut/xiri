<p align="center">
  <a href="xiri-logo.png"><img src="xiri-logo.png" width="320" alt="XiriBSD logo"></a>
</p>

# Xiri

Xiri runs the original SGI IRIX desktop and MIPS applications on NetBSD.
Its goal is to keep SGI workstations useful with a maintained operating system
and the desktop their users know, including 4Dwm, Toolchest, Icon Catalog,
File Manager and winterm.

A boot-loaded NetBSD kernel module implements the IRIX interfaces that the
original binaries expect. NetBSD supplies the drivers, Xorg and xdm login.
Each user can select the IRIX desktop or keep their native NetBSD session.
[Architecture](docs/ARCHITECTURE.md) · [Per-user desktop setup](docs/IRIX-SOFTWARE.md#selecting-the-irix-desktop-for-a-user)

## Install Xiri

The standard way to create a Xiri system is to **install XiriBSD, then run
`xiriprep` as root on the installed machine**. The Indy is the reference platform.
The [native installer](docs/INSTALL-INDY-PRISMATIC.md) contains NetBSD,
Xiri and import instructions. You supply the IRIX software from either source.

| Your media | Run one command for your NetBSD login |
| --- | --- |
| [Installed IRIX disk](docs/XIRIPREP.md#read-a-donor-from-external-media) in CHD or raw format | `/usr/local/sbin/xiriprep --source /mnt/irix.chd --user alice` |
| [Original IRIX CDs](docs/XIRIPREP.md#read-original-irix-cds) for 6.5.22f or 6.5.30f | `/usr/local/sbin/xiriprep --cds 6.5.22f --user alice` |

On the first import, `xiriprep` installs the shared 4Dwm desktop, fonts and
native services. Review [account permissions](docs/XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account)
before creating a user. Reboot and log in through xdm as the selected user.
Other users keep their own desktop. [Install applications with SGI Software Manager](docs/XIRIPREP.md#install-software-from-4dwm) · [Build the native Indy ISO](docs/XIRI-INSTALLATION.md#build-the-native-indy-iso) · [Try a tested desktop image](docs/XIRI-IMAGE.md#indy-images-created-with-xiriprep)

The [XiriBSD project website](https://xiribsd.org/) supports development and
distribution of XiriBSD. ISO and CHD images will be available there when they
are ready.

## Platform status

All results below are from **IRIS emulation**. Each machine boots NetBSD
to full-screen xdm and runs both the IRIX 4Dwm session and native NetBSD
ctwm with the 6.5.22 and 6.5.30 disk images. Physical testing is still ahead.

| SGI workstation | Tested configuration | What works in emulation |
| --- | --- | --- |
| Indy | R4400 (6.5.22f) or R5000 (6.5.30f), Newport | [Installer revision 08](docs/results/2026-12-17-indy-installer-08.md) supports donor images and original CDs. Accelerated 2D and experimental [3D](docs/results/2026-12-15-indy-maze-rows.md) are enabled by default on 24-bit Newport. [Audio playback](docs/XIRI-IMAGE.md#clean-indy-audio-images) and [microphone recording](docs/results/2026-11-27-indy-microphone.md) work on both releases. |
| Indigo2 | R10000, High IMPACT | Graphical boot console and Xorg desktop with accelerated rectangle fills. [Graphics checks](docs/results/2026-11-22-ip28-2d.md) |
| O2 | R10000, CRIME graphics | Accelerated Xorg desktop, graphical boot console, persistent SCSI storage and MEC Ethernet. [Display](docs/results/2026-11-23-o2-frame.md) · [Disk and networking](docs/results/2026-11-23-o2-io.md) |
| Octane | R10000, Solid IMPACT (6.5.22) or High IMPACT (6.5.30) | [SCSI boot, serial, RTC and Ethernet](docs/results/2026-12-18-octane-io.md). [4Dwm, SGI demos and IMPACT 3D](docs/results/2026-12-21-octane-submit.md). [Clock, CD-ROM, screen savers and shutdown](docs/results/2026-12-18-octane-session.md). [Personal Video preview on 6.5.30](docs/results/2026-12-26-octane-personal-video.md) |

[Octane 3D and mouse tests](docs/results/2026-12-22-octane-strips.md) ·
[Indigo2, O2 and earlier Octane launchers and screenshots](docs/results/2026-11-26-platform-v6.md)

## Roadmap

- **Desktop compatibility.** Complete everyday workflows in the original desktop and applications, including file operations, saved sessions and multimedia.
- **Installation and updates.** Keep reproducible original-media installs for both releases and test independently supplied disks. Extend update and recovery coverage on installed desktops. [Installation plan](docs/XIRI-INSTALLATION.md#donor-preparation-roadmap)
- **Physical workstations.** Qualify the Indy on real hardware, then extend testing to the Indigo2, Octane and O2. [Boot an Indy using BlueSCSI v1](docs/INSTALL-INDY-BLUESCSI.md)

[Full roadmap](docs/ROADMAP.md) · [Development history and test results](docs/HISTORY.md)

## Development

This repository contains the session runtime, installers and test tools.
The kernel lives in the NetBSD-xiri fork (`../NetBSD-xiri`, branch `xiri`).
The main test environment is the IRIS fork (`../iris`, branch `xiri`) with the
Prismatic graphical frontend (`../prismatic`).
[NetBSD-xiri](https://github.com/salvogendut/NetBSD-xiri/tree/xiri) · [IRIS](https://github.com/salvogendut/iris/tree/xiri) · [Prismatic](https://github.com/salvogendut/prismatic) · [Development guide](docs/DEVELOPMENT.md)
