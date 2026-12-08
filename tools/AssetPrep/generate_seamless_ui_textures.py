from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageStat


ROOT = Path(__file__).resolve().parents[2]
ASSET_DIR = ROOT / "app" / "assets" / "ui"
CROP = 32
BLUR_RADIUS = 56
CROSS_FADE = 96
DETAIL_CONTRAST = 1.8


def crossfade_mask(size: tuple[int, int], vertical: bool) -> Image.Image:
    width, height = size
    axis_length = width if vertical else height
    centre = axis_length // 2
    start = centre - CROSS_FADE // 2
    end = centre + CROSS_FADE // 2
    mask = Image.new("L", size, 0)
    draw = ImageDraw.Draw(mask)

    for position in range(start, end + 1):
        if position <= centre:
            amount = (position - start) / max(1, centre - start)
        else:
            amount = (end - position) / max(1, end - centre)
        amount = max(0.0, min(1.0, amount))
        amount = amount * amount * (3.0 - 2.0 * amount)
        shade = round(amount * 255)
        if vertical:
            draw.line((position, 0, position, height), fill=shade)
        else:
            draw.line((0, position, width, position), fill=shade)

    return mask


def make_seamless(source_path: Path, destination_path: Path) -> None:
    with Image.open(source_path) as source:
        image = source.convert("RGB")

    width, height = image.size
    image = image.crop((CROP, CROP, width - CROP, height - CROP))
    average = tuple(round(value) for value in ImageStat.Stat(image).mean)
    low_frequency = image.filter(ImageFilter.GaussianBlur(BLUR_RADIUS))
    detail = ImageChops.subtract(image, low_frequency, offset=128)
    detail = ImageEnhance.Contrast(detail).enhance(DETAIL_CONTRAST)
    image = ImageChops.add(
        detail, Image.new("RGB", image.size, average), offset=-128
    )

    shifted = ImageChops.offset(image, image.width // 2, image.height // 2)
    image = Image.composite(image, shifted, crossfade_mask(image.size, vertical=True))
    shifted_y = ImageChops.offset(image, 0, image.height // 2)
    image = Image.composite(image, shifted_y, crossfade_mask(image.size, vertical=False))

    destination_path.parent.mkdir(parents=True, exist_ok=True)
    image.save(destination_path, format="PNG", optimize=True)
    print(f"{destination_path.relative_to(ROOT)}: {image.width}x{image.height}")


if __name__ == "__main__":
    make_seamless(
        ASSET_DIR / "panel_dark_2.jpg",
        ASSET_DIR / "panel_dark_seamless.png",
    )
    make_seamless(
        ASSET_DIR / "section_graphite.jpg",
        ASSET_DIR / "section_graphite_seamless.png",
    )
