Name:           suzune
Version:        0.1
Release:        1%{?dist}
Summary:        Simple output equalizer for PipeWire and PulseAudio
# Code GPL-3.0-or-later; bundled Material icons Apache-2.0; bundled Roboto font OFL-1.1
License:        GPL-3.0-or-later AND Apache-2.0 AND OFL-1.1
URL:            https://github.com/Anifyuli/suzune
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.21
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(libpulse-simple)
BuildRequires:  cmake(Qt6Quick) >= 6.5
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  desktop-file-utils

Requires:       /usr/bin/pactl
Recommends:     /usr/bin/pw-cli
%if 0%{?suse_version}
Requires:       qt6-declarative-imports
Requires:       libQt6Svg6
%else
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
%endif

%description
Suzune Simpletune is a simple equalizer for the audio output: AutoEQ-style
parametric presets, a graphic EQ and tone controls, remembered per output
device. It uses a PipeWire filter-chain, with a PulseAudio fallback.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -DCMAKE_BUILD_TYPE=Release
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
%{_datadir}/applications/suzune.desktop
%dir %{_datadir}/icons/hicolor
%dir %{_datadir}/icons/hicolor/scalable
%dir %{_datadir}/icons/hicolor/scalable/apps
%dir %{_datadir}/icons/hicolor/symbolic
%dir %{_datadir}/icons/hicolor/symbolic/apps
%{_datadir}/icons/hicolor/scalable/apps/suzune.svg
%{_datadir}/icons/hicolor/symbolic/apps/suzune-symbolic.svg

%changelog
* Fri Dec 25 2026 Anifyuli - 0.1-1
- First release
