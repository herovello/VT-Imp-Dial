# Credits and third-party notices

The MIT License in [LICENSE](LICENSE) covers the original VT Imp Dial code, artwork and website in this repository. The projects below keep their own licenses and copyrights.

## Project Phoenix

[Project Phoenix](https://github.com/9thLevelSoftware/Project-Phoenix-MP) (© Project Phoenix Contributors, proprietary license) is the community app for the Vitruvian Trainer+. VT Imp Dial is separate firmware written for the Waveshare knob. It contains no Phoenix source files, but its Trainer+ Bluetooth integration was learned from Phoenix. That covers the activation and stop commands, the mode profiles, rep and load notifications, the LED colour presets and the Just Lift stall handling. Comments in the firmware link to the Phoenix code each part follows. Thank you to Phoenix's creator and contributors. Please [support Phoenix on Ko-fi](https://ko-fi.com/phoenixredux).

## Built with

| Project | Used for |
|---|---|
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) | Board support for both chips |
| [ESP-SR](https://github.com/espressif/esp-sr) (Espressif) | Offline English speech commands. Its model is included in the dial firmware download (`srmodels.bin`). |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Bluetooth Low Energy link to the trainer |
| [GFX Library for Arduino](https://github.com/moononournation/Arduino_GFX) | Display driver |
| [ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP) | Bluetooth audio on the speaker chip |
| [Kokoro](https://huggingface.co/hexgrad/Kokoro-82M) (Apache 2.0) | The "Michael" and "Heart" voices used for the spoken rep count |
| [ESP Web Tools](https://github.com/esphome/esp-web-tools) | The browser installer |

Each library is downloaded at build time under its own license, except where noted above.

## Hardware and mounting

- [Waveshare ESP32-S3 Knob Touch LCD 1.8](https://www.waveshare.com/product/esp32-s3-knob-touch-lcd-1.8.htm)
- [yeti-knob-cup](https://github.com/Schnibbz/yeti-knob-cup) by Schnibbz, a magnetic backing for the knob

## Artwork

The Imp Dial start-up art and the Balor artwork (`firmware/vt-imp-dial/art/`) were created with ChatGPT image generation and prepared for the dial's 360×360 screen by the scripts in `firmware/vt-imp-dial/tools/`.

## Trademarks

Vitruvian and Trainer+ are trademarks of their owners. VT Imp Dial isn't affiliated with or endorsed by Vitruvian (RCI Fitness), Waveshare or Project Phoenix.
