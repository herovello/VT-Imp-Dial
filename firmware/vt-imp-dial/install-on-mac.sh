#!/bin/bash
set -eu
cd "$(dirname "$0")"
mode=${1-}
if [[ $# -gt 1 ]]; then
    echo "Use one installation option at a time." >&2
    exit 2
fi
case "$mode" in
    ""|--upload-only) ;;
    *) echo "Usage: bash install-on-mac.sh [--upload-only]" >&2; exit 2 ;;
esac

# Each release folder has its own checked build for USB upload retries.
sketch_key=$(pwd -P | cksum | cut -d ' ' -f 1)
build_dir="${TMPDIR:-/tmp}/vitruvian-knob-v1-$sketch_key"

cli="$HOME/.local/bin/arduino-cli"
if [ ! -x "$cli" ]; then
    cli=$(command -v arduino-cli) || { echo "Arduino CLI is required." >&2; exit 1; }
fi
mkdir -p "$build_dir"
if [[ "$mode" == --upload-only ]]; then
    # Only a previous successful preflight in this sketch folder can be retried.
    python3 check_voice_image.py check "$build_dir"
else
    rm -f "$build_dir/usb-build.sha256"
    "$cli" compile --profile waveshare-knob --build-path "$build_dir" .
    "$cli" compile --profile waveshare-knob --build-path "$build_dir" --show-properties=expanded . > "$build_dir/profile.properties"
    python3 check_voice_image.py prepare "$build_dir"
fi
# On this dual-processor knob, only the S3 orientation exposes native USB.
# Take the snapshot after compilation because the port can change on reconnect.
shopt -s nullglob
set -- /dev/cu.usbmodem*
if (( $# == 0 )); then
    echo "Waiting up to 30 seconds for the knob. Reconnect the USB-C cable at the knob." >&2
    echo "If the port stays missing, flip the plug at the knob and reconnect." >&2
    for ((attempt=0; attempt<30; attempt++)); do
        sleep 1
        set -- /dev/cu.usbmodem*
        (( $# == 0 )) || break
    done
fi
if [[ -n ${IMP_DIAL_USB_PORT:-} ]]; then
    # The Bluetooth check identified this dial before compilation. Only upload
    # to that same port if it is still in the native USB enumeration.
    found=0
    for candidate in "$@"; do
        if [[ "$candidate" == "$IMP_DIAL_USB_PORT" ]]; then found=1; break; fi
    done
    if [[ "$found" != 1 ]]; then
        echo "The selected dial port changed. Reconnect it and rerun the Bluetooth check." >&2
        exit 1
    fi
    set -- "$IMP_DIAL_USB_PORT"
fi
case $# in
    0)
        echo "No native USB modem port found. Ports currently visible to Arduino:" >&2
        "$cli" board list >&2 || true
        exit 1
        ;;
    1) port=$1 ;;
    *)
        port=$(osascript - "$@" <<'APPLESCRIPT'
on run candidates
    set chosen to choose from list candidates with prompt "Select the Waveshare knob's ESP32-S3 port"
    if chosen is false then return ""
    return item 1 of chosen
end run
APPLESCRIPT
        )
        if [[ -z "$port" ]]; then exit 1; fi
        ;;
esac
echo "Uploading to $port"
exec "$cli" upload --profile waveshare-knob --build-path "$build_dir" --port "$port" .
