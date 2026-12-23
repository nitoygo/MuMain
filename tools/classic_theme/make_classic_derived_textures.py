"""Builds the classic theme's derived textures from the original 0.97 ones.

Where 0.97 tiles or stretches a texture over a box of known size, the
theme ships the result instead, drawn unscaled:

  Nis_vframe_tall.jpg   nis_vframe (5x40) stacked 12 times: the chat window's sides.
  Message_box2_268.jpg  Message_box2 (213x5) stretched to 268: the chat window's top edge.
  Message_box1_60x5.jpg Message_box1 (213x40) stretched to 60 and stacked 5 times: the Season 2
                        Chaos Goblin menu's stone (213x300).
  Message_box1_40x7.jpg Message_box1 (213x40) stacked 7 times, unscaled: the Season 2 trainer's
                        and Lahap's stones (213x200, 213x240 and 213x280, cut from it).
  Message_box1_440x300.jpg  Message_box1 widened to 440 for the settings window: its 5-texel sides
                        kept at their width, the stone between them stretched in proportion, in
                        rows down to 300.
  Message_box2_440.jpg  Message_box2 widened to 440 the same way: the settings window's edges.
  s1/DuelWindow_add.png Season 1's duel crest (a JPEG on black), which Season 1 drew additively:
                        as a PNG whose alpha is each texel's brightest channel and colour that
                        channel scaled back up, so plain alpha blending lands close to the
                        additive draw and the black square disappears.
  Progress_add.png      0.97's progress fill (an orange line on black), which Season 1's message
                        box drew additively over Progress_back: the same treatment.

Usage: python tools/classic_theme/make_classic_derived_textures.py
"""
import pathlib

from PIL import Image

TEXTURES = pathlib.Path(__file__).resolve().parents[2] / "src/bin/Data/Interface/Classic"


def read_jpg(name):
    return Image.open(TEXTURES / name).convert("RGB")


def write_jpg(name, image):
    image.save(TEXTURES / name, "JPEG", quality=95, subsampling=0)
    print(f"{name}: {image.width}x{image.height}")


def write_png(name, image):
    image.save(TEXTURES / name, "PNG")
    print(f"{name}: {image.width}x{image.height}")


def additive_to_alpha(image):
    out = Image.new("RGBA", image.size)
    for y in range(image.height):
        for x in range(image.width):
            r, g, b = image.getpixel((x, y))
            a = max(r, g, b)
            if a == 0:
                out.putpixel((x, y), (0, 0, 0, 0))
            else:
                out.putpixel((x, y), (min(255, r * 255 // a), min(255, g * 255 // a), min(255, b * 255 // a), a))
    return out


def widen_box_part(part, width, height):
    """Widens a 0.97 box part (213 wide, 5-texel sides) to width without widening its sides: the
    sides keep their width and the middle stretches, both scaled in height by the middle's factor,
    and the result stacked in rows down to height."""
    side = 5
    middle = part.crop((side, 0, part.width - side, part.height))
    row_height = round(part.height * (width - 2 * side) / middle.width)
    row = Image.new("RGB", (width, row_height))
    row.paste(part.crop((0, 0, side, part.height)).resize((side, row_height), Image.BILINEAR), (0, 0))
    row.paste(middle.resize((width - 2 * side, row_height), Image.BILINEAR), (side, 0))
    row.paste(part.crop((part.width - side, 0, part.width, part.height)).resize((side, row_height), Image.BILINEAR),
              (width - side, 0))
    if height == part.height:
        return row.resize((width, height), Image.BILINEAR)
    out = Image.new("RGB", (width, height))
    for y in range(0, height, row_height):
        out.paste(row, (0, y))
    return out


def main():
    side = read_jpg("Nis_vframe.jpg")
    tall = Image.new("RGB", (side.width, side.height * 12))
    for i in range(12):
        tall.paste(side, (0, i * side.height))
    write_jpg("Nis_vframe_tall.jpg", tall)

    top = read_jpg("Message_box2.jpg")
    write_jpg("Message_box2_268.jpg", top.resize((268, top.height), Image.BILINEAR))

    stone = read_jpg("Message_box1.jpg")
    strip = stone.resize((stone.width, 60), Image.BILINEAR)
    stack = Image.new("RGB", (strip.width, strip.height * 5))
    for i in range(5):
        stack.paste(strip, (0, i * strip.height))
    write_jpg("Message_box1_60x5.jpg", stack)

    rows = Image.new("RGB", (stone.width, stone.height * 7))
    for i in range(7):
        rows.paste(stone, (0, i * stone.height))
    write_jpg("Message_box1_40x7.jpg", rows)

    write_jpg("Message_box1_440x300.jpg", widen_box_part(stone, 440, 300))
    edge = read_jpg("Message_box2.jpg")
    write_jpg("Message_box2_440.jpg", widen_box_part(edge, 440, edge.height))

    crest = read_jpg("s1/DuelWindow.jpg")
    write_png("s1/DuelWindow_add.png", additive_to_alpha(crest))

    fill = read_jpg("Progress.jpg")
    write_png("Progress_add.png", additive_to_alpha(fill))


if __name__ == "__main__":
    main()
