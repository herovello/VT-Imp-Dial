#!/bin/bash
# RC32: live speed log and live force check from the dial over USB. Press Control-C to stop; the log is saved in Downloads.
exec python3 - "$@" <<'PYTHON'
import datetime, fcntl, glob, os, select, subprocess, sys, termios, time, tty
from pathlib import Path


def find_dial_port(wait_seconds=30):
    """RC32: only the ESP32-S3's own USB port (cu.usbmodem) runs the Imp Dial
    firmware. cu.usbserial is the knob's second chip, which never answers."""
    deadline = time.monotonic() + wait_seconds
    told = False
    while True:
        ports = sorted(glob.glob("/dev/cu.usbmodem*"))
        if len(ports) == 1:
            return ports[0]
        if len(ports) > 1:
            picker = """on run candidates
                set chosen to choose from list candidates default items {item 1 of candidates} with prompt "More than one dial port found. Select the Imp Dial."
                if chosen is false then return ""
                return item 1 of chosen
            end run"""
            chosen = subprocess.run(["osascript", "-", *ports], input=picker, text=True,
                                    stdout=subprocess.PIPE, check=True).stdout.strip()
            if not chosen:
                sys.exit(0)
            return chosen
        if not told:
            if glob.glob("/dev/cu.usbserial*"):
                print("Only the knob's second chip (cu.usbserial) is showing, not the Imp Dial.\n"
                      "The dial may still be restarting. If nothing happens in a few seconds, unplug the\n"
                      "USB-C cable at the knob, turn it over, and plug it back in.\n"
                      f"Waiting up to {wait_seconds} seconds for the dial…", flush=True)
            else:
                print("Waiting for the dial's USB port. Connect the knob with a data cable; if nothing\n"
                      f"appears, turn the USB-C plug over at the knob. Waiting up to {wait_seconds} seconds…", flush=True)
            told = True
        if time.monotonic() >= deadline:
            sys.exit("The Imp Dial's USB port (cu.usbmodem) did not appear. Turn the USB-C plug over at the knob and retry.")
        time.sleep(0.5)


def check_port(port):
    if "usbserial" in port:
        sys.exit(f"{port} is the knob's second chip, not the Imp Dial. Leave the port out and this "
                 "command will find the dial, or turn the USB-C plug over at the knob.")
    return port


port = check_port(sys.argv[1]) if len(sys.argv) > 1 else find_dial_port()
fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
fcntl.ioctl(fd, termios.TIOCEXCL)
tty.setraw(fd, termios.TCSANOW)
settings = termios.tcgetattr(fd)
settings[2] = (settings[2] | termios.CLOCAL) & ~termios.HUPCL
settings[4] = settings[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, settings)
termios.tcflush(fd, termios.TCIFLUSH)

stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
out_path = Path.home() / "Downloads" / f"V-T-Imp-Dial_Speed_{stamp}.txt"
saved = []
print(f"Watching {port}. Use the dial normally (Home, a set, Stopwatch, Timer). Control-C to stop.", flush=True)
buffer = b""
on = False
next_toggle = 0
keep = False
try:
    while True:
        if not on and time.monotonic() >= next_toggle:
            os.write(fd, b"T")  # Toggle the live log; the dial answers ON or OFF.
            next_toggle = time.monotonic() + 2
        if not select.select([fd], [], [], 0.25)[0]:
            continue
        chunk = os.read(fd, 4096)
        if not chunk:
            break
        buffer += chunk
        while b"\n" in buffer:
            raw, buffer = buffer.split(b"\n", 1)
            line = raw.rstrip(b"\r").decode("utf-8", errors="replace")
            if line == "IMP-DIAL-SPEED OFF" and not on:
                next_toggle = 0  # It was already on from an earlier session; turn it back on.
                continue
            if line == "IMP-DIAL-SPEED ON":
                on = True
                continue
            if line.startswith("IMP-DIAL-SPEED t=") or line == "Live check":
                keep = True
            elif not line.startswith("  "):
                keep = False
            if keep:
                print(line, flush=True)
                saved.append(line)
except KeyboardInterrupt:
    pass
finally:
    try:
        if on:
            os.write(fd, b"T")
    except OSError:
        pass
    os.close(fd)
    if saved:
        out_path.write_text("\n".join(saved) + "\n")
        print(f"\nSaved to {out_path}")
PYTHON
