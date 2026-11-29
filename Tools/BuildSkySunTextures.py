import argparse
import struct
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
from PIL import Image

SOURCE = "sky_9F8FE782CAEFCBB0_256x256.dds"

def fingerprint(data, width, height, fmt):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    value = ((value ^ ((width << 32) | height)) * 1099511628211) & 0xffffffffffffffff
    return value ^ fmt

def build(capture, destination):
    with ZipFile(capture) as archive:
        raw = archive.read(SOURCE)
    image = Image.open(BytesIO(raw)).convert("RGBA")
    assert image.size == (256, 256)
    assert fingerprint(raw[128:], 256, 256, 21) == 0x9f8fe782caefcbb0
    alpha = image.getchannel("A")
    small = alpha.resize((51, 51), Image.Resampling.LANCZOS)
    night_alpha = Image.new("L", image.size, 0)
    night_alpha.paste(small, ((256-51)//2, (256-51)//2))
    night = Image.composite(Image.new("RGBA", image.size, (255, 255, 255, 255)), image, night_alpha)
    night.putalpha(night_alpha)
    destination.mkdir(parents=True, exist_ok=True)
    (destination / "Sun_Day.dds").write_bytes(raw)
    (destination / "Sun_Night.dds").write_bytes(raw[:128] + night.tobytes("raw", "BGRA"))

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("capture", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    build(args.capture, args.destination)
