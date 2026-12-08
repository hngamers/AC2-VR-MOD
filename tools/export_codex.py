"""Export the website guide as three uncompressed RGB book textures. Requires Pillow."""
import argparse
from pathlib import Path
from PIL import Image

ASSETS = Path(__file__).resolve().parents[1] / "assets" / "quest"
PAGES = ("first", "third", "gestures")


def export(destination: Path):
    destination.mkdir(parents=True, exist_ok=True)
    for index, name in enumerate(PAGES, start=12):
        with Image.open(ASSETS / (name + ".png")) as image:
            if image.size != (1440, 880):
                raise ValueError(f"Unexpected Codex dimensions for {name}")
            rgb = image.convert("RGB")
        target = destination / f"page{index}.bmp"
        with target.open("xb") as stream:
            rgb.save(stream, format="BMP")
        with Image.open(target) as saved:
            if saved.mode != "RGB" or saved.size != rgb.size or saved.tobytes() != rgb.tobytes():
                raise ValueError(f"Texture did not round-trip: {target}")
        print(target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="New staging directory")
    export(parser.parse_args().destination)
