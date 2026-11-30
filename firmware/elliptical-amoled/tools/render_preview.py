from pathlib import Path
import math

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "preview"
FONT_PATH = r"C:\Windows\Fonts\NotoSansSC-VF.ttf"
BLACK = "#000000"
WHITE = "#FFFFFF"
LIME = "#CCFF33"
LIME_DIM = "#8FB324"
LIGHT_GRAY = "#B4BAC2"
MID_GRAY = "#9AA0A8"
CARD = "#181A1D"
BUTTON = "#1D2024"
TRACK = "#1C1F18"
RING_OFF = "#2A2E24"
OUTLINE = "#4A4D52"
DISABLED = "#35383B"


def font(size, weight):
    result = ImageFont.truetype(FONT_PATH, size)
    result.set_variation_by_axes([weight])
    return result


F20 = font(20, 500)
F21 = font(21, 500)
F22 = font(22, 400)
F26 = font(26, 600)
F30 = font(30, 700)
F32 = font(32, 700)
F46 = font(46, 700)
F66 = font(66, 700)
F128 = font(128, 800)


def metrics(text, face):
    left, top, right, bottom = face.getbbox(text, anchor="ls")
    return round(face.getlength(text)), top, bottom


def text_top(draw, x, top, text, face, fill):
    _, ink_top, _ = metrics(text, face)
    draw.text((x, top - ink_top), text, font=face, fill=fill, anchor="ls")


