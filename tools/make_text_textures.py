"""
make_text_textures.py  (Phase 3, task M4)

The engine cannot draw text, so the words in the scenes are pictures with a transparent background.

Run it from anywhere:
    pip install pillow
    python tools/make_text_textures.py

It writes assets/textures/text_help.png, text_win.png and text_lose.png.
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

TEXTURES = Path(__file__).resolve().parent.parent / "assets" / "textures"


def make(name, lines):
    """lines: a list of (text, size, color). Draws them centered under each other."""
    image = Image.new("RGBA", (1024, 512), (255, 255, 255, 0))
    draw = ImageDraw.Draw(image)
    height = sum(int(size * 1.35) for _, size, _ in lines)
    y = (512 - height) // 2
    for text, size, color in lines:
        font = ImageFont.load_default(size)   # the font that comes with Pillow
        width = draw.textlength(text, font=font)
        draw.text(((1024 - width) / 2, y), text, font=font, fill=color, stroke_width=3, stroke_fill=(10, 10, 30, 255))
        y += int(size * 1.35)
    image.save(TEXTURES / name)


WHITE = (235, 235, 255, 255)
make("text_help.png", [("Collect all the crystals", 78, (200, 160, 255, 255)), ("before the time runs out!", 62, WHITE),
                       ("W A S D  walk      Shift  run", 48, WHITE), ("Mouse  look      Esc  quit", 48, WHITE)])
make("text_win.png", [("YOU WIN!", 170, (255, 215, 110, 255)), ("Press Enter to play again", 62, WHITE)])
make("text_lose.png", [("TIME IS UP", 160, (255, 110, 100, 255)), ("Press Enter to try again", 62, WHITE)])
