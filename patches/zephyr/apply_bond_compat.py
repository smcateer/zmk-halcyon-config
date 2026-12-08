#!/usr/bin/env python3
"""Apply the pinned Zephyr bond ABI compatibility source replacement."""
import hashlib
import pathlib
import sys

target = pathlib.Path(sys.argv[1]) / "subsys/bluetooth/host/keys.c"
replacement = pathlib.Path(__file__).with_name("keys_compat.c").read_bytes()
data = target.read_bytes()
if data == replacement:
    print("Kyria bond compatibility already applied")
    sys.exit(0)
blob = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
if blob != "6740d43b1cd084f0069772485eef4e0159923f95":
    raise SystemExit(f"Unexpected Zephyr keys.c Git blob {blob}; refusing to patch")
target.write_bytes(replacement)
print("Kyria bond compatibility applied to pinned Zephyr keys.c")
