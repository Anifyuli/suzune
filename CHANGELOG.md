# Changelog

## 0.6.2 · 1 January 2027

### Changed
- Settings and About: an icon in front of every section, to find it at a glance

## 0.6.1 · 28 December 2026

### Changed
- The names of the built-in presets are translated, like their descriptions. The command line and settings keep the English names

## 0.6.0 · 28 December 2026

### New
- **squig.link**: search Super* Review's measurements of in-ears and over-ears under Headphones; Suzune works out the filters

### Changed
- The theme follows the desktop's light or dark setting by default. A theme you had before stays
- AppImage: carries update information, so AppImageUpdate and similar tools can update it from this version on
- The tray icon shows the bell's slot with its two round holes

## 0.5.4 · 28 December 2026

### Fixed
- Preset, app, and device descriptions wrap so they can be read instead of being cut off with an ellipsis
- Preset descriptions are limited to 120 characters so they stay short and consistent

## 0.5.3 · 27 December 2026

### Fixed
- AppImage: file managers show Suzune's icon instead of a generic file icon: .DirIcon was missing

## 0.5.2 · 27 December 2026

### Changed
- The visualizer only listens while an app is playing, so the sound card can sleep while the window is open

## 0.5.1 · 27 December 2026

### Changed
- Searching for a DAC or dongle under Headphones now explains to search for the headphones plugged into it

### Fixed
- The Original / With EQ button no longer shows a darker patch while the equalizer is off

## 0.5.0 · 26 December 2026

