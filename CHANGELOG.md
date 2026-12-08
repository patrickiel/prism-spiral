# Changelog

All notable changes to Prism Spiral. The release script turns **Unreleased** into the new
version's section, and that section becomes the GitHub release notes.

## [Unreleased]

## [0.1.0] - 2026-12-08

### Added
- First release: polyphonic-style pitch shifter with Primary and Secondary (octave) voices,
  Tracking, Tone, and the Magic feedback loop and Magic switch.
- Retro Stripes pedal UI.
- VST3, AU, LV2 and Standalone builds for Windows, macOS (universal) and Linux.
- Expression pedal: on-screen pedal that takes over Pitch like the hardware's EXP jack;
  move it with the mouse, MIDI or host automation.
- MIDI control of every knob and switch, with default CCs, MIDI Learn and channel select.
- Controls follow the original pedal's manual: Pitch spans a 4th down to a 3rd up; Secondary is
  bipolar (off at noon, octave down/up either side); Primary sets the harmony level over an
  always-present dry signal; Tracking is tight fully clockwise; Magic works only with the MAGIC
  switch on and self-oscillates near max. ACTIVATE has hold-for-momentary like MAGIC.
- Resizable window (75%–200%) that keeps the pedal's proportions and remembers its size.
- Presets: eight factory presets and your own, saved as files. Step through them with the
  arrows under ADVANCED or pick from the list; a `*` shows the sound has changed since.
- Advanced panel: fine-tune what's behind the knobs — pitch range, voice levels, tone range,
  tracking, lo-fi, the Magic loop and the output limiter. Your settings are saved with the
  session, can be made your default, and can be exported or imported as a file. An A/B switch
  lets you compare against the factory sound. The window grows to fit the panel and keeps the
  pedal's proportions.
- The Pitch knob and expression pedal labels follow the pitch range you set in the Advanced panel.
