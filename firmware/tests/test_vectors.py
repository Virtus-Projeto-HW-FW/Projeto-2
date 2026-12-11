import binascii
import csv
import sys

with open(sys.argv[1], newline="", encoding="ascii") as source:
    rows = list(csv.DictReader(source))

assert len(rows) == 13
for row in rows:
    frame = bytes.fromhex(row["hex"])
    assert len(frame) == 38, row["name"]
    length = frame[3]
    if frame[0] != 0xA5 or length > 32:
        result = "bad_length"
    elif binascii.crc_hqx(frame[1 : 4 + length], 0xFFFF) != int.from_bytes(
        frame[4 + length : 6 + length], "big"
    ):
        result = "bad_crc"
    elif any(frame[6 + length :]):
        result = "bad_length"
    else:
        result = "ok"
    assert result == row["status"], row["name"]

print(f"Validated {len(rows)} vectors")
