#!/usr/bin/env python3
"""
Generate standardized BiliCTR UI icon/badge sprite atlas (ui_atlas.png + ui_atlas.t3s)
and C header UV coordinate table (source/ui_atlas_rects.h).
Requires: Pillow (pip install Pillow)
"""
from pathlib import Path
from PIL import Image, ImageDraw

ATLAS_W = 128
ATLAS_H = 128

def main():
    root = Path(__file__).resolve().parent.parent
    gfx_dir = root / "gfx"
    src_dir = root / "source"
    gfx_dir.mkdir(exist_ok=True)
    src_dir.mkdir(exist_ok=True)

    img = Image.new("RGBA", (ATLAS_W, ATLAS_H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # 1. Pink Pill Badge (0, 0, 48, 18)
    draw.rounded_rectangle([0, 0, 47, 17], radius=6, fill=(251, 114, 153, 255))

    # 2. Blue Status Dot / Pill (48, 0, 32, 18)
    draw.rounded_rectangle([48, 0, 79, 17], radius=6, fill=(0, 161, 214, 255))

    # 3. Folder Icon (0, 24, 24, 24)
    draw.rounded_rectangle([2, 29, 21, 45], radius=3, fill=(251, 114, 153, 255))
    draw.rounded_rectangle([2, 26, 11, 32], radius=2, fill=(251, 114, 153, 255))

    # 4. Play Triangle Icon (28, 24, 24, 24)
    draw.polygon([(33, 28), (33, 44), (47, 36)], fill=(242, 243, 245, 255))

    # 5. TV Seek Thumb Frame 0 & Frame 1 (0, 56, 32, 28) & (36, 56, 32, 28)
    for idx, ox in enumerate([0, 36]):
        # Antennas
        draw.line([(ox + 10, 62), (ox + 6, 57)], fill=(251, 114, 153, 255), width=2)
        draw.line([(ox + 22, 62), (ox + 26, 57)], fill=(251, 114, 153, 255), width=2)
        # Body
        draw.rounded_rectangle([ox + 3, 62, ox + 28, 81], radius=5, fill=(251, 114, 153, 255))
        # Inner screen
        draw.rounded_rectangle([ox + 6, 65, ox + 25, 78], radius=3, fill=(24, 24, 32, 255))
        # Eyes (blink on frame 1)
        if idx == 0:
            draw.line([(ox + 10, 70), (ox + 13, 72)], fill=(251, 114, 153, 255), width=2)
            draw.line([(ox + 21, 70), (ox + 18, 72)], fill=(251, 114, 153, 255), width=2)
        else:
            draw.line([(ox + 10, 71), (ox + 13, 71)], fill=(251, 114, 153, 255), width=2)
            draw.line([(ox + 18, 71), (ox + 21, 71)], fill=(251, 114, 153, 255), width=2)

    atlas_png = gfx_dir / "ui_atlas.png"
    img.save(atlas_png)

    # tex3ds descriptor using rgba4 (maps to GPU_RGBA4)
    (gfx_dir / "ui_atlas.t3s").write_text(
        "--atlas -f rgba4 -z auto\nui_atlas.png\n",
        encoding="utf-8"
    )

    # C Header with fixed UV coordinates
    (src_dir / "ui_atlas_rects.h").write_text(
        """#ifndef UI_ATLAS_RECTS_H
#define UI_ATLAS_RECTS_H

#define UI_ATLAS_W 128.0f
#define UI_ATLAS_H 128.0f

typedef struct {
    float u0, v0, u1, v1;
    float w, h;
} UIAtlasRect;

static const UIAtlasRect UI_RECT_PINK_PILL = { 0.0f/128.0f,  0.0f/128.0f, 48.0f/128.0f, 18.0f/128.0f, 48.0f, 18.0f };
static const UIAtlasRect UI_RECT_BLUE_PILL = {48.0f/128.0f,  0.0f/128.0f, 80.0f/128.0f, 18.0f/128.0f, 32.0f, 18.0f };
static const UIAtlasRect UI_RECT_FOLDER    = { 0.0f/128.0f, 24.0f/128.0f, 24.0f/128.0f, 48.0f/128.0f, 24.0f, 24.0f };
static const UIAtlasRect UI_RECT_PLAY      = {28.0f/128.0f, 24.0f/128.0f, 52.0f/128.0f, 48.0f/128.0f, 24.0f, 24.0f };
static const UIAtlasRect UI_RECT_TV_THUMB0 = { 0.0f/128.0f, 56.0f/128.0f, 32.0f/128.0f, 84.0f/128.0f, 32.0f, 28.0f };
static const UIAtlasRect UI_RECT_TV_THUMB1 = {36.0f/128.0f, 56.0f/128.0f, 68.0f/128.0f, 84.0f/128.0f, 32.0f, 28.0f };

#endif /* UI_ATLAS_RECTS_H */
""",
        encoding="utf-8"
    )
    print(f"Generated {atlas_png}, ui_atlas.t3s, and source/ui_atlas_rects.h")

if __name__ == "__main__":
    main()
