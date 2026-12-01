# KLOR ZMK config (ported from `mainklor.vil`) - TRRS wired, no RGB, no haptics

Same 4 layers, combos, key overrides, encoder maps and macro as your Vial export, plus a layer screen on the **right** OLED and a rolling cat on the **left** OLED (previews in `preview/`).

## Build (GitHub Actions)

`.github/workflows/build.yml` builds on every push. Drop this into a fork of `GEIGEIGEIST/zmk-config-klor` (it supplies the KLOR shield in `config/boards/shields/klor/`; this repo does not contain one), push, open **Actions**, download the `firmware` artifact: `klor_left.uf2`, `klor_right.uf2`, `settings_reset.uf2`.

Pinned to ZMK **v0.3.0** in two places that must match: `config/west.yml` and the `@v0.3.0` in the workflow.
To follow ZMK `main` (Zephyr 4.1) set both to `main` and change board names to `nice_nano//zmk` in `build.yaml`.

## If the build says "No shield named 'klor_right' found"

This repo does not contain the KLOR shield, your fork does. Find the folder holding `klor_left.overlay` / `Kconfig.shield` in your fork:
- `boards/shields/klor/` at the repo root: works with the `zephyr/module.yml` in this zip (it sets `board_root: .`). **Do not overwrite your own `zephyr/module.yml`, `CMakeLists.txt` or `Kconfig` if you already have them: merge instead.**
- `config/boards/shields/klor/`: works as is.
- Neither exists (fresh repo): copy the shield folder over from `GEIGEIGEIST/zmk-config-klor`.

## Before you push: set your controller

`build.yaml` says `nice_nano_v2`. Change all three entries if your KLOR has something else (e.g. `sparkfun_pro_micro_rp2040`). ATmega32U4 Pro Micros / Elite-C cannot run ZMK at all.

## Wired TRRS: the important part

- ZMK's wired split is **full-duplex UART**, i.e. **two data wires** through the cable (plus VCC/GND). It does **not** work over a single-data-wire TRRS like QMK's `SOFT_SERIAL_PIN`. If your KLOR's jack only carries one data line, ZMK cannot run the halves over the cable (the halves would need Bluetooth, which needs an nRF52840 controller and the original BLE setup, not this config).
- `config/klor_wired.dtsi` points ZMK at the controller's standard Pro Micro UART (`&pro_micro_serial`, D0/D1). If your PCB routes the cable to other pins this needs a pinctrl override; the OLED I2C is not on those pins.
- **USB goes in the RIGHT half.** The right half is built as the split central (so it knows the active layer for the layer screen); the left is powered through the cable. Deep sleep is off for that reason.
- For a Bluetooth split instead: delete the `#include "klor_wired.dtsi"` line in the keymap and the two wired lines in `config/klor.conf`.

## No RGB / haptics

Nothing here enables underglow, per-key RGB or haptics. The three Vial encoder steps that were RGB actions (right knob clockwise on NUM, left knob both ways on FN) are now `&none`.

## Flash

1. `settings_reset.uf2` onto each half (nRF boards), then `klor_left.uf2` / `klor_right.uf2`.
2. Plug USB into the right half.

## Things I could not verify (no access to the shield files, nothing compiled against ZMK)

1. **Key order:** I assumed the shield lists keys row by row, left half then right half, 5/6/6/5 per half (44 keys). Compare the first row of your old keymap.
2. **Encoder sensor order** `<left, right>`, and that peripheral encoders work over the wired link (ZMK forwards peripheral sensors).
3. **OLED:** read from the panel at runtime (128x64 or 128x32). If dark-on-light set `CONFIG_KLOR_OLED_INVERT=y`; if rotated set `CONFIG_KLOR_OLED_ROTATION`.

## Port notes

- Layer names (DVORAK / NUM / GAME / FN) are my labels (`#define`s in the keymap, `src/klor_layer_names.h`).
- Key overrides became mod-morphs on the keys carrying the trigger, only on the layers Vial enabled them for. All 44,544 layer/key/modifier combinations were checked against the Vial rules.
- Combos exist at every position pair where both keycodes occur, 100 ms like Vial. `TAB+I -> TG(0)` is a no-op in QMK, so it is "back to base layer" here.
- Not ported: disabled override #31, tap dances TD0/TD1 (unused; ZMK has no tap-then-hold). Macro M0 is defined as `&macro_alt_f10`, unused like in Vial.
- ZMK-only extras on the FN layer: F1+F6 (left hand) and Y+P (right hand) = bootloader.

## Changing the cat

`python3 tools/make_cat.py` regenerates `src/cat_frames.h` (edit `draw_cat()`); needs Pillow.
