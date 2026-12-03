# QMK Userspace — Massdrop/Drop CTRL v1 (`ghost_keyboard`)

External QMK Userspace repository for the **Massdrop/Drop CTRL v1** (`massdrop/ctrl`), pinned to **QMK `0.26.11`** — the final official QMK release that supports the `arm_atsam` platform before its removal in QMK `0.27.0` ([#24337](https://github.com/qmk/qmk_firmware/pull/24337)).

## Customizations (`keyboards/massdrop/ctrl/keymaps/ghost_keyboard`)
- **Caps Lock → Layer 2 (`MO(2)`):** Hold Caps Lock for a WASD arrow cluster (`W`/`A`/`S`/`D` → `Up`/`Left`/`Down`/`Right`, plus `N` → `NK_TOGG`).
- **Delayed Solid / Rainbow Reactive RGB (`DELAYED_SOLID_REACTIVE`, default mode):**
  - Keypresses stay dark during a configurable **1s–10s** wait (default **2s**), then light up and smoothly fade out. Tracks up to 128 queued key hits so fast typing across a 10-second delay is never dropped.
  - **Solid Color vs Rainbow Clock switch (`Fn + X`):**
    - **Solid Color:** Uses your configured Hue (`Fn + R/F`), Saturation (`Fn + T/G`), Brightness (`Fn + W/S`), and Fade Speed (`Fn + E/Q`).
    - **Rainbow Clock:** A continuous clock cycles through the hue wheel (~10.2s per full loop) at full saturation; each keypress snapshots the clock's current hue and lights up with that recorded color after the delay (only Brightness and Fade Speed apply).
- **Trimmed RGB Matrix effects (`config.h`):** Keeps only `SOLID_COLOR`, `SOLID_REACTIVE_SIMPLE` (instant), and `DELAYED_SOLID_REACTIVE` (delayed solid/rainbow).

## RGB & Delay Key Combos (`Fn` = `MO(1)`, right of Right Alt)

| Combo | Action |
| :--- | :--- |
| `Fn + X` | Toggle **Solid Color ↔ Rainbow Clock** — flashes row `1`–`0` in solid or rainbow |
| `Fn + -` | Decrease reactive delay (`-1s`, min `1s`) — flashes keys `1`..`N` to show setting |
| `Fn + =` | Increase reactive delay (`+1s`, max `10s`) — flashes keys `1`..`N` to show setting |
| `Fn + R` / `Fn + F` | Hue up / down *(Solid Color mode)* |
| `Fn + T` / `Fn + G` | Saturation up / down *(Solid Color mode)* |
| `Fn + W` / `Fn + S` | Brightness up / down *(both modes)* |
| `Fn + E` / `Fn + Q` | Fade speed faster / slower *(both modes)* |
| `Fn + D` / `Fn + A` | Cycle mode (Delayed Reactive / Instant Reactive / Solid Color) |
| `Fn + Z` | Cycle RGB zones (All → Keylights → Underglow → Off) |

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
