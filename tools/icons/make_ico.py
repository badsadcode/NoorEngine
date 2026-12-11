"""Packs Sparky's app icons (art/icons/app/png/<size>/<id>@<size>.png) into Windows .ico files.

    python tools/icons/make_ico.py

Writes art/icons/app/<id>.ico for the editor, the player (built games' icon) and project files. Each .ico holds every
size Sparky drew (16 to 256 px) as PNG images, which Windows has read since Vista. Run it again when the art changes.
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[2]
APP = ROOT / "art" / "icons" / "app"
SIZES = [16, 24, 32, 48, 64, 128, 256]
ICONS = ["app-editor", "app-player", "file-project"]


def make(name: str) -> pathlib.Path:
    images = []
    for size in SIZES:
        png = (APP / "png" / str(size) / f"{name}@{size}.png").read_bytes()
        assert png[:8] == b"\x89PNG\r\n\x1a\n", f"{name}@{size}: not a PNG"
        width, height = struct.unpack(">II", png[16:24])
        assert (width, height) == (size, size), f"{name}@{size}: {width} x {height}"
        images.append((size, png))
    header = struct.pack("<HHH", 0, 1, len(images))  # reserved, type 1 (icon), count
    offset = len(header) + 16 * len(images)
    entries, data = b"", b""
    for size, png in images:
        side = 0 if size >= 256 else size  # 0 means 256 in an icon directory
        entries += struct.pack("<BBBBHHII", side, side, 0, 0, 1, 32, len(png), offset + len(data))
        data += png
    out = APP / f"{name}.ico"
    out.write_bytes(header + entries + data)
    return out


if __name__ == "__main__":
    for icon in ICONS:
        path = make(icon)
        print(f"{path.relative_to(ROOT)}: {path.stat().st_size} bytes, {len(SIZES)} sizes")
