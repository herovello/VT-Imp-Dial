#!/bin/bash
# Optional. Flashes the knob's second chip (ESP32-U4WDH) with the speaker sketch
# (Bluetooth speaker or AirPods rep counter). The main dial works the same without it.
# Run in Terminal:  bash install-speaker-chip.sh
set -eu
sketch="$(cd "$(dirname "$0")" && pwd)/imp-audio"
[ -f "$sketch/imp-audio.ino" ] || { echo "Can't find $sketch/imp-audio.ino." >&2; exit 1; }
cli="$HOME/.local/bin/arduino-cli"
[ -x "$cli" ] || cli=$(command -v arduino-cli) || { echo "Arduino CLI is required." >&2; exit 1; }
index="https://espressif.github.io/arduino-esp32/package_esp32_index.json"
core="esp32:esp32@3.2.0"
# The main installer keeps its ESP32 tools inside its build profile, so the
# speaker build needs its own copy (a one-time download of a few hundred MB).
if ! "$cli" core list --additional-urls "$index" | awk '{print $1" "$2}' | grep -qx "esp32:esp32 3.2.0"; then
    echo "Installing the ESP32 board tools (one time, a few minutes)..."
    "$cli" core update-index --additional-urls "$index"
    "$cli" core install "$core" --additional-urls "$index"
fi
work="${TMPDIR:-/tmp}/imp-audio-build"
lib="$work/ESP32-A2DP"
mkdir -p "$work"
if [ ! -d "$lib/.git" ]; then
    git clone --quiet https://github.com/pschatzmann/ESP32-A2DP.git "$lib"
fi
git -C "$lib" fetch --quiet origin
git -C "$lib" checkout --quiet 83ea80a3c8ea35d3da5707774ed9dc9fa5497482
fqbn="esp32:esp32:esp32:PartitionScheme=huge_app"
"$cli" compile --fqbn "$fqbn" --additional-urls "$index" --library "$lib" --build-path "$work/out" "$sketch"
# The second chip is on the knob's USB serial bridge: flip the USB-C plug at the
# knob so the Mac sees /dev/cu.usbserial* (not cu.usbmodem).
shopt -s nullglob
for ((i=0; i<30; i++)); do
    set -- /dev/cu.usbserial* /dev/cu.wchusbserial*
    (( $# )) && break
    (( i == 0 )) && echo "Flip the USB-C plug at the knob and reconnect. Waiting 30 seconds..." >&2
    sleep 1
done
(( $# )) || { echo "No serial bridge port found. Flip the plug at the knob and run this again." >&2; exit 1; }
"$cli" upload --fqbn "$fqbn,UploadSpeed=115200" --additional-urls "$index" --input-dir "$work/out" -p "$1" "$sketch"
echo "Speaker chip installed. Flip the plug back for normal dial updates."
echo "On the dial: Settings > Pair speaker, then put the speaker or AirPods in pairing mode."
