"""Sign ESP32 firmware (RSA-4096, SHA-256, PKCS#1 v1.5).
Keep this file in SmartRainRack\\update, next to the private key.
Usage:  python sign.py v4_signed.bin
"""
import re
import sys
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding

HERE = Path(__file__).resolve().parent
KEY = HERE / "update-rsa4096-private.pem"
SKETCH = Path.home() / "Downloads" / "SmartRainRack_OTA"


def public_key_from_header(path):
    """Read the key stored in public_key.h (byte array or text)."""
    text = path.read_text(errors="ignore")
    array = bytes(int(h, 16) for h in re.findall(r"0x([0-9a-fA-F]{1,2})\b", text))
    data = array if len(array) > 100 else text.replace("\\n", "\n").encode()
    begin = data.find(b"-----BEGIN")
    if begin >= 0:
        end = data.find(b"KEY-----", data.find(b"-----END")) + 8
        lines = [l.strip().strip(b'"\\ ') for l in data[begin:end].splitlines()]
        pem = b"\n".join(l for l in lines if l) + b"\n"
        return serialization.load_pem_public_key(pem)
    return serialization.load_der_public_key(array.rstrip(b"\x00"))


def main():
    if len(sys.argv) != 2:
        sys.exit("Usage: python sign.py v4_signed.bin")

    found = list(SKETCH.glob("build/**/*.ino.bin"))
    if not found:
        sys.exit("No .ino.bin found. Do Sketch > Export Compiled Binary first.")
    source = max(found, key=lambda p: p.stat().st_mtime)
    firmware = source.read_bytes()

    key = serialization.load_pem_private_key(KEY.read_bytes(), password=None)

    try:
        board_key = public_key_from_header(SKETCH / "public_key.h")
    except (OSError, ValueError):
        print("WARNING: could not read public_key.h, so the keys were not compared.")
    else:
        if board_key.public_numbers() != key.public_key().public_numbers():
            sys.exit("STOP: public_key.h does not match this private key.")
        print("Keys match.")

    signature = key.sign(firmware, padding.PKCS1v15(), hashes.SHA256())
    key.public_key().verify(signature, firmware, padding.PKCS1v15(), hashes.SHA256())

    output = HERE / sys.argv[1]
    output.write_bytes(firmware + signature.ljust(512, b"\x00"))

    version = re.search(rb"RACKFW_VERSION=(\d+);", firmware)
    print("Signed from :", source)
    print("Version     :", version.group(1).decode() if version else "NOT FOUND")
    print("Created     :", output)


main()
