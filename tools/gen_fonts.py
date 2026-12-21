#!/usr/bin/env python3
"""Erzeugt components/idotmatrix/fonts.h – Bitmap-Schriften fuer die iDotMatrix-Komponente.

Jede Schrift besteht aus 95 Glyphen (ASCII 0x20..0x7E) zu je 16 Zeilen a 8 Pixel
(Bit 0 = linkes Pixel) – passend zur 8x16-Zelle des Textprotokolls.

Quellen (alle freie Lizenzen, siehe licenses/):
  * Standard / Fett: dhepper/font8x8 (Public Domain, font8x8_basic.h);
    "Fett" ist daraus synthetisch verstaerkt (jede Zeile um ein Pixel nach rechts).
  * Arcade: Press Start 2P (SIL Open Font License 1.1), 8x8-Raster, Zeilen verdoppelt.
  * Schmal: Silkscreen (SIL Open Font License 1.1), 8x8-Raster, Zeilen verdoppelt.
  * Tiny5: Tiny5 (SIL Open Font License 1.1, variable Font, Standardinstanz), 8px-Raster,
    Zeilen verdoppelt.

Aufruf:  python3 tools/gen_fonts.py            (laedt Quellen bei Bedarf nach .cache/fonts/)
"""
from __future__ import annotations

import re
import sys
import urllib.request
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "components" / "idotmatrix" / "fonts.h"
CACHE = ROOT / ".cache" / "fonts"

URLS = {
    "font8x8_basic.h": "https://raw.githubusercontent.com/dhepper/font8x8/master/font8x8_basic.h",
    "PressStart2P-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/pressstart2p/PressStart2P-Regular.ttf",
    "Silkscreen-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/silkscreen/Silkscreen-Regular.ttf",
    "Tiny5.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/tiny5/Tiny5%5BBLED%2CJITT%2CROND%2Cwdth%2Cwght%5D.ttf",
}

FIRST, LAST = 0x20, 0x7E


def source(name: str) -> Path:
    path = CACHE / name
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        print(f"lade {name} ...", file=sys.stderr)
        with urllib.request.urlopen(URLS[name], timeout=60) as resp:
            path.write_bytes(resp.read())
    return path


def double_rows(rows8: list[int]) -> list[int]:
    """8 Zeilen a 8 Pixel -> 16 Zeilen (jede Zeile verdoppelt)."""
    out: list[int] = []
    for row in rows8:
        out.append(row & 0xFF)
        out.append(row & 0xFF)
    return out


def font8x8_glyphs(name: str, bold: bool = False) -> list[list[int]]:
    text = source(name).read_text()
    start = text.index("[128][8]")
    block = text[start : text.index("};", start)]
    values = [int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]{2}", block)]
    if len(values) != 128 * 8:
        raise SystemExit(f"{name}: unerwartete Anzahl Werte ({len(values)})")
    glyphs: list[list[int]] = []
    for code in range(FIRST, LAST + 1):
        rows = values[code * 8 : code * 8 + 8]
        if bold:
            rows = [((r << 1) | r) & 0xFF for r in rows]
        glyphs.append(double_rows(rows))
    return glyphs


