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

<img src="data/screenshots/equalizer.png" alt="The equalizer: spectrum, response curve and ten sliders" width="720">

<p>
<img src="data/screenshots/compare.png" alt="Original or with EQ" width="240">
<img src="data/screenshots/presets.png" alt="Presets" width="240">
<img src="data/screenshots/autoeq.png" alt="AutoEQ search" width="240">
<img src="data/screenshots/laptop.png" alt="Presets for laptop speakers" width="240">
<img src="data/screenshots/filters.png" alt="Parametric filters" width="240">
<img src="data/screenshots/apps.png" alt="Volume for each app" width="240">
<img src="data/screenshots/sound.png" alt="Loudness, crossfeed and balance" width="240">
</p>

</div>

## ✨ Features

- 🎚️ **Graphic EQ and tone controls**: 10 sliders with a guide to what each range does, plus bass, treble and tilt knobs
- 🎧 **AutoEQ presets**: import a `ParametricEQ.txt` for your headphones, or start from 28 built-in presets
- 🔌 **Per-output presets**: each headphone, speaker or Bluetooth device keeps its own sound
- 📱 **Per-app control**: volume, mute and "exclude from EQ" for every playing app
- 📌 **Pinned favourites** and a quick preset switch in the system tray
- 🎨 **Your look**: light or dark theme, accent colour and visualizer style
- ⌨️ **Command line** with Bash, Zsh and Fish completion (`suzune help`)
- 🔎 **Find your headphones**: search AutoEQ right in the app, one click to import
- ⚖️ **Fair A/B**: switch between the original and your EQ at the same loudness (Ctrl+E)
- 👋 **A short guide** on first start, and descriptions for your own presets
- ↩️ **Undo and redo**, a level meter and a clip light
- 🌙 **Loudness**: fuller bass and treble at low volume, in three strengths
- 🎧 **Crossfeed and balance**: easier headphone listening for old stereo recordings, and a left/right slider
- 💾 **Backup**: all settings and your presets in one file
- 🔉 **Soft clip**: keep the preamp near 0 dB for full loudness, and loud peaks round off instead of crackling
- 🧭 **Presets for everyday use**: laptop speakers, movies, gaming, late night, video calls and more, each with a one-line description
- 🌏 **Speaks your language** (or the one you choose in Settings): English, Indonesian, Japanese, Simplified and Traditional Chinese (incl. Taiwan)
- 🔊 **PipeWire first**, with a PulseAudio fallback

## 📦 Install

### Fedora 43+

```sh
sudo dnf copr enable anifyuliansyah/suzune
sudo dnf install suzune
```

### openSUSE Tumbleweed

```sh
sudo zypper addrepo https://download.opensuse.org/repositories/home:shukaku/openSUSE_Tumbleweed/home:shukaku.repo
sudo zypper refresh
sudo zypper install suzune
```

On **Slowroll**, use `openSUSE_Slowroll` in place of `openSUSE_Tumbleweed`.
`zypper refresh` asks you once to trust the repository key: answer `a` (always).

### Debian 13+ and Ubuntu 26.04+

Set `REPO` for your release first:

| Release | `REPO` |
| --- | --- |
| Debian 13 (trixie) | `Debian_13` |
| Debian testing / unstable | `Debian_Testing` / `Debian_Unstable` |
| Ubuntu 26.04 LTS | `xUbuntu_26.04` |
| Ubuntu 26.10 | `xUbuntu_26.10` |

```sh
REPO=Debian_13   # change this to your release
sudo mkdir -p /etc/apt/keyrings
curl -fsSL "https://download.opensuse.org/repositories/home:/shukaku/$REPO/Release.key" \
  | sudo gpg --dearmor -o /etc/apt/keyrings/home_shukaku.gpg
echo "deb [signed-by=/etc/apt/keyrings/home_shukaku.gpg] https://download.opensuse.org/repositories/home:/shukaku/$REPO/ /" \
  | sudo tee /etc/apt/sources.list.d/home_shukaku.list
sudo apt update
sudo apt install suzune
```

### Arch Linux

Suzune isn't on the AUR. Download the `.pkg.tar.zst` from
[Releases](https://github.com/Anifyuli/suzune/releases/latest), then:

```sh
sudo pacman -U ./suzune-*-x86_64.pkg.tar.zst
```

Or build it yourself: put the `PKGBUILD` from the same page in an empty folder and run `makepkg -si` there.
Pacman won't update it by itself; repeat this for a new version.

### Any other distro: AppImage

The AppImage runs on Debian 12, Ubuntu 22.04 and newer, and most distros from 2022 on.

```sh
chmod +x Suzune_Simpletune-*-x86_64.AppImage
./Suzune_Simpletune-*-x86_64.AppImage
```

Download it from [Releases](https://github.com/Anifyuli/suzune/releases/latest).

> [!NOTE]
> On PipeWire, Suzune runs the `pipewire` program from your system for its filters
> (package `pipewire-bin` or `pipewire`; nearly always installed already).

### Flatpak (experimental)

Suzune is on [FlatPark](https://flatpark.org/apps/io.github.anifyuli.suzune), a community Flatpak repository. Updates come with your other Flatpak apps:

```sh
# Flathub has the runtime Suzune needs (skip this if you already use Flathub)
flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
# FlatPark has Suzune itself
flatpak remote-add --if-not-exists flatpark https://dl.flatpark.org/flatpark.flatpakrepo
flatpak install flatpark io.github.anifyuli.suzune
flatpak run io.github.anifyuli.suzune
```

Once the FlatPark repository is added, you can also find Suzune in Discover or GNOME Software.

> [!NOTE]
> The Flatpak is still experimental, and it isn't on Flathub. If your distro has a package above, use that one.

Without FlatPark: download the `.flatpak` file from [Releases](https://github.com/Anifyuli/suzune/releases/latest) and run
`flatpak install --user ./Suzune_Simpletune-*-experimental.flatpak`. That one doesn't update by itself.

What is different there:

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

- **[squig.link](https://squig.link)** and the graph sites built on it: export the EQ from the equalizer panel as a parametric EQ text file.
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

## 🖥️ Command line

```sh
suzune status              # output, preset and filters
suzune --verbose           # open it and print what it does, for bug reports (`suzune quit` first)
suzune load "Bass Booster" # switch preset
suzune import ~/Downloads/ParametricEQ.txt
suzune tone bass_gain 4
suzune next                # next preset (pinned ones if any): bind it to a shortcut key
suzune config              # list the settings
suzune config theme light  # change one (applies at once if Suzune is running)
suzune config softclip on
suzune config balance -10   # right side 10% quieter
suzune backup suzune.json   # all settings and your presets; `restore` brings them back
suzune compare             # switch between the original and the EQ: bind it to a shortcut key
suzune describe "My preset" "For late evenings"
suzune off
```

Run `suzune help` for every command.

## 🛠️ Build

You need CMake 3.21+, a C++20 compiler, Qt 6.5+ (Quick, Quick Controls 2,
Widgets, Network, Svg), libpulse and libpipewire.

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
