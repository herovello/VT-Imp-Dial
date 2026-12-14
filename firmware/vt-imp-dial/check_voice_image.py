"""Check the actual Arduino-ESP32 build before starting a Trainer+ knob upload."""

from functools import reduce
import hashlib
import operator
from pathlib import Path
import re
import struct
import sys


def read_partitions(build_dir):
    tables = list(build_dir.glob("*.ino.partitions.bin"))
    if len(tables) != 1:
        raise ValueError("Expected one compiled sketch partition table. Run the installer to compile again.")
    layout = {}
    entry = struct.Struct("<HBBII16sI")
    data = tables[0].read_bytes()
    for offset in range(0, len(data) - entry.size + 1, entry.size):
        magic, kind, subtype, address, length, name, _flags = entry.unpack_from(data, offset)
        if magic != 0x50AA:  # Partition entries precede the MD5 trailer and empty space.
            break
        label = name.split(b"\0", 1)[0].decode("ascii")
        if label in layout:
            raise ValueError("The compiled partition table contains a duplicate label.")
        layout[label] = (kind, subtype, address, length)
    return layout


def validate(build_dir, properties_file):
    layout = read_partitions(build_dir)
    if layout.get("nvs") != (1, 2, 0x9000, 0x5000):
        raise ValueError("The compiled NVS location differs from RC4. Upload stopped to preserve settings and stop recovery.")
    if "model" not in layout:
        raise ValueError("The compiled partition table has no model partition.")
    kind, _, address, capacity = layout["model"]
    if kind != 1 or address < 0x10000 or address + capacity > 16 * 1024 * 1024:
        raise ValueError("Invalid ESP-SR model partition in the compiled flash layout.")

    upload_offset = None
    for line in properties_file.read_text().splitlines():
        if line.startswith("upload.extra_flags="):
            # Paths may include spaces and the pinned core may quote the path.
            flags = line.partition("=")[2].strip()
            match = re.search(r'(?:^|\s)(0[xX][0-9a-fA-F]+)\s+["\']?(.+?srmodels\.bin)["\']?(?:$|\s)', flags)
            if match and Path(match.group(2)).resolve() == (build_dir / "srmodels.bin").resolve():
                upload_offset = int(match.group(1), 16)
            break
    if upload_offset != address:
        raise ValueError("The Arduino upload recipe does not target the compiled model partition.")
    model_path = build_dir / "srmodels.bin"
    model = model_path.read_bytes()
    if not 0 < len(model) <= capacity or not re.search(rb'mn5[a-z0-9_]*_en', model):
        raise ValueError("The compiled English MultiNet5 speech model is missing or does not fit its partition.")
    print(f"Verified local English speech model ({len(model):,} bytes) and RC4 settings partition.")
    return layout


def check_app(image, capacity):
    if len(image) > capacity:
        raise ValueError(f"Application is {len(image):,} bytes. The application partition holds {capacity:,}.")
    if (len(image) < 36 or image[0] != 0xe9 or not 1 <= image[1] <= 16
            or image[12:14] != b"\x09\x00" or image[23] > 1
            or image[32:36] != b"\x32\x54\xcd\xab"):
        raise ValueError("Expected the ESP32-S3 application image for this knob.")
    pos, checksum = 24, 0xef
    for segment in range(image[1]):
        if pos + 8 > len(image):
            raise ValueError("Incomplete application segment header.")
        size = struct.unpack_from("<I", image, pos + 4)[0]
        pos += 8
        if size > len(image) - pos or (segment == 0 and size < 256):
            raise ValueError("Incomplete application segment.")
        data = image[pos:pos + size]
        checksum = reduce(operator.xor, data, checksum)
        pos += size
    footer_end = (pos + 16) & ~15
    if len(image) != footer_end + 32 * image[23] or image[footer_end - 1] != checksum:
        raise ValueError("Application length or checksum does not match its image header.")
    if image[23] and hashlib.sha256(image[:footer_end]).digest() != image[footer_end:]:
        raise ValueError("The ESP application digest does not match.")


def check_usb_build(action, build_dir, sketch):
    record = build_dir / "usb-build.sha256"
    retry_message = "Run install-on-mac.sh without --upload-only to rebuild this sketch first."
    if action == "check" and not record.is_file():
        raise ValueError(retry_message)
    layout = validate(build_dir, build_dir / "profile.properties")
    # The pinned full USB recipe writes boot_app0.bin at 0xe000 (selecting
    # app0 even when the alternate slot was active) and the app at 0x10000.
    if layout.get("otadata") != (1, 0, 0xe000, 0x2000) or layout.get("app0") != (0, 0x10, 0x10000, 0x300000):
        raise ValueError("The compiled boot-selection or app0 partition differs from the USB profile.")
    image = build_dir / (sketch.name + ".ino.bin")
    check_app(image.read_bytes(), layout["app0"][3])

    # Bind a retry to its compiled binaries, their source inputs and the resolved profile.
    sources = [p for p in sketch.iterdir() if p.is_file()
               and (p.suffix in {".ino", ".cpp", ".h", ".hpp", ".csv"} or p.name == "sketch.yaml")]
    outputs = [image, build_dir / (sketch.name + ".ino.partitions.bin"), build_dir / "srmodels.bin",
               build_dir / (sketch.name + ".ino.bootloader.bin"), build_dir / "profile.properties"]
    digest = hashlib.sha256()
    for path in sorted(sources) + outputs:
        digest.update(path.name.encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    signature = digest.hexdigest() + "\n"
    if action == "prepare":
        temporary = record.with_suffix(".tmp")
        temporary.write_text(signature)
        temporary.replace(record)
    elif record.read_text() != signature:
        raise ValueError(retry_message)


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in {"prepare", "check"}:
        sys.exit("Usage: python3 check_voice_image.py {prepare|check} BUILD_DIR")
    try:
        check_usb_build(sys.argv[1], Path(sys.argv[2]), Path(__file__).resolve().parent)
    except (OSError, ValueError) as exc:
        sys.exit(f"USB build check failed: {exc}")
