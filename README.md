# Duckworth Distance (JUCE VST3 / AU / Standalone)

Place any sound in 3D space with your own GUI artwork as the interface.

## Controls
**On the artwork**
| Control | What it does |
|---|---|
| Distance (Near..Far, 1-100 m) | Level drop, air absorption and more reverb as it moves away |
| Pre Delay (0-250 ms) | Delay before the reverb starts |
| Width | Stereo width of the processed sound |
| Level | Output level (-inf..0 dB) |
| Ducking | Reverb tail ducks while the input is playing |
| Room Size (arrows) | Booth / Small Room / Large Studio / Hall / Cathedral |
| Filter | Centre = off. Left = low cut, right = high cut |
| Mode | Stereo / Mono / Mid-Side input handling |
| Radar | Drag the glowing dot: angle = azimuth, distance = how far from you |
| Preset arrows | 8 factory presets ("Far Away Dream" is the default) |
| Meters | Left = input, right = output |

**Extra strip under the artwork**
Azimuth (-180..180, behind you past 90), Elevation (above = brighter), Level Drop,
Air (air absorption), Room (reverb amount) and Mix (dry/wet).

Double-click a knob to reset it; drag while holding Shift for fine control.
The window is resizable.

## Build on GitHub (no local setup)
1. Create a new GitHub repo and push this folder to the `main` branch.
2. Open the **Actions** tab. The *Build Distance* workflow runs automatically.
3. Download `Distance-Windows`, `Distance-macOS` or `Distance-Linux` from the run page.
4. To publish a release: `git tag v1.0.0 && git push --tags`.

Edit `COMPANY_NAME`, `PLUGIN_MANUFACTURER_CODE` and `PLUGIN_CODE` in `CMakeLists.txt` first
(four characters each, at least one uppercase letter).

## Artwork files
`Resources/gui.png` is your artwork, and `Resources/cap_*.png` are the knob caps cut out of it
(pointer removed) so the live pointers can be drawn on top. They are embedded into the plugin
at build time. To restyle, replace `gui.png` and keep the knob positions in `Source/PluginEditor.cpp`.

## Install
- **Windows:** copy the `.vst3` folder to `C:\Program Files\Common Files\VST3\`
- **macOS:** `~/Library/Audio/Plug-Ins/VST3/` (AU: `Components/`). Unsigned, so run `xattr -cr "Duckworth Distance.vst3"` once.
- **Linux:** `~/.vst3/`
