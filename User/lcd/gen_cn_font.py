# -*- coding: utf-8 -*-
"""Generate 24x24 monochrome Chinese dot-matrix font (row-major, MSB first)."""
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = "C:/Windows/Fonts/simhei.ttf"
FONT_SIZE = 22
W = H = 24
BYTES_PER_LINE = W // 8  # 3
CHARS = ["姓", "名", "：", "温", "博", "承"]

font = ImageFont.truetype(FONT_PATH, FONT_SIZE)


def char_to_bytes(ch):
    img = Image.new("L", (W, H), 0)
    draw = ImageDraw.Draw(img)
    # Center the glyph in the 24x24 box using its bounding box.
    bbox = draw.textbbox((0, 0), ch, font=font)
    gw = bbox[2] - bbox[0]
    gh = bbox[3] - bbox[1]
    ox = (W - gw) // 2 - bbox[0]
    oy = (H - gh) // 2 - bbox[1]
    draw.text((ox, oy), ch, font=font, fill=255)
    px = img.load()

    out = []
    for y in range(H):
        for b in range(BYTES_PER_LINE):
            byte = 0
            for bit in range(8):
                x = b * 8 + bit
                if px[x, y] >= 128:
                    byte |= 0x80 >> bit  # MSB = leftmost pixel
            out.append(byte)
    return out, img


def main():
    lines = []
    print("/* 24x24 Chinese dot-matrix, row-major, MSB first, 1=foreground */")
    for ch in CHARS:
        data, img = char_to_bytes(ch)
        lines.append("    {")
        for i in range(0, len(data), 12):
            chunk = ", ".join("0x%02X" % v for v in data[i:i + 12])
            lines.append("        " + chunk + ",")
        lines.append("    },")  # per-char array
        # ASCII art preview for sanity check
        print("---- %s ----" % ch)
        for y in range(H):
            row = ""
            for b in range(BYTES_PER_LINE):
                byte = data[y * BYTES_PER_LINE + b]
                for bit in range(8):
                    row += "#" if (byte & (0x80 >> bit)) else "."
            print(row)

    c_src = (
        '#include "cn_font.h"\n\n'
        '/* 24x24 font: index 0=Xing 1=Ming 2=colon 3=Wen 4=Bo 5=Cheng */\n'
        'const uint8_t CN_Name_Table[6][CN_FONT_SIZE] = {\n'
        + "\n".join(lines) + "\n};\n"
    )
    with open("D:/sssss/Demo_Code/User/lcd/cn_font.c", "w", encoding="ascii") as f:
        f.write(c_src)
    print("\nGenerated cn_font.c (%d bytes)" % len(c_src))


if __name__ == "__main__":
    main()
