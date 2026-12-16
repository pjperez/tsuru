# TSURU in a single HTML file

Build with Node.js 22 or later, npm, Clang with a wasm32 target and `wasm-ld`. On macOS, the build also looks for `rust-lld` in Rustup's stable toolchain. Set `CLANG` or `WASM_LD` to point to a different executable

```sh
cd web
npm ci --ignore-scripts
npm run build
npm test
```

Open `dist/TSURU.html` in a browser with WebGL 2, WebAssembly, Web Audio and `DecompressionStream('deflate-raw')`. That one file works offline. The other files in `dist/` are for the tests

To try it on a phone, run `npm start` and open port 4177 on your computer's LAN address. The server listens on all interfaces and serves only the game. Use `HOST` and `PORT` to change the address or port

## Play

| Input | Action |
| --- | --- |
| Touch | Tap to fly, slide to steer and pull down to dive. Tap Ⅱ to pause |
| Enter / P / R / Esc | Fly or resume / pause / restart / return to title |
| A / D or ← / → | Steer |
| Space, S or ↓ | Hold to dive and release to glide |
| Mouse | Left click to steer. Hold either button to dive |
| Gamepad | Left stick or D-pad to steer, A to dive, Start to pause, Back for title |
| M / C / F | Mute / reduce motion / show frame rate |

Switching tabs or losing the WebGL context pauses the flight. If the picture comes back, press Enter or tap to resume. **Try again** reloads the game from the start

Some browsers require a key press, click or tap to start audio and HTTPS for gamepads

## How it fits

[build.mjs](build.mjs) compiles the original [flight model](../flight.h) and [synth](../sound.h) to WebAssembly. It takes the course, models, lettering and score from [paper.h](../paper.h). [pack.mjs](pack.mjs) stores the Wasm, tables, [GLSL shaders](lake.glsl) and JavaScript in one compressed stream

The release build fails above 16,384 bytes. Compiler and linker versions can affect the size. For quicker builds, `npm run dev` skips the size check and uses faster compression

The [renderer](game.js) draws the scene and water in two passes. It reduces MSAA before reducing resolution and resizes the canvas inside the next draw to avoid blank frames in Safari

`npm test` unpacks the finished HTML, runs 15 flights at five frame rates, checks 106 seconds of stereo audio and simulates WebGL resets, display changes and slow frames. Press **F** in a browser to see the actual animation callback rate

The inline loader needs permission to run inline scripts, dynamically compiled JavaScript and WebAssembly if you host it with a Content Security Policy
