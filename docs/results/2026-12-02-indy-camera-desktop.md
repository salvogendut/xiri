# IndyCam on the XiriBSD desktop

On an emulated R4400 Indy with a 6.5.22f donor, logging in at xdm as `xiritest` created the SGI **camera** icon below the Dumpster. The test used the digital NTSC pattern. A second cold boot of the same disk with the camera disconnected removed the icon from the same user's desktop. [XiriBSD screenshot](2026-12-02-xiribsd-indy-camera.png)

| Configuration | Observation |
| --- | --- |
| Original IRIX 6.5.22f, digital source attached | The VINO record from `SGI_INVENT` was (class 12, type 3, controller 0, unit 0, state 16). SGI’s `genDeviceIcons` selected its camera rule. |
| Original IRIX 6.5.22f, source off | `hinv` reported VINO revision 0 and “IndyCam not connected”. |
| XiriBSD, digital source attached | `drvctl -pn vino0 indycam-present` returned true. The vendor inventory matched the original. Four native reads as `xiritest` returned 640×480 UYVY frames, each with 320 correct colour-bar rows. Between each pair 92,708 ramp pixels changed. |
| XiriBSD, source off | The property returned false. The VINO board remained in the vendor inventory with state 0. After login `XiriCameraDB` was empty and its camera link was gone. |
| XiriBSD with the 6.5.30f O2 donor | Two runs of `xiriprep` and an ordinary 4Dwm login passed. The importer skipped the Indy VINO server and board library. |

The 6.5.22f desktop uses the Indy-specific rule from the donor's `/var/X11/xdm/DefaultDeviceList`. SGI’s `genDeviceIcons` reads the compatibility module's inventory and passes its result to `bgicons`. The latter maintains `XiriCameraDB` in the user's host icon directory. The generated link retains the original device model and the donor's Media Recorder action. [Session script](../../runtime/libexec/desktop-clients.sh) · [Donor file list](../../packaging/xiriprep/plans/6.5.22f.video)

## Video Panel

Double-clicking **Icon Catalog → ControlPanels → videopanel** as `xiritest` opened the SGI panel with IndyCam selected. Its **Signal Controls** changed the gain reported by the native driver. [Panel and desktop screenshot](2026-12-02-xiribsd-video-panel.png) · [Control measurements and SGI ABI checks](2026-12-02-xiribsd-video-panel.md)

The test used IRIS's NTSC pattern. Manual red and blue balance, saturation and analog decoder controls remain unsupported. SGI Media Recorder movie capture and the Video In preview still need the digital-media buffer pool used by the donor. [Original IRIX capture trace](2026-12-02-indy-video-frame-pools.md)

The revision 03 clean-install run repeated the check on the first desktop
boot after `xiriprep`. SGI Video Panel connected to the boot-managed server.
Five native 640×480 frames each contained 320 correct colour-bar rows, with
92,708 to 93,324 changed pixels between successive frames in the moving ramp.
Both donor installations also reached a separate native ctwm session and
powered off cleanly. [Installer and release checks](2026-12-02-indy-installer.md)
