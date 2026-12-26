# Gravity

A synth where notes attract each other (VST3, AU and LV2 for macOS and Linux). Every
note is a cloud of 32 partials, and partials of different notes pull on each other like masses,
so held chords drift, beat and settle into pure tuning.

<p align="center"><img src="docs/gravity.png" alt="Gravity plugin window" width="560"></p>

## Download

Get ready-made builds under **[Releases](../../releases)**:

- `Gravity-v0.1-macOS.zip`: plugins, install guide and audio examples for macOS.
- Linux and newer macOS packages (`Gravity-linux-x64.tar.gz`, `Gravity-macOS.tar.gz`) are built automatically from this source by [GitHub Actions](../../actions).

You can also build Gravity yourself, see [Build from source](#build-from-source).

## Install (macOS release)

1. Copy `Gravity.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Gravity.component` to
   `~/Library/Audio/Plug-Ins/Components/`.
2. Gravity is not notarized by Apple, so macOS blocks it at first. Run this once in Terminal:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Gravity.vst3 ~/Library/Audio/Plug-Ins/Components/Gravity.component
   ```
3. Restart your DAW and rescan plugins. Gravity is an instrument from manufacturer "MW".

## Install (Linux package)

Unpack `Gravity-linux-x64.tar.gz`, then copy the plugins into your user plugin folders:

```sh
mkdir -p ~/.vst3 ~/.lv2
cp -r Gravity-linux-x64/Gravity.vst3 ~/.vst3/
cp -r Gravity-linux-x64/Gravity.lv2 ~/.lv2/
```

Rescan plugins in your DAW (Reaper, Bitwig, Ardour, Carla, ...). `Gravity-linux-x64/Gravity` is the standalone app. The package is built on Ubuntu 22.04; on very old distributions build from source instead.

## Controls

| Control | What it does |
|---|---|
| **Gravity** | Right attracts (chords pull into tune), left repels (beating), centre is off. |
| **Mass** (pad, vertical) | Light = plucks and bass, heavy = slow, drifting pads. |
| **Space** (pad, horizontal) | Stereo orbit of the partials plus reverb. |
| **Sun** | The lowest held note anchors; other notes glide into pure tuning with it. |
| **Collapse** | Released notes slide into the notes still held. |
| **Escape** | Hard hits fling partials upward. |
| **Dist** | Saturation before the reverb. |

The Orbit View at the bottom shows every partial live, with rings where partials have locked.

## Build from source

Gravity is built with [CMake](https://cmake.org) and the [JUCE](https://juce.com) framework.
JUCE 9.0.4 is downloaded automatically the first time you configure, so you only need a
compiler, CMake 3.22+ and Git.

### Linux

Tested on Ubuntu 22.04 (GitHub Actions). Install the build tools and the libraries JUCE needs
(Debian/Ubuntu package names; other distributions have equivalents):

```sh
sudo apt update
sudo apt install build-essential cmake git pkg-config \
  libasound2-dev libjack-jackd2-dev ladspa-sdk libfreetype-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
  libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev \
  libgtk-3-dev libwebkit2gtk-4.1-dev libcurl4-openssl-dev
```

Then build:

```sh
git clone https://github.com/mikaweinmayr/gravity-synth.git
cd gravity-synth
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
```

The build copies the plugins to `~/.vst3/Gravity.vst3` and `~/.lv2/Gravity.lv2`. All results are
also in `build/Gravity_artefacts/Release/` (`VST3/`, `LV2/` and the standalone app `Standalone/Gravity`).

### macOS

Install the Xcode Command Line Tools (`xcode-select --install`) and CMake (e.g. `brew install cmake`), then
run the same `git clone` and `cmake` commands as above. The AU and VST3 are copied to
`~/Library/Audio/Plug-Ins/Components/` and `~/Library/Audio/Plug-Ins/VST3/`; the standalone app is in
`build/Gravity_artefacts/Release/Standalone/Gravity.app`. Add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to the first `cmake` command for a universal build.

### Windows

Should work with Visual Studio 2022 and the same `cmake` commands (VST3 and standalone), but is untested.

### Tests (optional)

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DGRAVITY_BUILD_TESTS=ON
cmake --build build --config Release --parallel 4
./build/RenderTest_artefacts/Release/RenderTest      # engine tests, writes demo renders to ./renders
./build/UISnapshot_artefacts/Release/UISnapshot      # renders the plugin window to a PNG
```

## Licence

Gravity is free software under the **GNU Affero General Public License v3.0** (see [LICENSE](LICENSE)).
It is built with [JUCE](https://juce.com), used under JUCE's AGPLv3 open-source licence. The fonts
(Space Grotesk, JetBrains Mono) are under the SIL Open Font License. All third-party licences are listed in
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units and macOS are trademarks
of Apple Inc. Gravity is not affiliated with or endorsed by these companies.
