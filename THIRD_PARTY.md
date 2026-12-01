# Third-party code and attribution

Ocho is a standalone fork of [Bruce](https://github.com/BruceDevices/firmware)
reduced to the M5Stack Cardputer ADV; the attributions below are inherited from
Bruce for the code this fork keeps.

Bruce is licensed under the **GNU Affero General Public License v3.0 or later**
(AGPL-3.0-or-later); see [`LICENSE`](LICENSE).

Parts of Bruce's RF / sub-GHz module (`src/modules/rf/`) are **derived from**
other free-software projects. Those portions were modified to fit Bruce's native
RMT engine, data model and UI, but remain the work of their original authors and
are used under their respective licenses. Each affected source file carries a
header pointing back to this document.

> This file documents attribution for copyleft compliance. It is not legal
> advice; if you redistribute Bruce, review these obligations yourself.

## Sub-GHz protocols / KeeLoq

### Flipper Zero firmware — GPL-3.0-or-later
- Upstream: <https://github.com/flipperdevices/flipperzero-firmware>
- License: GNU General Public License v3.0
- Copyright (C) Flipper Devices Inc. and the flipperzero-firmware contributors.
- Used by: the KeeLoq block cipher, the manufacturer "learning" key-derivation
  schemes, the KeeLoq frame decoder/encoder framing, the `.sub` keystore format
  and protocol identities.
  Files: `src/modules/rf/protocols/rf_keeloq.{h,cpp}`,
  `src/modules/rf/protocols/rf_decoder.{h,cpp}`,
  `src/modules/rf/protocols/rf_encoder.{h,cpp}`.
- The receive-only FSK register profiles in
  `src/modules/rf/protocols/rf_fsk_receive_profile.h` derive from
  `lib/subghz/devices/cc1101_configs.c` at commit
  `3fb1d51727733d2007abc5ec636a89328857803e`. They do not include the PA table.

### Momentum firmware — GPL-3.0-or-later
- Upstream: <https://github.com/Next-Flip/Momentum-Firmware>
- License: GNU General Public License v3.0
- Copyright (C) the Momentum Firmware contributors.
- Used by: the extended KeeLoq manufacturer list and the model for the
  encrypted built-in keystore (`keeloq_mfcodes`), which Bruce mirrors by
  shipping an AES-encrypted keystore decrypted at runtime as a fallback.
  Files: `src/modules/rf/protocols/rf_keeloq.cpp`,
  `src/modules/rf/protocols/rf_keeloq_mfcodes_data.h` (generated),
  `tools/gen_mfcodes.py`.

> Note: the KeeLoq manufacturer keys themselves originate from the respective
> device manufacturers. They are proprietary key material; their redistribution
> is a separate concern from the GPL attribution above and is the redistributor's
> responsibility to evaluate.

### rc-switch (RCSwitch) — LGPL-2.1-or-later
- Upstream: <https://github.com/sui77/rc-switch>
- License: GNU Lesser General Public License v2.1
- Copyright (C) 2011 Suat Özgür and the rc-switch contributors.
- Used by: the classic OOK protocol timing table (the numbered `RcSwitch_N`
  protocols and the factor-based `{high,low}×te` model) and the
  capture/decode and send state machines that Bruce re-implemented over its
  native RMT engine.
  Files: `src/modules/rf/protocols/rf_registry.{h,cpp}`,
  `src/modules/rf/protocols/rf_decoder.{h,cpp}`,
  `src/modules/rf/protocols/rf_encoder.{h,cpp}`.

## ProtoPirate vehicle protocols

- Upstream: <https://github.com/RocketGod-git/ProtoPirate>, version 4.0,
  commit `4c9afe58f881a28ddb51015f63b84578e101068d`.
- Authors: RocketGod / The Pirates' Plunder and upstream contributors.
- License: GNU General Public License v3.0; see
  `src/modules/rf/protocols/PROTOPIRATE_LICENSE`.
- Vehicle codec implementations live in `src/modules/rf/protocols/decoders/`.
  Their framing and field logic retain upstream attribution; Bruce's existing
  `rf_registry_ext.cpp` owns discovery and native decode/encode callbacks.
- Local changes preserve the Kia V1/V2 and Ford V0 reception, full serial range,
  upload capacity and saved-field fixes, plus the Subaru unsigned-shift fix.
- Stateful pulse support derives from Flipper Zero firmware commit
  `3fb1d51727733d2007abc5ec636a89328857803e` (GPL-3.0-or-later),
  Copyright Flipper Devices Inc. and contributors. Shared cipher and Manchester
  helpers have one implementation in Bruce's RF module.
- The standalone Furi header tree, library registry, plugin catalogue and JSON
  engine are removed. A bounded C lifecycle adapter retains protocol-specific
  wide records without narrowing them to the legacy 64-bit key structure.
- No device-encrypted keystores or complete Flipper application parity are claimed.

## Bundled libraries (linked dependencies)

Fetched via PlatformIO `lib_deps` (see `platformio.ini`) and linked into the
firmware. Each library keeps its own license; the URL is the exact source Bruce
builds against. Consult each upstream repository for the authoritative license
text and copyright holders — the SPDX identifiers below are provided as a guide.

### Bruce/community forks (adjusted to build in Bruce)

Several dependencies are **forks** maintained for the project: they carry
patches for the pioarduino ESP32 core, memory reductions, API changes or
bug-fixes that upstream has not merged. They remain the work of their original
authors under the original license; only the fork host differs.

- **IRremoteESP8266** — fork of <https://github.com/crankyoldgit/IRremoteESP8266>
  (LGPL-2.1). Bruce uses <https://github.com/bmorcelli/IRremoteESP8266> (and
  `BorisKofman/IRremoteESP8266#Espressif-version-3` in the light build) for
  ESP32-Arduino-3.x compatibility.
