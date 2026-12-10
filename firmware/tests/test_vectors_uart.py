import binascii
import csv
import sys

with open(sys.argv[1], newline="", encoding="ascii") as source:
    rows = list(csv.DictReader(source))

assert len(rows) == 12
for row in rows:
    frame = bytes.fromhex(row["hex"])
    length = frame[3] if len(frame) >= 4 else None
    if len(frame) < 4 or frame[0] != 0xA5 or length > 32 or len(frame) != 6 + length:
        result = "bad_length"
    elif binascii.crc_hqx(frame[1 : 4 + length], 0xFFFF) != int.from_bytes(
        frame[4 + length : 6 + length], "big"
    ):
        result = "bad_crc"
    else:
        result = "ok"
    assert result == row["status"], row["name"]

print(f"Validated {len(rows)} UART vectors")