def text_center(draw, center, top, text, face, fill):
    width, _, _ = metrics(text, face)
    text_top(draw, center - width // 2, top, text, face, fill)


def fit_text(text, face, max_width):
    if metrics(text, face)[0] <= max_width:
        return text
    result = ""
    for char in text:
        if metrics(result + char + "..", face)[0] > max_width:
            break
        result += char
    return result + ".."


def arc(draw, start, end, outer, inner, color):
    sweep = end - start
    start = start % 360
    end = start + sweep

    def point(angle, radius):
        radians = math.radians(angle)
        return (round(233 + math.cos(radians) * radius),
                round(233 + math.sin(radians) * radius))

    angle = start
    while angle < end:
        next_angle = min(end, angle + 2)
        draw.polygon((point(angle, outer), point(next_angle, outer),
                      point(next_angle, inner), point(angle, inner)), fill=color)
        angle = next_angle


def bluetooth(draw, x, y, color):
    middle = x + 13
    draw.line((middle, y, middle, y + 32), fill=color, width=2)
    draw.line((middle, y, x + 24, y + 8, x + 4, y + 25), fill=color, width=2)
    draw.line((middle, y + 32, x + 24, y + 24, x + 4, y + 7), fill=color, width=2)


def scan_title(draw, title):
    width = metrics(title, F32)[0]
    start = 233 - (26 + 12 + width) // 2
    bluetooth(draw, start, 46, LIME)
    text_top(draw, start + 38, 50, title, F32, LIME)


def signal(draw, x, baseline, bars, active, inactive):
    for index, height in enumerate((12, 20, 28)):
        draw.rounded_rectangle((x + index * 11, baseline - height, x + index * 11 + 7, baseline),
                               radius=2, fill=active if index < bars else inactive)


def device_card(draw, y, name, subtitle, bars, recommended):
    background = LIME if recommended else CARD
    primary = BLACK if recommended else WHITE
    secondary = BLACK if recommended else LIGHT_GRAY
    draw.rounded_rectangle((48, y, 418, y + 90), radius=30, fill=background)
    text_top(draw, 72, y + 13, fit_text(name, F32, 270), F32, primary)
    text_top(draw, 72, y + 55, subtitle, F20, secondary)
    signal(draw, 366, y + 62, bars, BLACK if recommended else LIME,
           LIME_DIM if recommended else DISABLED)


def pill(draw, text, stop=False):
    draw.rounded_rectangle((133, 360, 333, 428), radius=34, outline=OUTLINE, width=2)
    width, top, bottom = metrics(text, F26)
    start = 233 - (22 + 12 + width) // 2
    if stop:
        draw.rounded_rectangle((start + 3, 384, start + 23, 404), radius=3, fill=WHITE)
    else:
        arc_box = (start + 3, 384, start + 23, 404)
        draw.arc(arc_box, 35, 320, fill=WHITE, width=3)
    text_top(draw, start + 34, 360 + (68 - (bottom - top)) // 2, text, F26, WHITE)


def render_scan():
    image = Image.new("RGB", (466, 466), BLACK)
    draw = ImageDraw.Draw(image)
    arc(draw, 0, 360, 230, 224, TRACK)
    arc(draw, 240, 300, 230, 224, LIME)
    scan_title(draw, "正在扫描")
    device_card(draw, 100, "Mobee-Elliptical", "椭圆机 · 信号强", 3, True)
    device_card(draw, 200, "Mobee-XXXX", "椭圆机 · 信号中", 2, False)
    text_center(draw, 233, 313, "其他设备 1 个 ›", F22, MID_GRAY)
    pill(draw, "停止扫描", stop=True)
    return image


def value_unit(draw, center, top, value, unit, value_font):
    value_width, value_top, _ = metrics(value, value_font)
    unit_width, _, _ = metrics(unit, F20)
    start = center - (value_width + 8 + unit_width) // 2
    baseline = top - value_top
    draw.text((start, baseline), value, font=value_font, fill=WHITE, anchor="ls")
    draw.text((start + value_width + 8, baseline), unit, font=F20, fill=MID_GRAY, anchor="ls")


def bottom_value(draw, center, value):
    if metrics(value, F30)[0] <= 82:
        text_center(draw, center, 366, value, F30, WHITE)
    else:
        text_center(draw, center, 372, value, F20, WHITE)


def render_workout(extreme=False):
    image = Image.new("RGB", (466, 466), BLACK)
    draw = ImageDraw.Draw(image)
    segments = 25
    step = 270 / segments
    gap = min(1.3, step * .22)
    for index in range(segments):
        start = 135 + index * step + gap / 2
        arc(draw, start, start + step - gap, 230, 218, LIME if index < (25 if extreme else 8) else RING_OFF)

    status = "运动中"
    battery = "86%"
    total = 12 + 8 + metrics(status, F21)[0] + 28 + metrics(battery, F21)[0]
    x = 233 - total // 2
    draw.ellipse((x, 42, x + 12, 54), fill=LIME)
    text_top(draw, x + 20, 37, status, F21, LIGHT_GRAY)
    text_top(draw, x + 20 + metrics(status, F21)[0] + 28, 37, battery, F21, LIGHT_GRAY)
    text_center(draw, 233, 70, "01:23:45" if extreme else "24:36", F66, WHITE)

    draw.ellipse((34, 169, 130, 265), fill=BUTTON)
    draw.rounded_rectangle((64, 215, 100, 219), radius=2, fill=WHITE)
    draw.ellipse((336, 169, 432, 265), fill=LIME)
    draw.rounded_rectangle((366, 215, 402, 219), radius=2, fill=BLACK)
    draw.rounded_rectangle((382, 199, 386, 235), radius=2, fill=BLACK)
    text_center(draw, 233, 146, "25" if extreme else "8", F128, LIME)
    text_center(draw, 233, 270, "阻力 / 25", F22, LIGHT_GRAY)
    value_unit(draw, 143, 302, "200" if extreme else "62", "RPM", F46)
    value_unit(draw, 323, 302, "40.0" if extreme else "9.4", "km/h", F46)
    draw.line((233, 303, 233, 352), fill=OUTLINE)
    values = ("16777", "65534", "2000") if extreme else ("3.85", "128", "96")
    for center, value, unit in zip((151, 233, 315), values, ("公里", "千卡", "瓦")):
        bottom_value(draw, center, value)
        text_center(draw, center, 405, unit, F20, MID_GRAY)
    return image


def main():
    OUT.mkdir(exist_ok=True)
    render_scan().save(OUT / "scan.png")
    render_workout().save(OUT / "workout.png")
    render_workout(extreme=True).save(OUT / "workout-extreme.png")
    print(f"Rendered previews in {OUT}")


if __name__ == "__main__":
    main()
