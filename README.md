# QUEEN MONARCA

A free tube-style compressor for Mac, for vocals, drums and mixes. VST3, Audio Unit and standalone app.

![The QUEEN MONARCA window](docs/window.png)

## Install

1. Open **QUEEN MONARCA Installer.pkg**.
2. macOS will block it, because this free project has no paid Apple Developer certificate and is not checked (notarized) by Apple. Open **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to the installer's name.
3. Follow the steps, then restart your music app and rescan plugins.

You need macOS 13 or later, on an Apple silicon or Intel Mac. Nothing goes online: no account, activation or tracking.

To remove it, run **Uninstall QUEEN MONARCA.command**.

## Controls

| Control | What it does |
|---|---|
| Input | How hard you push the tubes. With Auto gain on, the volume stays the same. |
| Threshold | Lower means more compression. |
| Attack, Release | Five steps, from 1 (slow) to 5 (fast). |
| Sidechain filter | Stops low notes from triggering the compressor. |
| Tube drive | Warmth and harmonics. |
| Low weight | Up to +3 dB of low end around 80 Hz. |
| Makeup | Brings the level back up. |
| Mix | Blends in the untouched sound. |

The tubes glow with the input level. The red light means the sound reached 0 dB; click the meter to clear it.

## Build it yourself

`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`, then `Installer/build-pkg.sh build dist` on a Mac.

## Licence

AGPLv3, see `LICENSE`. Built with [JUCE](https://juce.com). Cinzel and Barlow fonts under the Open Font License, in `Assets`.
Original code and artwork. Not connected to or endorsed by Acustica Audio or RCA.
