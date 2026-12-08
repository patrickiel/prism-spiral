<div align="center">

# Prism Spiral

**A playful pitch-shifting harmonizer with a magic feedback loop.**<br>
Add harmonies, shimmer and detune, or send your sound into endless rising and falling spirals.

[![Build](https://github.com/patrickiel/prism-spiral/actions/workflows/build.yml/badge.svg)](https://github.com/patrickiel/prism-spiral/actions/workflows/build.yml)
![Platforms](https://img.shields.io/badge/platforms-Windows%20%C2%B7%20macOS%20%C2%B7%20Linux-8A2BE2)
![Formats](https://img.shields.io/badge/formats-VST3%20%C2%B7%20AU%20%C2%B7%20LV2%20%C2%B7%20Standalone-ff69b4)
[![License: AGPL v3](https://img.shields.io/badge/license-AGPL--3.0-blue)](LICENSE)

**[Download](https://github.com/patrickiel/prism-spiral/releases/latest)** · [Install](#install) · [Controls](#controls) · [Build from source](#for-developers)

</div>

<p align="center">
  <img src="docs/screenshot.png" width="520" alt="Prism Spiral: the pedal with its six knobs, MAGIC and ACTIVATE footswitches, and the expression pedal">
</p>

<p align="center">
  <img src="docs/screenshot-advanced.png" alt="Prism Spiral with the Advanced panel open: pitch range, mix, tone, tracking, lo-fi, magic loop and output settings">
  <br><sub>With the Advanced panel open</sub>
</p>

## Download

Get the latest version from the **[Releases page](https://github.com/patrickiel/prism-spiral/releases/latest)**.
Pick the zip for your system:

- **Windows:** VST3, LV2 and Standalone app
- **macOS** (Apple Silicon and Intel, 10.13+): VST3, AU (Logic, GarageBand), LV2 and Standalone app
- **Linux** (x86_64): VST3, LV2 and Standalone app

## Install

1. Unzip the download.
2. Copy the plugin into your plugin folder (the `INSTALL.md` file in the zip lists the exact folder for each format).
3. Rescan plugins in your DAW.

No DAW? Open the **Standalone** app, plug in your guitar and play.

> **First launch:** the app is not signed yet.
> On **Windows**, click **More info → Run anyway** if SmartScreen warns you.
> On **macOS**, follow the one-line Terminal command in `INSTALL.md`.

## Controls

- **Pitch:** a 4th down (fully left) to a major 3rd up (fully right), unison at noon. Just off noon gives detune and chorus; further out gives harmonies and every atonal pitch in between. The display names the interval. Above noon, Magic trails climb; below noon, they fall.
- **Primary:** level of the harmony. Your dry signal always passes. Unity is at about 2 o'clock; above that boosts.
- **Secondary:** off at noon. Turn left for a voice an octave below the harmony, right for an octave above. Unity is at about 2–3 o'clock either way.
- **Tracking:** fully clockwise, the harmony tracks right on your playing. Turn it down for more lag, slow glides and wobble, and a lo-fi crunch near the bottom.
- **Tone:** fully clockwise is full bandwidth; turn it down to soften the highs of the harmony and the Magic trails.
- **Magic:** regeneration. It only works while the MAGIC switch is on and Primary or Secondary is up. Low gives a few extra repeats, the middle gives long climbing or falling trails, and near max it self-oscillates (always kept at a safe level).
- **MAGIC switch:** turns Magic on. Tap to latch, hold for momentary.
- **ACTIVATE switch:** click-free bypass. Tap to latch, or hold to use the effect only while held.
- **Expression pedal:** works like the hardware's EXP jack. Plug it in (click the jack on the pedal's left side, or just
  use the pedal) and it takes over **Pitch**: heel = a 4th down, middle = unison, toe = a 3rd up.
  The Pitch knob is ignored while it's plugged in and comes back when you unplug. Drag the pedal
  with the mouse (Shift for fine moves, double-click for unison) or move it from a MIDI pedal.
- **Window size:** drag the corner to scale the whole pedalboard from 75% to 200%. The size is saved with your session.

### Presets

The bar under the **ADVANCED** button picks presets: the arrows step through them, and clicking the
name opens the list. A preset holds the six knobs, the MAGIC switch and the advanced settings. Bypass
and plugging in the expression pedal are left as they are; while the pedal is plugged in it *is* the
Pitch, so a preset moves the pedal to its Pitch, and saving stores where the pedal is. A `*` after the name means you've changed the sound
since you loaded or saved it.

- **Save** saves over your preset (on a factory preset it asks for a name). **Save as...** asks for a
  name: type it in the bar and press Enter (Escape cancels). **Rename...** and **Delete** work on your own presets.
- Your presets are `.prismpreset` files in one folder (**Show presets folder** opens it), so you can
  copy, share and back them up. Sessions remember which preset was loaded.

### Advanced settings

The **ADVANCED** button (top left) opens a panel next to the pedal with everything that shapes how
Prism Spiral sounds and responds beyond its six knobs: how far Pitch goes, how loud each voice can get,
the Tone range, what Tracking sweeps between (glide, grain, wobble, drift), the lo-fi crunch, the Magic
loop (echo times, feedback, darkening, swirl) and the output limiter. Each card is coloured like the
knob it shapes and shows what that knob gives right now.

- **Drag** a value to change it (Shift for fine steps), or scroll over it. **Double-click** to type a
  value; **right-click** for factory or your default. The notch marks the factory value.
- **Hover** a row to read what it does, its factory value and what it gives at the current knob settings.
- The **dice** on a card tries a variation of its values. **Undo** and **Redo** step through your changes.
- **A/B: hear factory** lets you compare with the factory settings without losing yours.
- **Save as my default:** new instances of Prism Spiral start with these settings. Sessions keep their own.
  **Reset** goes back to your default or to factory, or forgets your default.
- **Copy** and **Save as...** give the settings as text (JSON) to share; **Open** loads them from a file
  or the clipboard.
- The LED on the ADVANCED button is lit while the settings differ from factory.

### MIDI

Every control can be played over MIDI. Default CCs (any channel):

- **CC 11** (expression): expression pedal. The first message plugs the pedal in.
- **CC 14–19:** Pitch, Primary, Secondary, Tracking, Tone, Magic.
- **CC 20:** MAGIC switch (64 and up = on).
- **CC 21:** ACTIVATE switch (64 and up = on, below = bypassed).

Right-click any knob, switch or the expression pedal for **MIDI Learn**, then move a
controller. The **MIDI** button picks the channel, resets the CCs, or saves your mapping as the
default for new instances. Mappings are saved with your session.

To use a real expression pedal you need something that turns it into MIDI: a MIDI expression
pedal (for example a Boss EV-1-WL) or a MIDI controller with an expression input. A plain
expression pedal can't plug straight into a computer. In a DAW, route the controller's MIDI to
the track with Prism Spiral. In the standalone app, choose the MIDI input under **Options →
Audio/MIDI Settings**.

### Sounds to try

- **Rising spiral:** Pitch slightly above noon, Secondary to the right, MAGIC on, Magic past noon.
- **Ghost trails:** Pitch below noon, Secondary to the left, Tone dark, MAGIC on.
- **Dreamy chorus:** Pitch just off noon, Tracking low.

---

## For developers

### Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The first configure downloads JUCE 8.0.15. On Linux and macOS the plugins are copied into your plugin
folders after the build (turn off with `-DPRISM_COPY_AFTER_BUILD=OFF`). On Windows the copy is off, because it needs admin rights.

- **Linux:** install the packages listed in `.github/workflows/build.yml`.
- **macOS:** Xcode command-line tools, CMake and Ninja.
- **Windows:** Visual Studio 2022, CMake and Ninja, from an "x64 Native Tools" prompt.

### Tests

- `build/prism_render_test renders` renders demo WAVs for each preset plus stress tests, and fails on NaNs or a peak above 0 dBFS.
- `build/prism_host_test_artefacts/Release/prism_host_test ~/.vst3/Prism\ Spiral.vst3` loads the VST3 like a DAW at 44.1–192 kHz and block sizes 1–2048, and checks audio, state save/restore and the editor.
- `cmake --build build --target prism_editor_snapshot && build/prism_editor_snapshot themes` renders the editor in every theme to PNG, plus the Advanced panel.
- `cmake --build build --target prism_preset_test && build/prism_preset_test` checks presets: the factory list, save / rename / delete, the session and the preset bar.
- `cmake --build build --target prism_voicing_test && build/prism_voicing_test` checks the advanced settings: JSON export/import, session state, the user's default and the panel (`--print` shows a sample export).

### Advanced settings and the factory sound

Every internal value that shapes the sound lives in one table, `Source/PrismTuning.h` (the "voicing"). Its
defaults are the factory sound; the Advanced panel (`Source/AdvancedPanel.*`) edits it live.

- **Making a tuned sound the factory sound:** **Copy** (or **Save as...**) in the panel gives JSON whose
  `changed` block lists each value that differs from factory, with its unit. Put those values into the
  defaults in `PrismTuning.h`. The `controls` block records the knob settings it was tuned at.
- **Sessions** store only the values that differ from factory, so a later factory change still reaches
  sessions that never touched that value. A session from before the advanced settings uses factory.
- **The user's default** is stored the same way (changed values only) under `voicingDefault` in the
  settings file (`PrismAudio/PrismSpiral.settings`, next to the default MIDI mapping). New instances load it;
  sessions don't.
- **Presets** keep the voicing the same way (changed values only), with the controls as 0-1 values by
  parameter id. User presets live in `PrismAudio/Prism Spiral Presets/` next to the settings file;
  the factory presets are in `PresetManager::factoryPresets()` (`Source/Presets.cpp`).
- Ids in the table are saved in sessions, presets and exports: never rename them. A new value needs an entry in
  `tuningInfo` and a row in a card in `AdvancedPanel.cpp` (the test checks every value has exactly one).

### Code map

- `Source/PrismDSP.h`: the sound engine (plain C++, no JUCE). Start here to change the sound.
- `Source/PrismTuning.h`: the voicing, every tunable value of the engine, with the factory defaults.
- `Source/PluginProcessor.*`: parameters, state and routing.
- `Source/PluginEditor.*`: the pedal-style interface, expression pedal and MIDI menus.
- `Source/AdvancedPanel.*`: the Advanced panel.
- `Source/Presets.*`: presets (factory list, user preset files, session); `Source/PresetBar.*`: the preset bar.
- `Source/MidiMap.h`: MIDI CC → control mapping.

### CI and releases

- Every push and pull request runs `.github/workflows/build.yml`: builds on all three systems, runs the tests,
  [pluginval](https://github.com/Tracktion/pluginval) and `auval` (macOS), and uploads a zip per system.
- To release: add notes under `## [Unreleased]` in `CHANGELOG.md`, run `scripts/release.sh X.Y.Z`, then
  `git push origin main --follow-tags`. The tag build publishes the GitHub Release.
  In Claude Code, say "release X.Y.Z" and the `release` skill does all of this.
- `scripts/package.sh <Platform>` builds the same zip locally into `dist/`.

## Support

Prism Spiral is free. If you enjoy it, you can ⭐ star the repo or ☕ [support it on Ko-fi](https://ko-fi.com/patrickiel).

## License

Free software under the [GNU AGPL v3](LICENSE). Built with [JUCE](https://juce.com) under its AGPLv3 option.
