# Doom on RP2350

A Doom port for a custom RP2350B board, based on
[DoomGeneric](https://github.com/ozkl/doomgeneric). The platform code handles
buttons, HDMI output, PSRAM, and game data stored in flash. The game renders at
320x200, doubled for 640x480 output.

Frame timings and memory usage are printed over USB serial. The timing report
separates engine work, input handling, framebuffer conversion, and waiting.

## Hardware

The board has an RP2350B, 16 MiB SPI flash, 8 MiB APS6404 PSRAM, HDMI, USB-C,
and a microSD slot. Doom uses PSRAM for engine memory and flash for the WAD.

HSTX video uses GPIO 12-19. The three buttons use GPIO 31, 32, and 39 with
pull-ups. PSRAM chip select is on GPIO 0. The build targets this board's wiring
and needs adaptation for other RP2350 boards.

## Dependencies

- CMake 3.24+, Ninja, and Arm GCC (tested with 15_2_Rel1).
- Raspberry Pi Pico SDK 2.3.1.
- Python 3.9+ and Git.
- DoomGeneric, downloaded below.

The Doom game data isn't included. Place one IWAD in `assets/`, keeping its
original name, such as `DOOM.WAD`, `DOOM1.WAD`, or `DOOM2.WAD`.

## Build and flash

Install the SDK and toolchain through the Raspberry Pi Pico VS Code extension.
The build preset uses the extension's Windows installation under `.pico-sdk`.

From this directory, download the engine version used by the port:

```sh
git clone https://github.com/ozkl/doomgeneric.git external/doomgeneric
git -C external/doomgeneric checkout e257a09527062bfb986b6e5e0780839b6cbd5b71
```

Run these commands with the Pico tools on PATH:

```sh
cmake --preset pico
cmake --build --preset pico
cmake --build build/pico --target doom_image
```

Hold BOOTSEL while connecting USB, then copy `build/pico/doom_complete.uf2` to
the board's USB drive. This contains both the firmware and WAD. Later firmware
updates only need `build/pico/doom_pico.uf2`.

In VS Code, open this folder and select **Terminal > Run Task**:

| Task | Upload |
| --- | --- |
| Run Doom (firmware + WAD) | First upload or a new WAD |
| Run Doom | Firmware changes |

## Controls

| Button | Menu | Gameplay |
| --- | --- | --- |
| Left (GPIO 31) | Up | Turn left |
| Middle (GPIO 32) | Confirm | Fire |
| Right (GPIO 39) | Down | Turn right |
| Both outer buttons | - | Move forward |
| Left + middle | - | Use door or switch |
| Middle + right | - | Enter |
| All three | Back | Open menu |

Release Confirm between menu screens.

USB serial also accepts these controls:

| Key | Action |
| --- | --- |
| W / S | Move forward / backward, menu up / down |
| A / D | Turn left / right |
| Space | Fire |
| E | Use door or switch |
| Enter | Confirm |
| Q | Open menu / back |
| 1-7 | Select weapon |

[DoomGeneric](https://github.com/ozkl/doomgeneric) retains its upstream GPL license and notices. Video output is
adapted from [Raspberry Pi's HSTX example](https://github.com/raspberrypi/pico-examples/tree/master/hstx/dvi_out_hstx_encoder), released under the BSD license. PSRAM initialization is
adapted from the reference code supplied with the board. Engine patches are
applied at build time by `tools/prepare_engine.py`.
