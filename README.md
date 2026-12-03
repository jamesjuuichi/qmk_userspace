# QMK Userspace — Massdrop/Drop CTRL v1 (`ghost_keyboard`)

External QMK Userspace repository for the **Massdrop/Drop CTRL v1** (`massdrop/ctrl`), pinned to **QMK `0.26.11`** — the final official QMK release that supports the `arm_atsam` platform before its removal in QMK `0.27.0` ([#24337](https://github.com/qmk/qmk_firmware/pull/24337)).

## Customizations (`keyboards/massdrop/ctrl/keymaps/ghost_keyboard`)
- **Caps Lock → Layer 2 (`MO(2)`):** Hold Caps Lock for a WASD arrow cluster (`W`/`A`/`S`/`D` → `Up`/`Left`/`Down`/`Right`, plus `N` → `NK_TOGG`).
- **Trimmed RGB Matrix effects (`config.h`):** Undefines all keyboard-level RGB Matrix animations except `ENABLE_RGB_MATRIX_SOLID_REACTIVE_SIMPLE` (without modifying QMK core files).

## Building Firmware

### Option 1: GitHub Actions (No local toolchain required)
The workflow in `.github/workflows/build_binaries.yaml` automatically compiles `massdrop_ctrl_ghost_keyboard.bin` against `qmk/qmk_firmware@0.26.11` on every push and publishes it to the **Releases** tab and workflow artifacts.

### Option 2: Build Locally
```bash
git clone --depth 1 --branch 0.26.11 https://github.com/qmk/qmk_firmware.git
cd qmk_firmware && git submodule update --init --depth 1 lib/printf
qmk config user.qmk_home="$(pwd)"
qmk config user.overlay_dir="/path/to/qmk_userspace"
qmk compile -kb massdrop/ctrl -km ghost_keyboard
```

## Flashing (CTRL v1)
Hold `Fn + B` for 0.5s (or press the recessed reset button on the underside) to enter bootloader mode, then flash `massdrop_ctrl_ghost_keyboard.bin` using `mdloader`:
```bash
mdloader --first --download massdrop_ctrl_ghost_keyboard.bin --restart
```
