# VT Imp Dial firmware

This folder is the Arduino sketch for the dial (Waveshare ESP32-S3 Knob, 1.8-inch).

- **Easiest install:** the [web installer](https://herovello.github.io/VT-Imp-Dial/install/), in Chrome or Edge.
- **Mac command line:** `bash install-on-mac.sh` builds with Arduino CLI and uploads over USB. `bash install-on-mac.sh --upload-only` retries an upload.
- **Speaker chip:** `bash speaker-chip/install-speaker-chip.sh`, with the USB-C plug flipped at the knob.
- **Reports:** `Save Dial Report.command` saves the dial's set report to Downloads. `Run Bluetooth Check.command` times the trainer connection.

The [illustrated guide](https://herovello.github.io/VT-Imp-Dial/guide/) explains how to use the dial. The [full manual](../../docs/reference.md) covers every setting.

Build settings (pinned in `sketch.yaml`): ESP32 core 3.2.0, NimBLE-Arduino 2.5.0, GFX Library for Arduino 1.7.0, board `esp32s3` with `USBMode=hwcdc, CDCOnBoot=cdc, FlashSize=16M, PSRAM=opi, PartitionScheme=esp_sr_16`.
