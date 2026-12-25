# Changelog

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
