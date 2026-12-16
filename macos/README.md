# TSURU on Apple silicon

On macOS 12 or later, install the Xcode Command Line Tools and Node.js 18 or later. From the repository root, run

```sh
./macos/build.sh
open build/macos/TSURU.app
```

The script signs the app locally. You can move it to Applications and play offline

Press **Return** to fly, steer with **A/D** or **←/→** and hold **Space** to dive. The [other controls](../README.md#play) work too. On a gamepad, use Menu to pause and Options to quit

| Key | Action |
| --- | --- |
| F | Show the render size, sample count and presented FPS |
| Q | Lock the game to native resolution or switch back to automatic scaling |
| Control-Command-F | Toggle full screen |

Switching windows pauses the game. Press **Return** or **P** to resume

## How it works

The app uses the original [flight model](../flight.h), [synth](../sound.h) and [packed tables](../paper.h). Audio Queue Services supplies the playback clock. [metal.mjs](metal.mjs) translates [lake.hlsl](../lake.hlsl) at build time, then Metal compiles it once at launch

The scene starts at the display's backing resolution with 4× MSAA where available. If the GPU keeps missing its frame budget, [quality.h](quality.h) scales both Metal passes down together. It steps back up after two seconds of headroom

## Checks

Build the test executable separately to keep the pilot and diagnostics out of the app

```sh
./macos/build.sh check
test_game=build/macos/TSURU-check
"$test_game" --self-test
"$test_game" --audio-test
"$test_game" --capture 1843 1152 build/macos/frames
"$test_game" --bench 3840 2160 60
```

These checks run without a window or sound. They cover the [Windows test flights](../simulation.h) at five frame rates, input, scaling and 106 seconds of stereo audio. The capture command writes seven PNGs and replaces files of the same name

The benchmark renders 106 simulated seconds offscreen. Its last argument is the number of frames per simulated second and must divide 120. To pace the same renderer with the display clock, use `--display-test W H` for adaptive scaling, `--native-test W H` for a fixed size or `--serial-test W H` to wait for each frame

To measure what actually reaches the screen, run a muted flight and keep its window in front until it exits

```sh
TSURU_FULLSCREEN=1 build/macos/TSURU-check --live-test
```

Add `TSURU_NATIVE=1` to lock the resolution. The test checks Metal presentation timestamps, the audio clock and a 40/40 finish. Set `TSURU_SAMPLES` to 1, 2 or 4 to test a supported sample count
