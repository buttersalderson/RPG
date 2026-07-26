"""Normalize generated 4x4 outfit sheets to the runtime's exact frame grid.

The image generator can leave the sixteen poses on an approximately even grid
rather than at exact 256px boundaries.  The game samples strict 256x256 cells,
so even a small accumulated offset makes later animation frames slide or clip.
This tool extracts every pose, gives it a stable head/baseline anchor, and writes
it back onto a pixel-perfect 1024x1024 sheet.
"""

from __future__ import annotations

import argparse
from pathlib import Path
from statistics import median

from PIL import Image


FRAME_SIZE = 256
SHEET_SIZE = FRAME_SIZE * 4
VISIBLE_ALPHA = 48
TARGET_HEIGHT = 220
TARGET_HEAD_X = FRAME_SIZE // 2
TARGET_BASELINE_Y = 238

GENERATED_SHEETS = (
    "male_forest_patuka.png",
    "male_himal_blue.png",
    "male_festival_red.png",
    "female_marigold_daura.png",
    "female_forest_patuka.png",
    "female_himal_blue.png",
)


def active_runs(image: Image.Image, axis: str) -> list[tuple[int, int]]:
    """Find the four occupied sprite bands along one sheet axis."""
    alpha = image.getchannel("A")
    width, height = image.size
    counts: list[int] = []
    if axis == "x":
        for x in range(width):
            counts.append(sum(alpha.getpixel((x, y)) >= VISIBLE_ALPHA for y in range(height)))
    else:
        for y in range(height):
            counts.append(sum(alpha.getpixel((x, y)) >= VISIBLE_ALPHA for x in range(width)))

    occupied = [count >= 8 for count in counts]
    runs: list[tuple[int, int]] = []
    start: int | None = None
    for index, visible in enumerate(occupied + [False]):
        if visible and start is None:
            start = index
        elif not visible and start is not None:
            runs.append((start, index))
            start = None

    if len(runs) != 4:
        raise ValueError(f"expected four occupied {axis}-bands, found {runs}")
    return runs


def band_boundaries(runs: list[tuple[int, int]]) -> list[int]:
    return [0] + [(runs[i][1] + runs[i + 1][0]) // 2 for i in range(3)] + [SHEET_SIZE]


def harden_alpha(image: Image.Image) -> Image.Image:
    """Make pixel-art edges opaque/transparent and remove hidden key-color RGB."""
    rgba = image.convert("RGBA")
    mask = rgba.getchannel("A").point(lambda alpha: 255 if alpha >= 72 else 0)
    rgba.putalpha(mask)
    clean = Image.new("RGBA", rgba.size, (0, 0, 0, 0))
    clean.paste(rgba, mask=mask)
    return clean


def visible_bbox(image: Image.Image) -> tuple[int, int, int, int]:
    bbox = image.getchannel("A").getbbox()
    if bbox is None:
        raise ValueError("empty animation frame")
    return bbox


def head_center_x(image: Image.Image) -> float:
    """Use the upper body as the anchor so walking feet do not cause side sway."""
    left, top, right, bottom = visible_bbox(image)
    head_bottom = top + max(1, round((bottom - top) * 0.34))
    head = image.getchannel("A").crop((left, top, right, head_bottom)).getbbox()
    if head is None:
        return (left + right) / 2.0
    return left + (head[0] + head[2]) / 2.0


def paste_clipped(destination: Image.Image, sprite: Image.Image, x: int, y: int) -> None:
    src_left = max(0, -x)
    src_top = max(0, -y)
    src_right = min(sprite.width, destination.width - x)
    src_bottom = min(sprite.height, destination.height - y)
    if src_right <= src_left or src_bottom <= src_top:
        raise ValueError("normalized sprite lies outside its frame")
    clipped = sprite.crop((src_left, src_top, src_right, src_bottom))
    destination.alpha_composite(clipped, (max(0, x), max(0, y)))


def normalize_sheet(path: Path) -> None:
    source = Image.open(path).convert("RGBA")
    if source.size != (SHEET_SIZE, SHEET_SIZE):
        raise ValueError(f"{path.name}: expected 1024x1024, got {source.size}")

    x_bounds = band_boundaries(active_runs(source, "x"))
    y_bounds = band_boundaries(active_runs(source, "y"))
    frames: list[Image.Image] = []
    heights: list[int] = []
    for row in range(4):
        for column in range(4):
            region = source.crop((x_bounds[column], y_bounds[row],
                                  x_bounds[column + 1], y_bounds[row + 1]))
            region = harden_alpha(region)
            box = visible_bbox(region)
            frame = region.crop(box)
            frames.append(frame)
            heights.append(frame.height)

    # One scale for the whole sheet prevents animation frames from "breathing".
    scale = TARGET_HEIGHT / float(median(heights))
    scale = min(1.12, max(0.90, scale))
    output = Image.new("RGBA", source.size, (0, 0, 0, 0))

    for index, frame in enumerate(frames):
        if abs(scale - 1.0) > 0.005:
            frame = frame.resize((max(1, round(frame.width * scale)),
                                  max(1, round(frame.height * scale))),
                                 Image.Resampling.NEAREST)
        frame = harden_alpha(frame)
        left, top, right, bottom = visible_bbox(frame)
        anchor_x = head_center_x(frame)
        x = round(TARGET_HEAD_X - anchor_x)
        y = TARGET_BASELINE_Y - bottom

        cell = Image.new("RGBA", (FRAME_SIZE, FRAME_SIZE), (0, 0, 0, 0))
        paste_clipped(cell, frame, x, y)
        row, column = divmod(index, 4)
        output.alpha_composite(cell, (column * FRAME_SIZE, row * FRAME_SIZE))

    output.save(path, optimize=True)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--assets-root", type=Path,
                        default=Path(__file__).resolve().parents[1] / "assets")
    args = parser.parse_args()
    outfit_dir = args.assets_root / "characters" / "outfits"
    for filename in GENERATED_SHEETS:
        path = outfit_dir / filename
        normalize_sheet(path)
        print(f"normalized {path}")


if __name__ == "__main__":
    main()
