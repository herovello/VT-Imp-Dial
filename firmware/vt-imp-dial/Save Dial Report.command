#!/bin/bash
# RC32: saves the full dial report (recent sets, stuck screens, live check) to Downloads.
# Finds the Imp Dial port by itself. Uses the same Python 3 as the installer.
exec python3 - "$@" <<'PYTHON'
import argparse
import datetime
import fcntl
import glob
import os
from pathlib import Path
import select
import shutil
import stat
import subprocess
import sys
import tempfile
import termios
import time
import tty

BEGIN = b"IMP-DIAL-REPORT BEGIN"
END = b"IMP-DIAL-REPORT END"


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


def read_report(port):
    if not stat.S_ISCHR(os.stat(port).st_mode):
        raise ValueError(f"{port} is not a serial device.")
    lsof = shutil.which("lsof")
    if lsof:
        same_tty = port.replace("/dev/cu.", "/dev/tty.", 1)
        paths = [port] + ([same_tty] if port != same_tty and os.path.exists(same_tty) else [])
        used = subprocess.run([lsof, "-t", *paths], stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, timeout=4)
        if used.stdout.strip():
            raise ValueError("The port is busy. Close screen or Arduino Serial Monitor and retry.")
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        fcntl.ioctl(fd, termios.TIOCEXCL)
        tty.setraw(fd, termios.TCSANOW)
        settings = termios.tcgetattr(fd)
        settings[2] = (settings[2] | termios.CLOCAL) & ~termios.HUPCL
        settings[4] = settings[5] = termios.B115200
        termios.tcsetattr(fd, termios.TCSANOW, settings)
        termios.tcflush(fd, termios.TCIFLUSH)
        deadline = time.monotonic() + 15
        next_query = 0
        buffer = b""
        report = None
        waiting_for_storage = False
        while time.monotonic() < deadline:
            if report is None and time.monotonic() >= next_query:
                os.write(fd, b"?")
                next_query = time.monotonic() + 2
            if not select.select([fd], [], [], 0.25)[0]:
                continue
            chunk = os.read(fd, 4096)
            if not chunk:
                raise ValueError("The dial disconnected before it finished sending the report.")
            buffer += chunk
            while b"\n" in buffer:
                line, buffer = buffer.split(b"\n", 1)
                line = line.rstrip(b"\r")
                if line == BEGIN:
                    report = []
                elif report is not None:
                    if line == END:
                        if report == [b"Report storage is loading."]:
                            waiting_for_storage = True
                            report = None
                            continue
                        if not report:
                            raise ValueError("The dial returned an empty report. Retry the export.")
                        return b"\n".join(report) + b"\n"
                    report.append(line)
                    if len(report) > 2000:
                        raise ValueError("Incomplete report. Reconnect the dial and retry.")
            if len(buffer) > 65536:
                raise ValueError("Unexpected serial data. Check the selected port.")
    finally:
        os.close(fd)
    if waiting_for_storage:
        raise ValueError("The dial's report storage is still loading. Leave it connected and retry.")
    raise ValueError("No complete report received. Check that RC32 is installed, then retry. "
                     "If it keeps failing, turn the USB-C plug over at the knob.")


def save_report(report):
    folder = Path.home() / "Downloads"
    folder.mkdir(exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    with tempfile.NamedTemporaryFile(dir=folder, prefix=f"V-T-Imp-Dial_Report_{stamp}_",
                                     suffix=".txt", delete=False) as output:
        try:
            output.write(report)
            output.flush()
        except OSError:
            os.unlink(output.name)
            raise
    return output.name


parser = argparse.ArgumentParser(description="Save the Imp Dial report (last sets, stuck screens, live check) over USB.")
parser.add_argument("port", nargs="?", help="dial serial port (found automatically if omitted)")
try:
    arg = parser.parse_args().port
    port = check_port(arg) if arg else find_dial_port()
    print(f"Reading the dial report from {port}…", flush=True)
    report = read_report(port)
    print(report.decode("utf-8", errors="replace").rstrip())
    print(f"\nSaved to {save_report(report)}")
except (OSError, ValueError, subprocess.SubprocessError, termios.error) as error:
    sys.exit(f"Could not save the dial report: {error}")
PYTHON
