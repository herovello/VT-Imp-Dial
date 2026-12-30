# VT Imp Dial: a remote dial for the Vitruvian Trainer+

[![Latest release](https://img.shields.io/github/v/release/herovello/VT-Imp-Dial)](https://github.com/herovello/VT-Imp-Dial/releases/latest)
[![Build](https://github.com/herovello/VT-Imp-Dial/actions/workflows/build.yml/badge.svg)](https://github.com/herovello/VT-Imp-Dial/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-Waveshare%20ESP32--S3%20Knob-green.svg)](https://www.aliexpress.us/item/3256809125345675.html)

<p align="center"><img src="docs/images/imp-dial-mockup.gif" width="340" alt="The Imp Dial start-up animation playing on the dial"><br><sub>The dial's landing screen: the 2-second start-up animation at power-on (drawn render of the dial).</sub></p>

VT Imp Dial is free firmware that turns a Waveshare round touch-screen knob into a Bluetooth remote for the **Vitruvian Trainer+**. Set the weight, pick the mode, pick up the handles and lift. The dial counts your reps, shows your range of motion, ends the set when you put the handles back, and needs no phone.

> **Safety:** every stop on the dial is a Bluetooth command to the trainer. Before your first loaded set, read the **[Emergency stop](https://herovello.github.io/VT-Imp-Dial/guide/#emergency-stop)** section. Voice commands are a convenience, not a safety system: two-word commands like "stop set" work best, and none work every time.

### See it in action

Scroll sideways through each row. For bigger versions with Previous and Next buttons, see the [website](https://herovello.github.io/VT-Imp-Dial/).

#### Working out

<table><tr><td align="center"><img src="docs/images/anim/set.gif" width="260" alt="A whole set"><br><sub><b>A whole set</b></sub></td><td align="center"><img src="docs/images/anim/reps.gif" width="260" alt="Rep counts"><br><sub><b>Rep counts</b></sub></td><td align="center"><img src="docs/images/anim/weight.gif" width="260" alt="Turning the weight"><br><sub><b>Turning the weight</b></sub></td><td align="center"><img src="docs/images/anim/mode-change.gif" width="260" alt="Changing mode"><br><sub><b>Changing mode</b></sub></td></tr></table>

#### Settings and training

<table><tr><td align="center"><img src="docs/images/anim/navigate.gif" width="260" alt="Getting around"><br><sub><b>Getting around</b></sub></td><td align="center"><img src="docs/images/anim/settings.gif" width="260" alt="Settings"><br><sub><b>Settings</b></sub></td><td align="center"><img src="docs/images/anim/training.gif" width="260" alt="Training"><br><sub><b>Training</b></sub></td><td align="center"><img src="docs/images/anim/fiendish.gif" width="260" alt="Fiendish Theme"><br><sub><b>Fiendish Theme</b></sub></td></tr></table>

#### Timer and stopwatch

<table><tr><td align="center"><img src="docs/images/anim/timer.gif" width="260" alt="Timer"><br><sub><b>Timer</b></sub></td><td align="center"><img src="docs/images/anim/timer-favorite.gif" width="260" alt="Changing a timer favourite"><br><sub><b>Changing a favourite</b></sub></td><td align="center"><img src="docs/images/anim/stopwatch.gif" width="260" alt="Stopwatch"><br><sub><b>Stopwatch</b></sub></td></tr></table>

<sub>Every animation is drawn by the dial's own screen code. The circles and arrows show where to tap, swipe or turn.</sub>

---

## Support the project

If the dial helps your training, you can tip me:

**[☕ Tip VT Imp Dial on Ko-fi](https://ko-fi.com/herovello)**

The dial would not exist without Project Phoenix. Please consider supporting them too:

**[☕ Tip Project Phoenix on Ko-fi](https://ko-fi.com/phoenixredux)**

---

## Install

| | Link | What it is |
|---|---|---|
| **Web installer** | [herovello.github.io/VT-Imp-Dial/install](https://herovello.github.io/VT-Imp-Dial/install/) | Plug the knob in with USB-C, click **Install** in Chrome or Edge. Installs the dial and, optionally, the speaker chip. |
| **Illustrated guide** | [herovello.github.io/VT-Imp-Dial/guide](https://herovello.github.io/VT-Imp-Dial/guide/) | Every screen, how to start and stop sets, settings and troubleshooting. |
| **Screen reference** | [What every part of every screen means](https://herovello.github.io/VT-Imp-Dial/guide/#screen-reference) | Numbered callouts for Ready, warmups, a working rep, the set summary, Timer and Stopwatch, plus every setting and its default. |
| **Emergency stop** | [Every way to stop a set](https://herovello.github.io/VT-Imp-Dial/guide/#emergency-stop) | End set, double-tap, handles back, Stall stop and voice, how dependable each one is, and what to do if Bluetooth drops. |
| **Every setting** | [Training](https://herovello.github.io/VT-Imp-Dial/guide/#training) · [Settings](https://herovello.github.io/VT-Imp-Dial/guide/#settings) · [Modes](https://herovello.github.io/VT-Imp-Dial/guide/#mode-options) | All 30 settings, each with where it is, its options, its default and what it does, plus every mode and its options. |
| **Don't like something?** | [Turn it off](https://herovello.github.io/VT-Imp-Dial/guide/#turn-it-off) | Every extra that can be switched off or hidden, and where to find it. |
| **Firmware files** | [Releases](https://github.com/herovello/VT-Imp-Dial/releases/latest) | Built firmware for both chips, and the source with a Mac command-line installer. |
| **Full manual** | [docs/reference.md](docs/reference.md) | Every setting in detail and the notes for every test build. |

A new knob needs the USB cable for its first install. Updates use the same web installer and keep your settings. The dial never uses Wi-Fi.

---

## Speaker setup (optional)

The knob has a second chip for **spoken reps or beeps on a Bluetooth speaker** (AirPods work too). It's installed separately, and **you have to flip the USB-C plug over at the knob to reach it.**

<p align="center"><img src="docs/images/usb-flip.svg" width="620" alt="Plugged in one way the computer sees the dial chip; flip the plug over at the knob and it sees the speaker chip"></p>

1. Install the dial first from the [web installer](https://herovello.github.io/VT-Imp-Dial/install/).
2. **Unplug the USB-C cable at the knob, flip the plug over, and plug it back in.**
3. Click **Install the speaker chip** and choose the **USB Serial / CH340** port (not "USB JTAG"). Leave Erase unticked.
4. **Flip the plug back** for normal dial updates.
5. On the dial: **Settings → Speaker → Pair**, put the speaker in pairing mode, then choose **Training → Rep counter**.

Full steps: [Spoken reps or beeps](https://herovello.github.io/VT-Imp-Dial/guide/#speaker) in the guide.

---

## What you need

| Part | Notes |
|---|---|
| [Waveshare ESP32-S3 Knob, 1.8-inch round touch LCD](https://www.aliexpress.us/item/3256809125345675.html) | The dial. It has two chips: an ESP32-S3 that runs the dial and an ESP32 used for the optional speaker feature. |
| Vitruvian Trainer+ | Connects over Bluetooth. Close the phone app first, because the trainer takes one connection at a time. |
| USB-C **data** cable and a computer with Chrome or Edge | For installing. Charge-only cables won't work. |
| Bluetooth speaker (optional) | For spoken reps or beeps. AirPods and other Bluetooth headphones work too. |
| Battery, magnets and a printed cup (optional) | To make it cordless and mount it. See [My next step](#my-next-step-a-magnetic-cordless-dial). |

---

## Features

### All six training modes
| Mode | On the dial |
|---|---|
| **Old School** | Weight per cable, Per rep progression or regression |
| **TUT** and **TUT Beast Mode** | Weight per cable, Per rep, TUT target cue |
| **Echo** | Hard to Epic, eccentric 100 to 130% |
| **Pump** | Weight per cable, Per rep |
| **Eccentric Only** | Weight per cable |

### Hands-free sets
- **Pick up to start.** The dial learns where the handles rest and starts the set when you lift, from the deck, at shoulder height or on a rack.
- **Put down to stop.** Return the handles and the set ends. Or tap **End set**, double-tap anywhere, or say "stop set".
- **Stop at top** ends a set at the top of a chosen rep. **Speed auto-end** ends it after two slow reps.
- **Set lock** ignores bumps to the knob during a set.

### See every rep
- Rep count from the trainer, with each new number shown as you reach the top.
- Range of motion around the rim, live load, and left/right balance.
- Speed loss warnings, and a summary with a rest countdown after each set.

### Extras
- Timer and stopwatch pages, with favourites and laps.
- Offline voice commands for starting and stopping sets and running the clocks.
- Trainer LED colours, set from the dial.
- Spoken reps (male or female voice) or beeps on a Bluetooth speaker, using the knob's second chip. AirPods work too.
- Optional **Fiendish Theme** with Balor artwork and alternate mode names.
- Machine diagnostics, screen sleep, vibration cues and a start-up animation.

---

## My next step: a magnetic, cordless dial

Next, I'm printing a magnetic backing so my dial runs on battery and sticks to the trainer or rack. I haven't tested these parts together yet, so check the battery connector and polarity before you plug anything in.

- **Backing:** [yeti-knob-cup](https://github.com/Schnibbz/yeti-knob-cup) by Schnibbz, a printable magnetic cup for this knob.
- **Battery:** [the LiPo battery I bought](https://www.amazon.com/dp/B0FT3CZ6N1)
- **Magnets:** [the magnets I bought](https://www.amazon.com/dp/B0F4KQZ164)

The dial already shows its battery level as one to four bars, and shows USB with a bolt on USB power.

---

## What's new

See the [Releases page](https://github.com/herovello/VT-Imp-Dial/releases) for every release.

- **V1.1** gives three Fiendish Theme modes new names (Ironforged, Chainbound and Retribution), adds your own LED colors and a Screen rotation setting, makes rep counts and rep vibration clearer, and shows the battery as bars. [Release notes](docs/release-notes/V1.1.md)
- **V1** is the first public release: the Fiendish Theme with Balor artwork, a start-up animation, spoken reps and beeps on the beat, a Speaker Bluetooth switch and a USB charging indicator. [Release notes](docs/release-notes/V1.md)

---

## Building from source

The [Build workflow](.github/workflows/build.yml) compiles both chips on every push and publishes the website. To build yourself:

- [Arduino CLI](https://arduino.github.io/arduino-cli/) with the ESP32 core **3.2.0**, **NimBLE-Arduino 2.5.0** and **GFX Library for Arduino 1.7.0**. The versions are pinned in [`firmware/vt-imp-dial/sketch.yaml`](firmware/vt-imp-dial/sketch.yaml).
- **Mac:** `bash firmware/vt-imp-dial/install-on-mac.sh` builds and uploads the dial over USB.
- **Speaker chip:** `bash firmware/vt-imp-dial/speaker-chip/install-speaker-chip.sh` (flip the USB-C plug at the knob first).
- **Screens without hardware:** [`tools/host-checks/guide_shots.cpp`](firmware/vt-imp-dial/tools/host-checks/guide_shots.cpp) draws the real screens on your computer. That's how the guide pictures are made.

---

## Project structure

```
VT-Imp-Dial/
├── firmware/
│   └── vt-imp-dial/            # Dial firmware (Arduino sketch for the ESP32-S3)
│       ├── vt-imp-dial.ino
│       ├── ready_*.hpp         # Screens, Bluetooth link, sets, settings
│       ├── install-on-mac.sh   # Command-line installer for Mac
│       ├── *.command           # Mac helpers: set reports and Bluetooth checks
│       ├── speaker-chip/       # Speaker chip firmware (ESP32) and installer
│       ├── art/                # Source artwork
│       └── tools/              # Asset generators and host-side screen checks
├── docs/                       # Website on GitHub Pages
│   ├── index.html
│   ├── guide/                  # Illustrated guide
│   ├── install/                # Web installer (ESP Web Tools)
│   ├── images/screens/         # Screens drawn by the firmware's own code
│   ├── reference.md            # Full manual
│   └── release-notes/
└── .github/workflows/build.yml # Builds firmware, Pages site and releases
```

---

## Credits

- **[Project Phoenix](https://github.com/9thLevelSoftware/Project-Phoenix-MP)** by 9th Level Software and the Phoenix contributors. Everything the dial knows about talking to the Trainer+ over Bluetooth was learned from the Phoenix app: starting and stopping sets, the training modes and resistance, rep and load reports, LED colours, and stall handling. The name **Imp** is a tribute to Phoenix's creator. Please [support Phoenix on Ko-fi](https://ko-fi.com/phoenixredux).
- **[yeti-knob-cup](https://github.com/Schnibbz/yeti-knob-cup)** by Schnibbz, for the magnetic backing.
- **Artwork:** the Imp Dial start-up art and the Balor artwork were created with ChatGPT image generation, then prepared for the dial's screen.
- Open-source libraries and voices: see [NOTICE.md](NOTICE.md).

---

## Contributing and help

Found a bug or have an idea? Open an [issue](https://github.com/herovello/VT-Imp-Dial/issues). For a set that stopped unexpectedly, attach the report from `Save Dial Report.command` (Mac) if you can.

---

## License

The VT Imp Dial firmware and website are released under the [MIT License](LICENSE). Third-party parts keep their own licenses; see [NOTICE.md](NOTICE.md).

---

*VT Imp Dial is a hobby project. It isn't affiliated with or endorsed by Vitruvian (RCI Fitness), Waveshare or Project Phoenix. The trainer can apply heavy resistance: start light, keep control of the handles, and use the dial at your own risk.*
