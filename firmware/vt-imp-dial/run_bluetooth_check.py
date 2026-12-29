"""Run the two unloaded Bluetooth measurements on an Imp Dial from a Mac."""
import datetime
import fcntl
import glob
import os
from pathlib import Path
import re
import select
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import termios
import time
import tty

BENCH = "IMP-DIAL-BENCH "
LABELS = ("Usual position", "Beside trainer")


def ports():
    return sorted(glob.glob("/dev/cu.usbmodem*"))


def choose_port():
    devices = ports()
    if not devices:
        raise ValueError("Connect the knob to the Mac with its USB data cable. Flip the plug at the knob and retry if needed.")
    if len(devices) == 1:
        return devices[0]
    picker = '''on run candidates
        set chosen to choose from list candidates with prompt "Select the Imp Dial's native USB port."
        if chosen is false then return ""
        return item 1 of chosen
    end run'''
    result = subprocess.run(["osascript", "-", *devices], input=picker, text=True,
                            stdout=subprocess.PIPE, check=True)
    port = result.stdout.strip()
    if port not in devices:
        raise ValueError("No dial selected.")
    return port


class Dial:
    def __init__(self, port):
        self.port = port
        self.buffer = b""
        self.fd = None

    def __enter__(self):
        if not stat.S_ISCHR(os.stat(self.port).st_mode):
            raise ValueError("The selected USB port is not a serial device.")
        lsof = shutil.which("lsof")
        if lsof:
            paths = [self.port]
            tty_port = self.port.replace("/dev/cu.", "/dev/tty.", 1)
            if tty_port != self.port and os.path.exists(tty_port):
                paths.append(tty_port)
            used = subprocess.run([lsof, "-t", *paths], stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, timeout=5)
            if used.stdout.strip():
                raise ValueError("The USB port is busy. Close screen or Arduino Serial Monitor and rerun the check.")
        self.fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            fcntl.ioctl(self.fd, termios.TIOCEXCL)
            tty.setraw(self.fd, termios.TCSANOW)
            attrs = termios.tcgetattr(self.fd)
            attrs[2] = (attrs[2] | termios.CLOCAL) & ~termios.HUPCL
            attrs[4] = attrs[5] = termios.B115200
            termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
            termios.tcflush(self.fd, termios.TCIFLUSH)
            return self
        except BaseException:
            self.__exit__(None, None, None)
            raise

    def __exit__(self, *args):
        if self.fd is not None:
            os.close(self.fd)
            self.fd = None

    def send(self, request):
        if os.write(self.fd, request) != len(request):
            raise OSError("USB request was incomplete.")

    def lines(self, timeout):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            while b"\n" in self.buffer:
                line, self.buffer = self.buffer.split(b"\n", 1)
                yield line.rstrip(b"\r").decode("utf-8", "replace")
            if len(self.buffer) > 8192:
                raise ValueError("Unexpected response on this USB port.")
            remaining = max(0, until - time.monotonic())
            if select.select([self.fd], [], [], remaining)[0]:
                data = os.read(self.fd, 4096)
                if not data:
                    raise OSError("The dial disconnected from USB.")
                self.buffer += data

    def identify(self):
        # RC27/28 ignore V. Request their read-only report only if the version
        # probe gets no reply; legacy firmware must never receive bench commands.
        old_report = False
        for query in (b"V", b"V?", b"V?"):
            self.send(query)
            for line in self.lines(2):
                version = re.fullmatch(r"IMP-DIAL-BENCH RC(\d+)/1", line)
                if version:
                    return int(version.group(1))
                if line.startswith(BENCH):
                    raise ValueError("This dial uses a different Bluetooth check protocol.")
                if line == "IMP-DIAL-REPORT BEGIN":
                    old_report = True
                if line == "IMP-DIAL-REPORT END" and old_report:
                    return 28  # Legacy report-capable Imp Dial; oldest supported firmware is RC27.
        raise ValueError("No Imp Dial answered on the selected port. Check the USB connection.")

    def command(self, request, choices, timeout=4):
        self.send(request)
        for line in self.lines(timeout):
            if line in choices:
                return line
        raise ValueError("The dial did not acknowledge the Bluetooth check command.")

    def window(self, number):
        self.send(b"S")
        section = None
        window = None
        for line in self.lines(5):
            if line == BENCH + "BEGIN":
                section, window = [], None
            elif section is not None:
                if line == BENCH + "END":
                    break
                if line.startswith("Window: "):
                    window = line
                if window == f"Window: {number}":
                    section.append(line)
                if len(section) > 100:
                    raise ValueError("Incomplete status response from the dial.")
        else:
            raise ValueError("Incomplete status response from the dial.")
        status = next((x[7:] for x in section if x.startswith("State: ")), None)
        if status not in ("idle", "running", "complete", "interrupted"):
            raise ValueError("Unexpected measurement status. Check the installed firmware version.")
        return status, section


