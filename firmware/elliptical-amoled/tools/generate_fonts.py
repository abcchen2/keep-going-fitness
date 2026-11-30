from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src"
FONT_PATH = Path(r"C:\Windows\Fonts\NotoSansSC-VF.ttf")
OUTPUT = SOURCE / "fonts.h"

ASCII = "".join(chr(value) for value in range(32, 127))
BASE_CHARS = "正在扫描停止重新其他设备个椭圆机信号强中弱蓝牙未找到点选择连接失败已断开支援持运动里程千卡瓦阻力量级暂停继续等待数据无可用手表请重试更多优先返回下批未知模式电量开机·›…"
DIGITS = "0123456789:.%/-+?"
FONTS = [
    ("kFont20", "font20", 20, 500, False),
    ("kFont21", "font21", 21, 500, False),
    ("kFont22", "font22", 22, 400, False),
    ("kFont26", "font26", 26, 600, False),
    ("kFont30", "font30", 30, 700, True),
    ("kFont32", "font32", 32, 700, False),
    ("kFont46", "font46", 46, 700, True),
    ("kFont66", "font66", 66, 700, True),
    ("kFont128", "font128", 128, 800, True),
]


def interface_characters():
    characters = set(BASE_CHARS)
    for name in ("main.cpp", "ui.cpp", "ble.cpp"):
        path = SOURCE / name
        if path.exists():
            characters.update(char for char in path.read_text(encoding="utf-8") if ord(char) > 127)
    return "".join(sorted(characters))


def rasterize(character, font):
    left, top, right, bottom = font.getbbox(character, anchor="ls")
    width = max(0, right - left)
    height = max(0, bottom - top)
    advance = max(1, min(255, round(font.getlength(character))))
    if width == 0 or height == 0:
        return width, height, advance, left, top, b""

    image = Image.new("L", (width, height), 0)
    draw = ImageDraw.Draw(image)
    draw.text((-left, -top), character, font=font, fill=255, anchor="ls")
    packed = bytearray()
    for y in range(height):
        row = 0
        bits = 0
        for x in range(width):
            row = (row << 1) | (1 if image.getpixel((x, y)) >= 128 else 0)
            bits += 1
            if bits == 8:
                packed.append(row)
                row = 0
                bits = 0
        if bits:
            packed.append((row << (8 - bits)) & 0xFF)
    return width, height, advance, left, top, bytes(packed)


def byte_array(name, data):
    lines = [f"static const uint8_t {name}[] PROGMEM = {{"]
    for offset in range(0, len(data), 16):
        lines.append("  " + ", ".join(f"0x{value:02X}" for value in data[offset:offset + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def generate_font(declaration, name, size, weight, digits_only, characters):
    font = ImageFont.truetype(str(FONT_PATH), size)
    font.set_variation_by_axes([weight])
    selected = sorted(set(DIGITS if digits_only else ASCII + characters))
    bitmaps = bytearray()
    glyphs = []
    for character in selected:
        width, height, advance, left, top, data = rasterize(character, font)
        glyphs.append((ord(character), width, height, advance, left, top, len(bitmaps)))
        bitmaps.extend(data)
    if not bitmaps:
        bitmaps.append(0)

    output = [f"// {size}px, Noto Sans SC weight {weight}", byte_array(f"{name}_bitmaps", bitmaps)]
    output.append(f"static const FontGlyph {name}_glyphs[] = {{")
    for codepoint, width, height, advance, left, top, offset in glyphs:
        output.append(f"  {{{codepoint}, {width}, {height}, {advance}, {left}, {top}, {offset}}},")
    output.append("};")
    output.append(
        f"const EmbeddedFont {declaration} = {{{name}_glyphs, {name}_bitmaps, "
        f"sizeof({name}_glyphs) / sizeof(FontGlyph)}};"
    )
    return "\n".join(output), len(bitmaps)


def main():
    if not FONT_PATH.exists():
        raise SystemExit(f"Noto Sans SC variable font not found: {FONT_PATH}")
    characters = interface_characters()
    sections = [
        "#pragma once",
        "",
        "// Noto Sans SC glyph data: Copyright 2014-2021 Adobe, Reserved Font Name 'Source'.",
        "// SIL Open Font License 1.1; see LICENSE-NOTO.txt.",
        '#include "text.h"',
        "",
    ]
    total = 0
    for args in FONTS:
        section, size = generate_font(*args, characters)
        sections.append(section)
        sections.append("")
        total += size
    OUTPUT.write_text("\n".join(sections), encoding="utf-8")
    print(f"Generated {OUTPUT} with {total} bitmap bytes and {len(characters)} interface characters")


if __name__ == "__main__":
    main()
