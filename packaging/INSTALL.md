# Installing Prism Spiral

Copy the plugin for your DAW into the folder below, then rescan plugins in your DAW.
Most DAWs use **VST3**. Logic and GarageBand use **AU**. Ardour, Bitwig and Reaper on Linux can also use **LV2**.
The **Standalone** app needs no DAW: plug in your guitar and play.

## Windows
| Format | Copy to |
|--------|---------|
| `VST3/Prism Spiral.vst3` | `C:\Program Files\Common Files\VST3\` |
| `LV2/Prism Spiral.lv2` | `%APPDATA%\LV2\` |
| `Standalone/Prism Spiral.exe` | anywhere |

The app isn't code-signed yet, so Windows SmartScreen may warn on first launch:
click **More info → Run anyway**.

## macOS (Apple Silicon and Intel, macOS 10.13+)
| Format | Copy to |
|--------|---------|
| `VST3/Prism Spiral.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `AU/Prism Spiral.component` | `~/Library/Audio/Plug-Ins/Components/` |
| `LV2/Prism Spiral.lv2` | `~/Library/Audio/Plug-Ins/LV2/` |
| `Standalone/Prism Spiral.app` | `/Applications/` |

The build isn't notarized by Apple yet, so macOS will block it at first. After copying,
run this in Terminal once:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Prism Spiral.vst3" \
        ~/Library/Audio/Plug-Ins/Components/"Prism Spiral.component" "/Applications/Prism Spiral.app"

For Logic, you may need to restart it (or log out and back in) before the AU shows up.

## Linux (x86_64)
| Format | Copy to |
|--------|---------|
| `VST3/Prism Spiral.vst3` | `~/.vst3/` |
| `LV2/Prism Spiral.lv2` | `~/.lv2/` |
| `Standalone/Prism Spiral` | anywhere (`chmod +x` if needed) |

## Expression pedal and MIDI

Prism Spiral listens to MIDI CC 11 for the expression pedal. You need a MIDI expression pedal or
a MIDI controller with an expression input. In your DAW, send that MIDI to the track with
Prism Spiral; in the standalone app, pick it under **Options → Audio/MIDI Settings**. In Logic,
Prism Spiral is listed under **MIDI-controlled Effects**. Right-click any control for MIDI Learn.