def ttf_glyphs(name: str, size: int = 8) -> list[list[int]]:
    """TTF im 8x8-Raster rastern (ohne Glaettung, Schwelle 50 %), Zeilen verdoppeln."""
    path = source(name)
    font = ImageFont.truetype(str(path), size)

    # Gemeinsame Grundlinie: alle Glyphen zusammen nach oben schieben. Wenn die
    # Gesamthoehe 8 Zeilen uebersteigt (z. B. Silkscreen: Akzente/Unterlaengen),
    # unten buendig ausrichten – dann fallen seltene Oberlaengen weg statt
    # Unterstrich, Komma und Q-Schwanz.
    boxes: list[tuple[int, int, int, int] | None] = []
    for code in range(FIRST, LAST + 1):
        im = Image.new("L", (24, 24), 0)
        ImageDraw.Draw(im).text((8, 8), chr(code), font=font, fill=255)
        boxes.append(im.getbbox())
    visible = [b for b in boxes if b]
    min_top = min(b[1] for b in visible)
    max_bottom = max(b[3] for b in visible)
    shift = max(min_top, max_bottom - 8)

    glyphs: list[list[int]] = []
    clipped: list[str] = []
    for code in range(FIRST, LAST + 1):
        im = Image.new("L", (24, 24), 0)
        ImageDraw.Draw(im).text((8, 8), chr(code), font=font, fill=255)
        bbox = boxes[code - FIRST]
        rows = [0] * 8
        if bbox:
            x0, y0, x1, y1 = bbox
            width = x1 - x0
            if width > 8:
                raise SystemExit(f"{name}: Glyph {chr(code)!r} ist {width} Pixel breit")
            crop = im.crop(bbox).point(lambda a: 255 if a >= 128 else 0)
            # horizontal zentrieren, vertikal auf gemeinsame Oberkante
            dx = (8 - width) // 2
            dy = y0 - shift
            pixels = crop.load()
            for y in range(y1 - y0):
                target = dy + y
                if not 0 <= target < 8:
                    clipped.append(f"{chr(code)!r} (Zeile {target})")
                    continue
                row = 0
                for x in range(width):
                    if pixels[x, y]:
                        row |= 1 << (dx + x)
                rows[target] = row
        glyphs.append(double_rows(rows))
    if clipped:
        print(f"Hinweis: {name}: {len(clipped)} Zeile(n) beschnitten: {' '.join(clipped[:8])}", file=sys.stderr)
    return glyphs


def emit(name: str, comment: str, glyphs: list[list[int]]) -> str:
    lines = [f"// {comment}", f"static const uint8_t {name}[][16] = {{"]
    for i, g in enumerate(glyphs):
        code = FIRST + i
        label = chr(code) if code != 0x5C else "backslash"
        label = label.replace("*/", "* /")
        body = ",".join(f"0x{b:02X}" for b in g)
        lines.append(f"    {{{body}}},  // 0x{code:02X} '{label}'")
    lines.append("};")
    return "\n".join(lines)


def main() -> None:
    fonts = [
        ("FONT_STANDARD", "Standard: dhepper/font8x8 font8x8_basic (Public Domain), Zeilen verdoppelt",
         font8x8_glyphs("font8x8_basic.h")),
        ("FONT_BOLD", "Fett: aus Standard synthetisch verstaerkt (jede Pixelzeile | (<<1))",
         font8x8_glyphs("font8x8_basic.h", bold=True)),
        ("FONT_ARCADE", "Arcade: Press Start 2P (SIL OFL 1.1), 8x8-Raster, Zeilen verdoppelt",
         ttf_glyphs("PressStart2P-Regular.ttf")),
        ("FONT_CLEAN", "Schmal: Silkscreen (SIL OFL 1.1), 8x8-Raster, Zeilen verdoppelt",
         ttf_glyphs("Silkscreen-Regular.ttf")),
        ("FONT_TINY", "Tiny5: Tiny5 (SIL OFL 1.1), 8px-Raster, Zeilen verdoppelt",
         ttf_glyphs("Tiny5.ttf")),
    ]
    parts = [
        "// Automatisch erzeugt von tools/gen_fonts.py – nicht von Hand bearbeiten.",
        "// Schriften: je 95 Glyphen (ASCII 0x20..0x7E) zu 16 Zeilen a 8 Pixel, Bit 0 = links.",
        "// Quellen und Lizenzen stehen in tools/gen_fonts.py sowie in licenses/.",
        "#pragma once",
        "#include <cstdint>",
        "",
        "namespace esphome::idotmatrix {",
        "",
        f"constexpr uint8_t FONT_FIRST = 0x{FIRST:02X};",
        f"constexpr uint8_t FONT_LAST = 0x{LAST:02X};",
        f"constexpr uint8_t FONT_COUNT = {len(fonts)};",
        "",
    ]
    for name, comment, glyphs in fonts:
        parts.append(emit(name, comment, glyphs))
        parts.append("")
    parts.append("using GlyphTable = const uint8_t (*)[16];")
    parts.append("static const GlyphTable FONTS[FONT_COUNT] = {")
    parts.extend(f"    {name}," for name, _, _ in fonts)
    parts.append("};")
    parts.append("")
    parts.append("}  // namespace esphome::idotmatrix")
    parts.append("")
    OUT.write_text("\n".join(parts))
    print(f"geschrieben: {OUT} ({OUT.stat().st_size} Bytes)")


if __name__ == "__main__":
    main()
