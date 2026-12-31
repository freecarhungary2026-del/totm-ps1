# Tomb of the Mask — PlayStation 1

A native PlayStation 1 homebrew port of Tomb of the Mask.

## Package Contents

- `src/` — full C source code
- `include/` — shared headers
- `tools/` — art and audio generator scripts
- `Makefile` — PSn00bSDK build script
- `iso.xml`, `system.cnf` — ISO layout and boot configuration
- `LICENSE` — project license

## Playing

1. Enter releases page.
2. Download latest compiled iso.
3. Boot `tombofthemask.iso` in a PlayStation emulator such as DuckStation, Mednafen, or PCSX-Redux.
4. Alternatively, burn the ISO to a CD-R for use on a modded or backup-compatible console.

The game has been tested in DuckStation at 320×240 with stable 60 FPS gameplay and menus, including dense stage 32.

## Controls

| Input | Action |
| --- | --- |
| D-Pad | Move in gameplay / navigate menus |
| Cross | Confirm / use shield in gameplay |
| Circle | Back / cancel |
| Start | Confirm / start / pause |
| Select | Menu and system input |

In gameplay, hold a direction to move and press Cross to activate a shield.

## Features

- 200 stages plus Arcade mode
- Masks, upgrades, missions, shop, and chest systems
- Custom stage editor
- Save format version 5 with automatic migration from versions 1–4
- PlayStation memory card save support
- Demo playback on the start and title screens

## Building from Source

Requirements:

- PSn00bSDK 0.24 Linux release with the `mipsel-none-elf` toolchain and `mkpsxiso`
- GNU Make

Build the ISO:

```sh
make -j4 SDK=/path/to/PSn00bSDK-0.24-Linux iso
```

If `SDK` is not specified, the Makefile uses its default toolchain path. The output is written to:

```text
build/tombofthemask.iso
```

Other targets:

```sh
make -j4 SDK=/path/to/PSn00bSDK-0.24-Linux        # build executable only
make clean                                        # remove build directory, including the ISO
```

## Checksums

- ISO SHA-256: `8715e0de98a7e2d587a95072c9787687356e46b650f60f67d5101c2a379f5bcd`
- ISO MD5: `e2410d27dd044b2aea9ab36544f69da4`
- ISO size: 1,307,712 bytes

## License

See `LICENSE` for licensing information.