def enter(prompt, timeout):
    print(prompt, flush=True)
    if not select.select([sys.stdin], [], [], timeout)[0]:
        raise ValueError("Prompt timed out. Rerun the check when ready.")
    if not sys.stdin.readline():
        raise ValueError("Open the command in Terminal or double-click it from Finder.")


def capture(dial, number):
    # The firmware permits the request only with an idle, connected trainer.
    until = time.monotonic() + (90 if number == 1 else 8)
    ack = BENCH + "OK"
    while time.monotonic() < until:
        if dial.command(b"A" if number == 1 else b"B", [ack, BENCH + "WAIT"]) == ack:
            break
        time.sleep(1)
    else:
        raise ValueError("The dial could not start this window. Check that Home shows the trainer connected and idle.")
    print(f"{LABELS[number-1]}: measuring for 30 seconds. Leave both handles on the deck.", flush=True)
    until = time.monotonic() + 55
    while time.monotonic() < until:
        state, report = dial.window(number)
        if state in ("complete", "interrupted"):
            return state, report
        if state == "idle":
            raise ValueError("The dial ended this measurement before recording results.")
        time.sleep(1)
    raise ValueError("Timed out waiting for the dial to finish the measurement.")


def run_check(dial, results):
    # Clear any left-over session before collecting a new pair of measurements.
    dial.command(b"X", [BENCH + "CLOSED"])
    print("Turn the trainer ON. Keep the knob in its usual location. Wait for Home to show it connected.\n"
          "If needed, use Settings → Bluetooth on the knob to connect the trainer.", flush=True)
    try:
        for number, label in enumerate(LABELS, start=1):
            if number == 2:
                enter("Move only the USB-connected knob beside the trainer. Leave both handles on the deck. Press Return when ready.", 105)
            state, report = capture(dial, number)
            results.append(label + "\n" + "\n".join(report))
            if state != "complete":
                raise ValueError(f"The {label.lower()} measurement was interrupted. Its details were retained.")
    finally:
        # Firmware also expires abandoned sessions. X cannot change resistance.
        try:
            dial.command(b"X", [BENCH + "CLOSED"], 2)
        except (OSError, ValueError):
            print("The dial could not confirm closing the check; leave the handles on the deck.", file=sys.stderr)


def save(results):
    folder = Path.home() / "Downloads"
    folder.mkdir(exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=folder,
                                    prefix=f"V-T-Imp-Dial_Bluetooth_Check_{stamp}_",
                                    suffix=".txt", delete=False) as output:
        try:
            output.write("V-T Imp Dial unloaded Bluetooth check\n\n" + "\n\n".join(results) + "\n")
        except OSError:
            os.unlink(output.name)
            raise
    return output.name


def reconnect(previous):
    until = time.monotonic() + 40
    while time.monotonic() < until:
        if previous in ports():
            return previous
        if ports():
            return choose_port()
        time.sleep(1)
    raise ValueError("Reconnect the dial by USB and rerun the command. The upload completed.")


def main():
    if len(sys.argv) != 1:
        raise ValueError("Run this command without arguments.")
    print("Leave both handles resting on the trainer deck. Keep the knob plugged into the Mac.", flush=True)
    port = choose_port()
    results = []
    try:
        with Dial(port) as dial:
            version = dial.identify()
            if version >= 29:
                run_check(dial, results)
                return
        enter("Turn the trainer OFF. Press Return to install VTImpDial V1.1 on the knob for the Bluetooth check.", 180)
        installer = Path(__file__).resolve().with_name("install-on-mac.sh")
        subprocess.run(["/bin/bash", str(installer)], env={**os.environ, "IMP_DIAL_USB_PORT": port}, check=True)
        time.sleep(2)
        with Dial(reconnect(port)) as dial:
            if dial.identify() < 36:
                raise ValueError("VTImpDial V1.1 did not answer after installation. Reconnect the dial and retry.")
            run_check(dial, results)
    finally:
        if results:
            path = save(results)
            print("\n" + "\n\n".join(results))
            print(f"\nSaved to {path}", flush=True)


if __name__ == "__main__":
    def cancel(signum, frame):
        raise KeyboardInterrupt

    signal.signal(signal.SIGTERM, cancel)
    signal.signal(signal.SIGHUP, cancel)
    try:
        main()
    except KeyboardInterrupt:
        sys.exit("Bluetooth check canceled.")
    except (OSError, ValueError, subprocess.SubprocessError, termios.error) as error:
        sys.exit(f"Bluetooth check stopped: {error}")