- **SmartRC-CC1101-Driver-Lib** — fork of the ELECHOUSE CC1101 driver
  <https://github.com/LSatan/SmartRC-CC1101-Driver-Lib> (MIT). Bruce uses
  <https://github.com/bmorcelli/SmartRC-CC1101-Driver-Lib>.
- **Adafruit BusIO** — fork <https://github.com/emericklaw/Adafruit-BusIO_Bruce>
  (`1.17.2-bruce.1`) of <https://github.com/adafruit/Adafruit_BusIO> (MIT).
- **WireGuard-ESP32-Arduino** — <https://github.com/sayacom/WireGuard-ESP32-Arduino>
  (`feature/esp-netif` branch), an Arduino port of Jason A. Donenfeld's WireGuard
  (the embedded crypto is derived from the reference implementation).
- **ESP32-PsRamFS** — fork <https://github.com/bmorcelli/ESP32-PsRamFS>
  (`patch-1`) of <https://github.com/tobozo/ESP32-PsRamFS> (MIT).
- **SimpleCLI** — <https://github.com/rennancockles/SimpleCLI> fork of
  <https://github.com/spacehuhntech/SimpleCLI> (MIT).

### Upstream libraries (unmodified, from the PlatformIO registry)

- **Time** — `paulstoffregen/Time` (LGPL-2.1) —
  <https://github.com/PaulStoffregen/Time>
- **LibSSH-ESP32** — ESP32 port of libssh (LGPL-2.1) —
  <https://github.com/ewpa/LibSSH-ESP32>
- **NTPClient** (`3.2.1`, MIT) — <https://github.com/arduino-libraries/NTPClient>
- **ESP32Time** (`2.0.6`, MIT) — <https://github.com/fbiego/ESP32Time>
- **ArduinoJson** (MIT) — <https://github.com/bblanchon/ArduinoJson>
- **ESP8266Audio** & **ESP8266SAM** (`earlephilhower`, LGPL-2.1 / mixed) —
  <https://github.com/earlephilhower/ESP8266Audio>,
  <https://github.com/earlephilhower/ESP8266SAM>
