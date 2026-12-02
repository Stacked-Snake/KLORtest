# KLOR ZMK config (ported from `mainklor.vil`)

Self-contained repo: it **includes the KLOR shield** (`config/boards/shields/klor/`), so it builds on its own.
Same 4 layers, combos, key overrides, encoder maps and macro as your Vial export, plus a layer screen on the **right** OLED and a rolling cat on the **left** OLED (previews in `preview/`). No RGB, no haptics.

## Build

Push to GitHub. Actions builds `klor_left`, `klor_right`, `settings_reset` (download the `firmware` artifact). ZMK is pinned to **v0.3.0** in two places that must match: `config/west.yml` and `@v0.3.0` in `.github/workflows/build.yml`.

```
.github/workflows/build.yml      CI
build.yaml                       what to build (board + shields)
config/west.yml                  ZMK version pin
config/klor.keymap, klor.conf    keymap + settings
config/boards/shields/klor/      the KLOR shield (pins, matrix, encoders, OLED)
CMakeLists.txt Kconfig zephyr/   OLED code as a tiny module (picked up automatically by CI)
src/                             OLED renderer + cat frames
```

## Flash

`settings_reset.uf2` to each half first, then `klor_left.uf2` / `klor_right.uf2` (double-tap reset). The halves talk to each other over **Bluetooth**; the **right** half is the one that talks to your computer (USB or BT).

## Hardware notes

- **Pins** come from the KLOR QMK config (matrix rows C6 D7 E6 B4, cols F6 F7 B1 B3 B2 B6, encoders F5/F4, 128x64 OLED), translated to Pro Micro numbers. Needs an **nRF52840 Pro Micro-footprint board (nice!nano or clone)**.
- **TRRS:** the KLOR's TRRS carries only *one* serial data wire (QMK `SOFT_SERIAL_PIN D2`). ZMK's wired split needs two (full-duplex UART), so this config does **not** use the cable for data. The halves link over BLE; the cable can only supply power. Each half needs power: a battery, or USB into each half.
- **RP2040 boards cannot run this** (no Bluetooth, and no usable wired split on this PCB).
- The OLED picture orientation depends on how your panels are mounted: if upside down set `CONFIG_KLOR_OLED_ROTATION=180` in `config/klor.conf`; dark-on-light -> `CONFIG_KLOR_OLED_INVERT=y`.

## Port notes

- Layer names (DVORAK / NUM / GAME / FN) are my labels (`#define`s in the keymap, `src/klor_layer_names.h`).
- Key overrides became mod-morphs on the keys carrying the trigger, only on the layers Vial enabled them for. All 44,544 layer/key/modifier combinations were checked against the Vial rules.
- Combos exist at every position pair where both keycodes occur, 100 ms like Vial. `TAB+I -> TG(0)` is a no-op in QMK, so it is "back to base layer" here.
- The three Vial encoder steps that were RGB actions are `&none` (no LEDs).
- Not ported: disabled override #31, tap dances TD0/TD1 (unused; ZMK has no tap-then-hold). Macro M0 is defined as `&macro_alt_f10`, unused like in Vial.
- ZMK-only extras on the FN layer: F2+F3 / F3+F4 / F4+F5 = Bluetooth profile 0/1/2, F1+F2 = clear bond, F1+F6 (left hand) and Y+P (right hand) = bootloader.
- The left knob lives on the peripheral half; ZMK v0.3 may not forward peripheral encoders (the original KLOR config has the same limitation).

## Changing the cat

`python3 tools/make_cat.py` regenerates `src/cat_frames.h` (edit `draw_cat()`); needs Pillow.
