Name:           suzune
Version:        0.6.2
Release:        1%{?snap}%{?dist}
Summary:        Simple output equalizer for PipeWire and PulseAudio
# Code GPL-3.0-or-later; bundled Material icons Apache-2.0; bundled Roboto font OFL-1.1
License:        GPL-3.0-or-later AND Apache-2.0 AND OFL-1.1
URL:            https://github.com/Anifyuli/suzune
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.21
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(libpulse-simple)
BuildRequires:  pkgconfig(libpipewire-0.3)
BuildRequires:  cmake(Qt6Quick) >= 6.5
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6DBus)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  desktop-file-utils
BuildRequires:  hicolor-icon-theme

Recommends:     /usr/bin/pipewire
%if 0%{?suse_version}
Requires:       qt6-declarative-imports
Requires:       libQt6Svg6
%else
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
Requires:       hicolor-icon-theme
%endif

%description
Suzune Simpletune is a simple equalizer for the audio output: AutoEQ-style
parametric presets, a graphic EQ and tone controls, remembered per output
device. It uses a PipeWire filter-chain, with a PulseAudio fallback.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_INSTALL_RPATH=ON
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/suzune.desktop
%ctest

%files
%license LICENSE data/icons/LICENSE.md data/fonts/OFL.txt
%doc README.md
%{_bindir}/suzune
%dir %{_libdir}/suzune
%{_libdir}/suzune/suzune-softclip.so
%{_libdir}/suzune/suzune-pipewire.so
%{_datadir}/applications/suzune.desktop
%{_datadir}/metainfo/io.github.anifyuli.suzune.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/suzune.svg
%{_datadir}/icons/hicolor/256x256/apps/suzune.png
%{_datadir}/icons/hicolor/symbolic/apps/suzune-symbolic.svg
%{_datadir}/bash-completion/completions/suzune
%dir %{_datadir}/zsh
%dir %{_datadir}/zsh/site-functions
%{_datadir}/zsh/site-functions/_suzune
%dir %{_datadir}/fish
%dir %{_datadir}/fish/vendor_completions.d
%{_datadir}/fish/vendor_completions.d/suzune.fish

%changelog
* Fri Jan 01 2027 Anifyuli - 0.6.2-1
- Settings and About: an icon in front of every section, to find it at a glance

* Mon Dec 28 2026 Anifyuli - 0.6.1-1
- The names of the built-in presets are translated, like their descriptions. The command line and settings keep the English names

* Mon Dec 28 2026 Anifyuli - 0.6.0-1
- squig.link: search Super* Review's measurements of in-ears and over-ears under Headphones; Suzune works out the filters
- The theme follows the desktop's light or dark setting by default. A theme you had before stays
- AppImage: carries update information, so AppImageUpdate and similar tools can update it from this version on
- The tray icon shows the bell's slot with its two round holes

* Mon Dec 28 2026 Anifyuli - 0.5.4-1
- Preset, app, and device descriptions wrap so they can be read instead of being cut off with an ellipsis
- Preset descriptions are limited to 120 characters so they stay short and consistent

* Sun Dec 27 2026 Anifyuli - 0.5.3-1
- AppImage: file managers show Suzune's icon instead of a generic file icon: .DirIcon was missing

* Sun Dec 27 2026 Anifyuli - 0.5.2-1
- The visualizer only listens while an app is playing, so the sound card can sleep while the window is open

* Sun Dec 27 2026 Anifyuli - 0.5.1-1
- The Original / With EQ button looks right while the EQ is off; DAC hint in the headphone search

* Sat Dec 26 2026 Anifyuli - 0.5.0-1
- Presets for laptop speakers, found in the app; language setting; --verbose

* Sat Dec 26 2026 Anifyuli - 0.4.3-1
- Dialogs dim the window in the dark theme; the Delete button stays readable

* Sat Dec 26 2026 Anifyuli - 0.4.2-1
- AppImage: light or dark is known outside KDE; start on login keeps working

* Sat Dec 26 2026 Anifyuli - 0.4.1-1
- AppImage and Flatpak: the tray icon follows the light or dark theme

* Sat Dec 26 2026 Anifyuli - 0.4.0-1
- Compare the original and the EQ at the same loudness; guide on first start;
  descriptions for your own presets

* Sat Dec 26 2026 Anifyuli - 0.3.1-1
- Messages at the bottom of the window show in full; restoring a backup is
  confirmed; tooltips wait longer

* Sat Dec 26 2026 Anifyuli - 0.3.0-1
- Loudness, crossfeed, left/right balance; backup and restore

* Sat Dec 26 2026 Anifyuli - 0.2.2-1
- Switches to the new version by itself after an update; translated app menu
  entry and store page

* Sat Dec 26 2026 Anifyuli - 0.2.1-1
- AppImage opens on Wayland; no change to the packages

* Sat Dec 26 2026 Anifyuli - 0.2.0-1
- No audio device change at login, direct PipeWire and PulseAudio connections,
  recovery after a sound server restart, impulse response import, preset
  renaming, desktop colours and font size, six visualizer styles, less memory

* Fri Dec 25 2026 Anifyuli - 0.1.3-1
- Tray icon follows the panel colour (light on dark panels)

* Fri Dec 25 2026 Anifyuli - 0.1.2-1
- Translations (id, ja, zh_Hans, zh_Hant, zh_TW), AutoEQ search in the app,
  undo/redo, level meter with clip light, suzune next/prev, dB scale

* Fri Dec 25 2026 Anifyuli - 0.1.1-1
- Soft clip, six everyday presets with descriptions, exact AutoEQ import into
  knobs and sliders, suzune config, shell completion, What's new on About

* Fri Dec 25 2026 Anifyuli - 0.1-1
- First release
