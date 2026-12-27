# Tomb of the Mask — PS1 Homebrew Port

A native PlayStation 1 homebrew demake/port of **Tomb of the Mask**, built from scratch as a standalone bootable ISO (~950 KB).

> Tested in DuckStation and PS1-compatible setups at 320×240 @ 60 FPS.

---

## Features

- **Bootable PS1 ISO** (~950 KB)
- **320×240 @ 60 FPS** native PS1 rendering
- **Arcade mode** and **Stages** progression
- **Masks system** with unlocks, equip states, and perks (e.g. *Cyclops: Coins +20%*)
- **Shop, Missions, and Chest** menus
- **Custom Level Editor** with 8 save slots and custom levels exclusive to this PS1 version
- **PS1 Memory Card saving** (Slot 1 `.mcd` support with custom saving screen)
- **Dash gameplay** with a **Shield** mechanic (`SHIELD (2)`)
- **Audio:** 32-second looping Tomb of the Mask track + upgraded SFX
- **Custom tile set** (blue/cyan chevron walls, hazard tiles, collectibles)

---

## Controls

### Menus

| Button | Action |
|---|---|
| **UP / DOWN** | Navigate menu |
| **OK (Cross / X)** | Confirm / Start |
| **BACK (Circle)** | Return / Pause |

### Gameplay

| Button | Action |
|---|---|
| **ARROWS** | Move / Dash direction |
| **DASH** | Dash |
| **OK** | Use Shield (2 charges) |
| **BACK** | Pause |

---

## Download & Run

1. Go to the **Releases** tab and download the latest `.zip` / ISO package.
2. Extract it and load the ISO/BIN+CUE in a PS1 emulator (e.g. **DuckStation**) or run on compatible PS1 hardware.
3. For Memory Card saves, ensure **Memory Card Slot 1** is enabled.

---

## Building from Source

Built using the PS1 homebrew toolchain (PSn00bSDK + `mkpsxiso`).

    git clone https://github.com/freecarhungary2026-del/totm-ps1.git
    cd totm-ps1
    make

The compiled ISO is generated using `iso.xml` and `mkpsxiso`.

---

## Project Structure

    totm-ps1/
    ├── src/          # Core game source (game, draw, audio, art, data)
    ├── include/      # Header files
    ├── tools/        # Build/packing tools
    ├── Makefile      # Build configuration
    ├── iso.xml       # mkpsxiso disc layout
    └── README.md

---

## Notes

- This is a **native PS1 homebrew rewrite/demake** — it does not emulate Android.
- Custom levels, the custom level editor, and the shield mechanic are exclusive additions to this PS1 version.
- Built and iterated in Google Cloud Shell.

---

## Credits

- **Original game:** PlaySide Studios
- **PS1 port / demake:** [freecarhungary2026-del](https://github.com/freecarhungary2026-del)
- **Toolchain:** PSn00bSDK / mkpsxiso

---

## Disclaimer

This is a non-commercial fan homebrew project. *Tomb of the Mask* and its original music/assets belong to their respective owners (PlaySide Studios). No affiliation with or endorsement by the original creators is implied.
