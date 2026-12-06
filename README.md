# GameBoyEmu

A Game Boy emulator written in C, with SDL2 for native graphics and keyboard input and an Emscripten/WebAssembly build for playing in a web browser on desktop and mobile.

## Features

- Game Boy CPU, memory bus, PPU, timers and cartridge emulation.
- 160 × 144 pixel display with nearest-neighbour scaling.
- Native SDL2 and browser builds from the same emulation core.
- Keyboard and mobile touch controls.
- Battery-backed cartridge RAM saves, with IndexedDB persistence in the browser when configured.
- Separate debug and optimized release builds.

## Project structure

```text
GameboyEmu/
├── src/           # CPU, bus, PPU, timer, cartridge and application code
├── include/       # C headers
├── frontend/      # HTML shell, CSS and JavaScript
├── roms/          # Local ROM files (supplied by the user)
├── build/         # Generated native object files
├── web/           # Generated WebAssembly builds
└── Makefile
```

## Native build (Linux / WSL)

Install the dependencies on Debian or Ubuntu:

```sh
sudo apt update
sudo apt install clang make libsdl2-dev
```

Build and run:

```sh
make release
./gameboy roms/pokemon_red.gb
```

For debugging with AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
make debug
./gameboy-debug roms/pokemon_red.gb
```

Use a Clang version that supports the C language standard selected in the Makefile.

## WebAssembly build

### Install Emscripten

```sh
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
cd ~/emsdk
./emsdk install latest
./emsdk activate latest
 source ./emsdk_env.sh
```

In each new terminal, activate the SDK before building:

```sh
source ~/emsdk/emsdk_env.sh
```

### Build and serve

From the project directory:

```sh
make web
make run-web
```

Open <http://localhost:8000/release/gameboy.html>.

For the instrumented web debug build:

```sh
make web-debug
make run-web
```

Open <http://localhost:8000/debug/gameboy.html>.

The web build preloads the ROM specified in the Makefile into Emscripten's virtual filesystem. To use a different local ROM:

```sh
make web ROM=roms/your_game.gb
```

The virtual ROM path must match the path expected by `main.c`. Do not distribute copyrighted ROMs without permission. The generated HTML must be served over HTTP rather than opened directly as a local file.

### Mobile access

Connect your phone and development computer to the same local network. Start the server with `make run-web`, then open `http://<computer-LAN-IP>:8000/release/gameboy.html` on your phone. The server must listen on a LAN-accessible interface; WSL2 NAT networking may require port forwarding or mirrored networking and firewall configuration.

## Controls

| Game Boy input | Keyboard |
| --- | --- |
| Directional pad | Arrow keys |
| A | Z |
| B | X |
| Start | Enter |
| Select | Backspace |
| Quit (native) | Escape |

The mobile frontend provides an on-screen D-pad, A/B, Start and Select buttons.

## Saving games

Use the game's original save menu to write battery-backed cartridge RAM. Native builds use `.sav` files. The browser build uses Emscripten IDBFS backed by IndexedDB when persistent storage is enabled, with saves under `/saves/` in the virtual filesystem. Allow autosave synchronization to complete before closing the page.

Browser saves are specific to the browser profile and origin (scheme, hostname and port). Clearing site data may delete them. Cartridge saves are not full emulator save states.

## Build targets

| Command | Description |
| --- | --- |
| `make` / `make release` | Optimized native build |
| `make debug` | Sanitizer-enabled native build |
| `make web` | Optimized WebAssembly build |
| `make web-debug` | Instrumented WebAssembly build |
| `make run` | Run native release with configured ROM |
| `make run-debug` | Run native debug with configured ROM |
| `make run-web` | Serve web builds on port 8000 |
| `make clean` | Remove generated builds |
| `make rebuild` | Clean and rebuild native release |

## Implementation notes

The emulator targets the original Game Boy clock of 4,194,304 Hz and nominal frame rate of approximately 59.7275 Hz (70,224 T-cycles per frame). Browser builds use an Emscripten main-loop callback rather than a blocking native loop. Emulation timing should be independent of display refresh rate to support both 30 Hz and high-refresh-rate mobile displays.

The custom browser interface lives in `frontend/`; edit these source files rather than the generated HTML under `web/`.

If the browser build is slow, use the release build and check emulation time, rendered FPS and callback frequency separately. If rendering fails or memory corruption is suspected, use the debug build and verify that the WebAssembly stack is large enough for the emulator's data structures.

## License and ROMs

Game Boy and Pokémon are trademarks of their respective owners. This is an independent emulator project and is not affiliated with Nintendo. ROM images are not required to be distributed with the emulator; supply your own legally obtained ROMs. No project license is specified here.