### New
- **Presets for laptop speakers**: Suzune recognizes your laptop and offers the presets made for it, from [suzune-presets](https://github.com/Anifyuli/suzune-presets). Other models are a search away
- **Language**: choose it in Settings, or keep the system's
- `suzune --verbose` prints what Suzune is doing, for bug reports
- Arch Linux package

### Changed
- The Presets page has a clear place for headphones and one for laptop speakers
- An imported preset keeps its description

### Fixed
- No more "Failed to register with host portal" message at the start

## 0.4.3 · 26 December 2026

### Fixed
- Dark theme: the window behind a dialog is dimmed, not washed out with white, and dialogs stand out from it
- The label of the Delete button stays readable after switching between the light and dark theme

## 0.4.2 · 26 December 2026

### Fixed
- AppImage: outside KDE, the tray icon and the "System" theme now know whether the desktop is light or dark from the start
- AppImage: "start on login" keeps working after Suzune is closed. If you had it on, turn it off and on once

## 0.4.1 · 26 December 2026

### Fixed
- AppImage and Flatpak: the tray icon follows the desktop's light or dark theme. It was always black, so hard to see on a dark panel
- AppImage: icons from the desktop's theme load again, on the Apps page and in the tray menu

## 0.4.0 · 26 December 2026

### New
- Compare: switch between the original sound and your EQ (bottom left, Ctrl+E or `suzune compare`). Both play equally loud, judged by the music that is on, so louder can't pass for better
- A three-step guide on first start: your output, a starting point, and the difference. Also under About > Guide
- Your own presets can have a description: Edit… in their ⋮ menu
- An experimental Flatpak, for distros without a package

### Fixed
- In a narrow window, the Equalizer heading no longer runs into the undo button

## 0.3.1 · 26 December 2026

### Fixed
- Short messages at the bottom of the window ("Backup saved" and others) show in full: they were mostly below its edge
- After restoring a backup, Suzune says so when it opens again
- Tooltips wait a little longer before they show

## 0.3.0 · 26 December 2026

### New
- Loudness (subtle, normal or strong): bass and treble rise as you turn the volume down, and Settings shows by how much. It keeps loud peaks from crackling by itself
- Crossfeed for headphones: easier on old stereo recordings, remembered for each output
- Left/right balance
- Back up all settings and your presets in one file, and restore them here or on another computer

## 0.2.2 · 26 December 2026

### New
- The app menu entry and the software store page speak Indonesian, Japanese, Simplified Chinese and Traditional Chinese, search words included

### Fixed
- After an update, opening Suzune starts the new version by itself; if its window was open all along, it offers a restart

## 0.2.1 · 26 December 2026

### Fixed
- The AppImage opens on Wayland: it lacked the OpenGL part of Qt for it and quit at start

## 0.2.0 · 26 December 2026

### New
- **Import impulse responses** (`.irs`, `.wav`): Suzune turns the curve of a convolver file into filters you can edit, and export as ParametricEQ
- **More Equalizer APO files**: GraphicEQ, high-pass, low-pass, band-pass and notch filters, bandwidth and shelf slopes, decimal commas, and very narrow filters (Q up to 100)
- **Rename your presets**: from the ⋮ menu on the preset, or with `suzune rename`
- **Three more visualizer styles**: bars with falling peak markers, an LED-like dot panel, and a wave, each with its own icon in Settings
- **Desktop colours**: a theme that takes background, text and accent from your desktop's colour scheme

### Changed
- Less memory: pages are built when you first open them, and the window is unloaded after half a minute in the tray
- Text, icons and menus follow your desktop's font size and font DPI, and the layout with them
- The numbers on the response graph have their own margins, clear of the curve
- Buttons share one look: filled for saving and adding, outlined for everything else
- Seven taglines, penned letter by letter
- Slim scrollbars, and tooltips in your accent colour on every button
- **Import file…** has its own button on the Presets page, next to **Search AutoEQ**
- **Easier with a keyboard or screen reader**: every control has a name, Tab shows where you are and scrolls to it
- The spectrum visualizer has a Material look: rounded pills in flat theme colours that rest as dots, and a bolder line; it stays off the About page

### Fixed
- The knobs no longer shake as the level meter next to them moves
- No more "audio device changed" pop-up at login or when the EQ is turned on: your real output stays the default and apps are moved into the EQ, like EasyEffects does. The volume keys now set the real output's volume; if sound is too quiet after updating, raise "Suzune Simpletune" to 100% in your mixer
- **Faster**: Suzune talks to PipeWire and PulseAudio directly instead of running `pactl` and `pw-cli`. Filter changes are heard about twice as fast, a new app goes through the EQ almost from its first sound, and switching outputs no longer lets unfiltered sound through
- On PulseAudio the equalizer could not be turned on at all
- The small curves on the preset cards were flat
- The EQ comes back by itself when the sound server restarts, and no longer turns itself off if Suzune starts before the sound server at login
- Equalizer APO files with several preamps, `Channel:` sections or `LS`/`HS` corner frequencies now sound as intended

## 0.1.3 · 25 December 2026

### Fixed
- The tray icon follows the panel's colour: light on a dark panel, dark on a light one

## 0.1.2 · 25 December 2026

### New
- **Translations**: Indonesian, Japanese, Simplified Chinese, Traditional Chinese and Traditional Chinese (Taiwan), picked from your system language
- **dB scale** beside the graphic EQ sliders, like a hardware EQ
- **Click a region name** (Sub-bass, Bass…) to select its slider; click again for the next one
- **Click a knob's name** to select the knob; click empty space to let go
- **Find your headphones**: search AutoEQ from the app and import with one click
- **Undo and redo** (Ctrl+Z, Ctrl+Shift+Z): a whole drag is one step, and preset changes are undoable too
- **Level meter with a clip light** next to the preamp
- **\`suzune next\` / \`suzune prev\`**: switch presets from a keyboard shortcut (your pinned ones if you have any)
- Navigation icons all in one style

## 0.1.1 · 25 December 2026

### New
- **Soft clip**: rounds off loud peaks instead of letting them crackle (Settings → Equalizer)
- **Six everyday presets**: Laptop Speakers, Movies, Gaming, Late Night, Warm and Video Call
- **A short description** under every built-in preset, wherever presets are picked
- **AutoEQ import fills the knobs and sliders**, and still sounds exactly like the file
- **Import guide**: which file to download from autoeq.app, and other places to get one
- **Reset for the tone knobs**, back to the preset as saved
- **`suzune config`**: change any setting from a terminal
- **Shell completion** for Bash, Zsh and Fish
- **What's new** and **GitHub** buttons on the About page

### Fixed
- Imported AutoEQ presets keep their exact numbers when saved (no rounding)
- Clicking and dragging an unselected slider moves it at once
- The knobs follow a circular drag
- The Save preset and Delete preset dialogs are clearer, and fit their content
- Pages no longer scroll past their last card
- The tray icon is a one-colour outline that follows the panel's colour

## 0.1 · 25 December 2026

The first release.

- Graphic EQ with 10 sliders and a guide to what each range does
- Bass, treble and tilt knobs
- AutoEQ ParametricEQ import and export
- 21 built-in presets, your own presets and pinned favourites
- Per-output presets: each speaker, jack or Bluetooth device keeps its own sound
- Per-app volume, mute and "exclude from EQ"
- System tray with a quick preset switch
- Light, dark or system theme, any accent colour, three visualizer styles
- Command line (`suzune help`)
- PipeWire filter-chain, with a PulseAudio fallback