- **TinyGPSPlus** (`mikalhart`, LGPL-2.1) —
  <https://github.com/mikalhart/TinyGPSPlus>
- **FFT** (`tinyu-zhao/FFT`) — <https://github.com/tinyu-zhao/FFT>
- **NimBLE-Arduino** (`h2zero`, `2.5`, Apache-2.0) —
  <https://github.com/h2zero/NimBLE-Arduino>
- **RF24** (`nrf24`, `1.4.11`, GPL-2.0/MIT) —
  <https://github.com/nRF24/RF24>
- **JPEGDecoder** (`Bodmer`) — <https://github.com/Bodmer/JPEGDecoder>
- **AnimatedGIF** (`bitbank2`, Apache-2.0) —
  <https://github.com/bitbank2/AnimatedGIF>
- **PNGdec** (`bitbank2`, `1.1.2`, Apache-2.0) —
  <https://github.com/bitbank2/PNGdec>
- **AsyncTCP** & **ESPAsyncWebServer** (`ESP32Async`, LGPL-3.0) —
  <https://github.com/ESP32Async/AsyncTCP>,
  <https://github.com/ESP32Async/ESPAsyncWebServer>
- **FastLED** (`3.10.3`, MIT) — <https://github.com/FastLED/FastLED>
- **RadioLib** (`jgromes`, `7.4.0`, MIT) — <https://github.com/jgromes/RadioLib>

## Vendored libraries (`lib/`)

Libraries checked into the tree under `lib/` (PlatformIO private libraries).
Some are Bruce-authored HAL glue; others are copied third-party code, sometimes
trimmed or adapted. Each retains its original author's license.

- **`lib/TFT_eSPI`** — Bodmer's TFT_eSPI (`2.5.43`), FreeBSD/MIT/BSD; itself
  derived from Adafruit_ILI9341 (MIT) and Adafruit_GFX (BSD). See
  `lib/TFT_eSPI/license.txt`. Upstream: <https://github.com/Bodmer/TFT_eSPI>.
- **`lib/Bad_Usb_Lib`** — BadUSB HID stack assembled from several sources, each
  keeping its own header:
  - `USBHIDKeyboard.*`, `USBHIDMouse.*`, `KeyboardLayout*` — Arduino LLC /
    Peter Barrett (LGPL-2.1); layouts derived from the Arduino Keyboard library.
  - `USBHID.*` — Espressif Systems (Apache-2.0), from the Arduino-ESP32 TinyUSB
    HID driver.
  - `BleKeyboard.*` — BLE HID keyboard/mouse (NimBLE port, in the lineage of
    T-vK's ESP32-BLE-Keyboard).
  - `CH9329_Keyboard.*` — CH9329 UART-HID bridge support.
- **`lib/HAL`** — Bruce's own hardware-abstraction layer
  (<https://github.com/pr3y/Bruce>). Wraps display backends (LovyanGFX, M5GFX,
  TFT_eSPI) and bundles:
  - `io_expander/Adafruit_AW9523.*` — Adafruit AW9523 GPIO expander driver (BSD),
    from <https://github.com/adafruit/Adafruit_AW9523>; plus a `PCA9555` driver.
  - `sd_card/*` — SD / SD_MMC / `sd_diskio` adapted from the Arduino-ESP32 SD
    library (Espressif / Arduino LLC, LGPL-2.1).
- **`lib/utility`** — M5Stack support code: `bq27220.*` (TI BQ27220 fuel gauge)
  and `Keyboard.*` (M5Cardputer keyboard matrix by "Forairaaaaa"), from
  M5Stack's board libraries (MIT).
- **JetBrains Mono** — the smooth fonts in `src/ui/fonts/` are generated from
  JetBrains Mono (SIL Open Font License 1.1) — <https://github.com/JetBrains/JetBrainsMono>.
