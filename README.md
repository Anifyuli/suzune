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

<p><a href="https://flatpark.org/apps/io.github.anifyuli.suzune/"><img src="https://flatpark.org/badges/get-it-on-flatpark.svg" alt="Get it on FlatPark" height="48"></a></p>

**[Install](#-install)** · **[Laptop speakers](#-presets-for-laptop-speakers)** · **[Headphones](#-import-a-preset-for-your-headphones)** · **[Command line](#-command-line)** · **[Build](#-build)**

<p><img src="data/screenshots/equalizer.png" alt="The equalizer: spectrum, response curve and ten sliders" width="720"></p>

| <img src="data/screenshots/compare.png" alt="Original or with EQ" width="270"><br>**Fair A/B** | <img src="data/screenshots/presets.png" alt="Presets" width="270"><br>**Presets** | <img src="data/screenshots/autoeq.png" alt="AutoEQ search" width="270"><br>**Find your headphones** |
| :---: | :---: | :---: |
| <img src="data/screenshots/laptop.png" alt="Presets for laptop speakers" width="270"><br>**Find your laptop** | <img src="data/screenshots/filters.png" alt="Parametric filters" width="270"><br>**Parametric filters** | <img src="data/screenshots/apps.png" alt="Volume for each app" width="270"><br>**Volume for each app** |
| <img src="data/screenshots/sound.png" alt="Loudness, crossfeed and balance" width="270"><br>**Loudness and balance** | <img src="data/screenshots/guide.png" alt="The guide on first start" width="270"><br>**A short guide** | <img src="data/screenshots/appearance.png" alt="Theme, accent colour and language" width="270"><br>**Your look** |

</div>

## ✨ Features

**Shape the sound**

- 🎚️ **Graphic EQ and tone controls**: 10 sliders with a guide to what each range does, plus bass, treble and tilt knobs
- ⚖️ **Fair A/B**: switch between the original and your EQ at the same loudness (Ctrl+E)
- 🌙 **Loudness**: fuller bass and treble at low volume, in three strengths
- 🎧 **Crossfeed and balance**: easier headphone listening for old stereo recordings, and a left/right slider
- 🔉 **Soft clip**: keep the preamp near 0 dB for full loudness, and loud peaks round off instead of crackling
- ↩️ **Undo and redo**, a level meter and a clip light

**Start from a preset**

- 🔎 **Find your headphones**: search AutoEQ right in the app, one click to import, or import a `ParametricEQ.txt`
- 💻 **Find your laptop**: Suzune recognizes it and offers the presets made for its speakers
- 🧭 **28 built-in presets**: laptop speakers, movies, gaming, late night, video calls and more, each with a one-line description
- 📌 **Pinned favourites** and a quick preset switch in the system tray

**Fits your setup**

- 🔌 **Per-output presets**: each headphone, speaker or Bluetooth device keeps its own sound
- 📱 **Per-app control**: volume, mute and "exclude from EQ" for every playing app
- 🔊 **PipeWire first**, with a PulseAudio fallback
- 🎨 **Your look**: light or dark theme, accent colour and visualizer style
- 🌏 **Speaks your language** (or the one you choose in Settings): English, Indonesian, Japanese, Simplified and Traditional Chinese (incl. Taiwan)
- 💾 **Backup**: all settings and your presets in one file
- 👋 **A short guide** on first start, and descriptions for your own presets
- ⌨️ **Command line** with Bash, Zsh and Fish completion (`suzune help`)

## 📦 Install

| Your system | Get it from | Updates by itself |
| --- | --- | :---: |
| 🎩 [Fedora 43+](#fedora-43) | Copr | ✅ |
| 🦎 [openSUSE Tumbleweed, Slowroll](#opensuse-tumbleweed) | OBS | ✅ |
| 🍥 [Debian 13+, Ubuntu 26.04+](#debian-13-and-ubuntu-2604) | OBS | ✅ |
| 🏔️ [Arch Linux](#arch-linux) | Package on Releases | ❌ |
| 📦 [Any other distro](#any-other-distro-appimage) | AppImage | ❌ |
| 🧩 [Flatpak](#flatpak) | FlatPark | ✅ |

> [!TIP]
> A line that starts with `$` is run as your normal user: type or copy what comes **after** the `$`.
> Where root is needed, the command has `sudo` and asks for your password. Never run Suzune itself as root.

### Fedora 43+

```console
$ sudo dnf copr enable anifyuliansyah/suzune
$ sudo dnf install suzune
```

### openSUSE Tumbleweed

```console
$ sudo zypper addrepo https://download.opensuse.org/repositories/home:shukaku/openSUSE_Tumbleweed/home:shukaku.repo
$ sudo zypper refresh
$ sudo zypper install suzune
```

On **Slowroll**, use `openSUSE_Slowroll` in place of `openSUSE_Tumbleweed`.
`zypper refresh` asks you once to trust the repository key: answer `a` (always).

### Debian 13+ and Ubuntu 26.04+

**1.** Find the name of your release:

| Release | `REPO` |
| --- | --- |
| Debian 13 (trixie) | `Debian_13` |
| Debian testing / unstable | `Debian_Testing` / `Debian_Unstable` |
| Ubuntu 26.04 LTS | `xUbuntu_26.04` |
| Ubuntu 26.10 | `xUbuntu_26.10` |

**2.** Put it in the first line, then run the rest in the same terminal:

```console
$ REPO=Debian_13
$ sudo mkdir -p /etc/apt/keyrings
$ curl -fsSL "https://download.opensuse.org/repositories/home:/shukaku/$REPO/Release.key" | sudo gpg --dearmor -o /etc/apt/keyrings/home_shukaku.gpg
$ echo "deb [signed-by=/etc/apt/keyrings/home_shukaku.gpg] https://download.opensuse.org/repositories/home:/shukaku/$REPO/ /" | sudo tee /etc/apt/sources.list.d/home_shukaku.list
$ sudo apt update
$ sudo apt install suzune
```

### Arch Linux

Suzune isn't on the AUR. Download the `.pkg.tar.zst` from
[Releases](https://github.com/Anifyuli/suzune/releases/latest), then:

```console
$ sudo pacman -U ./suzune-*-x86_64.pkg.tar.zst
```

Or build it yourself: put the `PKGBUILD` from the same page in an empty folder and run `makepkg -si` there (not as root).
Pacman won't update it by itself; repeat this for a new version.

### Any other distro: AppImage

The AppImage runs on Debian 12, Ubuntu 22.04 and newer, and most distros from 2022 on. It needs no root.
Download it from [Releases](https://github.com/Anifyuli/suzune/releases/latest), then:

```console
$ chmod +x Suzune_Simpletune-*-x86_64.AppImage
$ ./Suzune_Simpletune-*-x86_64.AppImage
```

> [!NOTE]
> On PipeWire, Suzune runs the `pipewire` program from your system for its filters
> (package `pipewire-bin` or `pipewire`; nearly always installed already).

<a name="flatpak-experimental"></a>

### Flatpak

Suzune is on [FlatPark](https://flatpark.org/apps/io.github.anifyuli.suzune), a community Flatpak repository. Updates come with your other Flatpak apps:

**1.** Add Flathub, which has the runtime Suzune needs. Skip this if you already use Flathub:

```console
$ flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
```

**2.** Add FlatPark, which has Suzune itself:

```console
$ flatpak remote-add --if-not-exists flatpark https://dl.flatpark.org/flatpark.flatpakrepo
```

**3.** Install and start it:

```console
$ flatpak install flatpark io.github.anifyuli.suzune
$ flatpak run io.github.anifyuli.suzune
```

No `sudo` here: Flatpak asks for a password in its own window or prompt when it needs one.

Once the FlatPark repository is added, you can also find Suzune in Discover or GNOME Software.

> [!NOTE]
> If your distro has a package above, use that one: it has less delay and shows more app icons.

Without FlatPark: download the `.flatpak` file from [Releases](https://github.com/Anifyuli/suzune/releases/latest), then run this. It doesn't update by itself.

```console
$ flatpak install --user ./Suzune_Simpletune-*-x86_64.flatpak
```

What is different in the Flatpak:

- It uses the PulseAudio engine (through `pipewire-pulse` on PipeWire systems): the same filters, with a little more delay.
- It asks for access to all devices and the sound server. PipeWire only lets a sandboxed app move other apps' sound into the equalizer with that access; without it, the equalizer has no effect. Suzune opens no camera, microphone or USB device.
- Settings and presets are its own. Bring yours over with **Settings → Backup**.
- Some app icons are missing on the Apps page.
- On the command line, `suzune` becomes `flatpak run io.github.anifyuli.suzune`.

Don't run it together with another Suzune package.

To build it yourself, see [packaging/flatpak](packaging/flatpak/io.github.anifyuli.suzune.yml).

## 💻 Presets for laptop speakers

Open **Presets → Laptop speakers**: Suzune recognizes your laptop and shows the presets made for it. Pick one and it plays.

They come from [suzune-presets](https://github.com/Anifyuli/suzune-presets), with 70 laptops from ASUS, Dell and Lenovo so far. You can add yours there.

## 🎧 Import a preset for your headphones

Suzune reads the **ParametricEQ** text format that AutoEQ and Equalizer APO use:

```
Preamp: -6.4 dB
Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70
Filter 2: ON PK Fc 1820 Hz Gain -2.1 dB Q 1.20
```

1. Open [autoeq.app](https://autoeq.app) and pick your headphones.
2. Under **Select equalizer app**, choose **EqualizerAPO ParametricEq**.
3. Download the file, then in Suzune go to **Presets → Import file…** and choose it
   (or run `suzune import "… ParametricEQ.txt"`).

The preset is saved under its own name, so you can pin it or set it as the preset for one output.
After the import, the bass and treble knobs and the sliders show its curve. Narrow corrections
that the sliders can't draw stay as filters (in Advanced), so it sounds exactly like the AutoEQ file.

Other places with files in the same format:

- **[squig.link](https://squig.link)**: **Presets → Headphones → squig.link** searches Super\* Review's measurements and
  works out the filters: in-ears towards the Harman 2019 target, over-ears towards a neutral one (diffuse field, 10 dB tilt).
  Boosts stop at 6 dB, and above 10 kHz the correction is held, since measurements say little there.
  For other targets, or other reviewers' graph sites: export the EQ from the equalizer panel as a parametric EQ text file.
- **[The AutoEQ repository](https://github.com/jaakkopasanen/AutoEq)**: the `… ParametricEQ.txt` file in your headphones' folder.

### Equalizer APO files and impulse responses

Suzune also reads these, from the same **Presets → Import file…** button:

- **Equalizer APO / Room EQ Wizard** text: `PK`, `LS`/`HS` and their variants as they are; high-pass,
  low-pass, band-pass and `GraphicEQ:` lines are matched with shelves and peaks.
- **Impulse responses** (`.irs`, `.wav`; mono or stereo) made for convolvers such as the one in EasyEffects:
  Suzune turns their tone curve into filters. Use **Export** (or `suzune export`) to save it as a ParametricEQ file.

> [!NOTE]
> An EQ has one curve for both channels: a stereo impulse response is averaged, and in files with
> `Channel:` sections the left one is used. Room, reverb and surround impulse responses are refused,
> since filters can't reproduce them. **EasyEffects** presets (`.json`), `AP` and `IIR` filters,
> `Include:`, `Copy:` and filters marked `OFF` are not read.

## 🐚 Command line

```console
$ suzune status              # output, preset and filters
$ suzune --verbose           # open it and print what it does, for bug reports (`suzune quit` first)
$ suzune load "Bass Booster" # switch preset
$ suzune import ~/Downloads/ParametricEQ.txt
$ suzune tone bass_gain 4
$ suzune next                # next preset (pinned ones if any): bind it to a shortcut key
$ suzune config              # list the settings
$ suzune config theme light  # change one (applies at once if Suzune is running)
$ suzune config softclip on
$ suzune config balance -10   # right side 10% quieter
$ suzune backup suzune.json   # all settings and your presets; `restore` brings them back
$ suzune compare             # switch between the original and the EQ: bind it to a shortcut key
$ suzune describe "My preset" "For late evenings"
$ suzune off
```

Run `suzune help` for every command.

## 🔨 Build

You need CMake 3.21+, a C++20 compiler, Qt 6.5+ (Quick, Quick Controls 2,
Widgets, Network, Svg), libpulse and libpipewire.

```console
$ cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
$ cmake --build build
$ ctest --test-dir build
$ ./build/suzune
```

## 📄 License

Suzune Simpletune is licensed under GPL-3.0-or-later, see [LICENSE](LICENSE).
The bundled Material icons are Apache-2.0
([data/icons/LICENSE.md](data/icons/LICENSE.md)), and the bundled Roboto font is
OFL-1.1 ([data/fonts/OFL.txt](data/fonts/OFL.txt)).

Made by **Anifyuli**.
