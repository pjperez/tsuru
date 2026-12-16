<h1 align="center">TSURU 鶴</h1>
<p align="center"><strong>One song. Forty gates. Sixteen kilobytes.</strong></p>

<p align="center">
  <img src="media/flight.gif" width="600" alt="A red origami crane leads a flock across a lake during an eclipse, folds its wings under a moonlit curtain, and glides through a shrine gate at sunrise.">
</p>

<p align="center">
  <a href="https://github.com/pjperez/tsuru/releases/download/v1.0.0/TSURU.exe"><strong>Download TSURU.exe</strong> (Windows ARM64, 16 KiB)</a>
  · <a href="https://github.com/pjperez/tsuru/releases/download/v1.0.0/TSURU-flight.mp4">32-second preview with sound (MP4)</a>
</p>

You have **104 seconds** to fly a paper crane through 40 shrine gates. That's how long the song lasts. As you cross the lake, the sun slips behind the moon, lanterns rise from the water, and dawn returns.

Each clean pass brings another white crane into formation, up to eight. Four in a row add a harmony to the music. Eight turn your ribbons gold. Miss a gate and the flock scatters, but the song keeps playing. Fly a perfect 40 and **your crane turns gold**.

## Play

Run `TSURU.exe` on **Windows 11 on Arm** with a Direct3D 11 GPU. That's the only file you need. The first launch can take a moment while Windows compiles the shaders.

Press **Enter** to launch. Steer with **A/D** or **←/→**. Hold **Space** to fold your wings under the red curtains marked with arrows. Release it to glide over the low rails. Aim the crane's body between the pillars.

| Input | Action |
| --- | --- |
| Mouse | Click to switch to mouse steering. Hold either button to dive. Press A or D to switch back. |
| XInput controller | Left stick or D-pad to steer, A to launch or dive, Start to pause or resume, Back to exit. |
| P / R / Esc | Pause or resume / restart / exit |
| M / C | Toggle sound / reduce camera motion and effects |

To play in a browser, [build the standalone HTML file](web/README.md). On a touchscreen, slide to steer and pull down to dive

## What fits in 16 KiB?

The GIF above takes more space than **497 copies of the game**, including the music. The size limit applies to the shipped Windows executable: **16,384 bytes**. The preview and build tools aren't part of it.

- **The crane** starts as [18 points and 24 triangles](folds.mjs) for half a bird. The vertex shader mirrors the folds, flaps the wings and sweeps them back for a dive.
- **The lake** uses [a second, upside-down copy of the scene](lake.hlsl). The depth buffer resolves the reflections, then ripples bend them around the crane's wake.
- **The music** is [*Returning Water*](music.mjs), an original 120 BPM score. An [eight-voice stereo synth](sound.h) plays it live with percussion, delay and reverb. The [flight clock](sound.h) follows the audio playhead so gates land on the beat.
- **The packing** happens in [forge.mjs](forge.mjs). It minifies the shaders and compresses them with the course, geometry, lettering and score into [paper.h](paper.h).

The Windows version runs as native C and HLSL. It uses Windows' Kernel32, User32, Direct3D 11, D3DCompiler_47, Cabinet (MSZIP), WinMM and XInput 1.4. There's no browser, external game engine, recorded soundtrack or network request.

## Build from source

Use Visual Studio 2022 Build Tools with the MSVC ARM64 tools, the Windows 11 SDK and LLVM's `lld-link` on `PATH`. From the repository root in an ARM64 developer command prompt:

```bat
build.cmd
```

The included `paper.h` is enough for a native build. The script rejects an executable larger than 16,384 bytes. Compiler and linker versions can affect the result.

If you change the art, course, shaders or score, regenerate `paper.h` with Node.js before building:

```bat
npm install --no-save @gfx/zopfli@1.0.15
node forge.mjs --release
build.cmd
```

<details>
<summary>Run the offline checks and capture your own frames</summary>

Use Python 3 with Pillow and NumPy. Run these commands in a writable checkout. Neither test build displays a window or plays sound.

```bat
build.cmd check
python look.py --sim
python look.py --sheet 3
python look.py 3 13.7 34 63 82.4 -w 1728 -H 1152
python look.py --bench -2 106 -r 4 -w 1728 -H 1152
python look.py --audio -16 107.98
build.cmd buttons
python look.py --input
```

The preview uses the game's renderer, simulation and synth with scripted keyboard input. Negative times select the title. `-b 0` leaves the controls untouched. `score.pcm` is raw 48 kHz signed 16-bit little-endian stereo.

</details>
