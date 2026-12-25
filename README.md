# Suzune Simpletune

A simple equalizer for your audio output on Linux: AutoEQ-style parametric
presets, a graphic EQ and tone controls, remembered per output device.

- PipeWire filter-chain, with a PulseAudio fallback
- 21 built-in presets, your own presets, pinned favourites
- Per-output presets: each headphone or speaker keeps its own sound
- Per-app volume, mute and "exclude from EQ"
- System tray quick switch, and a command line (`suzune help`)

## Install

| Distro | How |
| --- | --- |
| Fedora 43+ | `sudo dnf copr enable anifyuliansyah/suzune && sudo dnf install suzune` |
| openSUSE Tumbleweed / Slowroll | [OBS: home:shukaku](https://build.opensuse.org/package/show/home:shukaku/suzune) |
| Debian 13+, Ubuntu 26.04+ | [OBS: home:shukaku](https://build.opensuse.org/package/show/home:shukaku/suzune) |
| Anything else | AppImage from [Releases](https://github.com/Anifyuli/suzune/releases) |

At run time it needs `pactl`, and for PipeWire also `pw-cli`.

## Build

Needs CMake 3.21+, a C++20 compiler, Qt 6.5+ (Quick, Quick Controls 2,
Widgets, Network, Svg) and libpulse.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/suzune
```

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Bundled Material icons are Apache-2.0
([data/icons/LICENSE.md](data/icons/LICENSE.md)); the bundled Roboto font is
OFL-1.1 ([data/fonts/OFL.txt](data/fonts/OFL.txt)).
