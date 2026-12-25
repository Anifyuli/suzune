<div align="center">

<img src="data/suzune.svg" alt="Suzune Simpletune logo" width="128">

# Suzune Simpletune

*Thy sound, most finely tuned*

A simple equalizer for your audio output on Linux: AutoEQ-style parametric
presets, a graphic EQ and tone controls, remembered per output device.

[![License: GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-blue)](LICENSE)
[![Release](https://img.shields.io/github/v/release/Anifyuli/suzune?include_prereleases)](https://github.com/Anifyuli/suzune/releases)
[![AppImage](https://github.com/Anifyuli/suzune/actions/workflows/appimage.yml/badge.svg)](https://github.com/Anifyuli/suzune/actions/workflows/appimage.yml)
[![Copr](https://copr.fedorainfracloud.org/coprs/anifyuliansyah/suzune/package/suzune/status_image/last_build.png)](https://copr.fedorainfracloud.org/coprs/anifyuliansyah/suzune/)
[![OBS](https://build.opensuse.org/projects/home:shukaku/packages/suzune/badge.svg?type=default)](https://build.opensuse.org/package/show/home:shukaku/suzune)

</div>

## ✨ Features

- 🎚️ **Graphic EQ and tone controls**: 10 sliders with a guide to what each range does, plus bass, treble and tilt knobs
- 🎧 **AutoEQ presets**: import a `ParametricEQ.txt` for your headphones, or start from 21 built-in presets
- 🔌 **Per-output presets**: each headphone, speaker or Bluetooth device keeps its own sound
- 📱 **Per-app control**: volume, mute and "exclude from EQ" for every playing app
- 📌 **Pinned favourites** and a quick preset switch in the system tray
- 🎨 **Your look**: light or dark theme, accent colour and visualizer style
- ⌨️ **Command line** with Bash, Zsh and Fish completion (`suzune help`)
- 🔊 **PipeWire first**, with a PulseAudio fallback

## 📦 Install

| Distro | How |
| --- | --- |
| **Fedora** 43+ | `sudo dnf copr enable anifyuliansyah/suzune && sudo dnf install suzune` |
| **openSUSE** Tumbleweed / Slowroll | [home:shukaku on OBS](https://software.opensuse.org/download/package?package=suzune&project=home:shukaku) |
| **Debian** 13+, **Ubuntu** 26.04+ | [home:shukaku on OBS](https://software.opensuse.org/download/package?package=suzune&project=home:shukaku) |
| **Anything else** | AppImage from [Releases](https://github.com/Anifyuli/suzune/releases) |

It needs `pactl` at run time, and `pw-cli` as well on PipeWire.

## 🖥️ Command line

```sh
suzune status              # output, preset and filters
suzune load "Bass Booster" # switch preset
suzune import ~/Downloads/ParametricEQ.txt
suzune tone bass_gain 4
suzune off
```

Run `suzune help` for every command.

## 🛠️ Build

You need CMake 3.21+, a C++20 compiler, Qt 6.5+ (Quick, Quick Controls 2,
Widgets, Network, Svg) and libpulse.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/suzune
```

## 📄 License

Suzune Simpletune is licensed under GPL-3.0-or-later, see [LICENSE](LICENSE).
The bundled Material icons are Apache-2.0
([data/icons/LICENSE.md](data/icons/LICENSE.md)), and the bundled Roboto font is
OFL-1.1 ([data/fonts/OFL.txt](data/fonts/OFL.txt)).

Made by **Anifyuli**.
