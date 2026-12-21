#!/usr/bin/env python3
"""Erzeugt components/idotmatrix/pixel3x5.h – 3x5-Pixelschrift fuer den Pixel-Text-Modus.

Eigenstaendige, selbst gezeichnete Bitmap-Schrift (keine fremde Quelle, keine
Lizenzauflage). Je Zeichen 5 Zeilen a 3 Pixel, Bit 0 = linkes Pixel.
ASCII 0x20..0x7E; Kleinbuchstaben werden im Header auf die Grossbuchstaben-
Formen gelegt, fehlende Sonderzeichen bekommen eine kleine Ersatzform.

Aufruf:  python3 tools/gen_pixelfont.py
"""
from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "components" / "idotmatrix" / "pixel3x5.h"

# 5 Zeilen a 3 Zeichen, '#' = an, '.' = aus
SHAPES: dict[str, list[str]] = {
    "A": [".#.", "#.#", "###", "#.#", "#.#"],
    "B": ["##.", "#.#", "##.", "#.#", "##."],
    "C": [".##", "#..", "#..", "#..", ".##"],
    "D": ["##.", "#.#", "#.#", "#.#", "##."],
    "E": ["###", "#..", "##.", "#..", "###"],
    "F": ["###", "#..", "##.", "#..", "#.."],
    "G": [".##", "#..", "#.#", "#.#", ".##"],
    "H": ["#.#", "#.#", "###", "#.#", "#.#"],
    "I": ["###", ".#.", ".#.", ".#.", "###"],
    "J": ["..#", "..#", "..#", "#.#", ".#."],
    "K": ["#.#", "#.#", "##.", "#.#", "#.#"],
    "L": ["#..", "#..", "#..", "#..", "###"],
    "M": ["#.#", "###", "###", "#.#", "#.#"],
    "N": ["#.#", "##.", "###", ".##", "#.#"],
    "O": [".#.", "#.#", "#.#", "#.#", ".#."],
    "P": ["##.", "#.#", "##.", "#..", "#.."],
    "Q": [".#.", "#.#", "#.#", "###", ".##"],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
    "S": [".##", "#..", ".#.", "..#", "##."],
    "T": ["###", ".#.", ".#.", ".#.", ".#."],
    "U": ["#.#", "#.#", "#.#", "#.#", ".#."],
    "V": ["#.#", "#.#", "#.#", ".#.", ".#."],
    "W": ["#.#", "#.#", "###", "###", "#.#"],
    "X": ["#.#", "#.#", ".#.", "#.#", "#.#"],
    "Y": ["#.#", "#.#", ".#.", ".#.", ".#."],
    "Z": ["###", "..#", ".#.", "#..", "###"],
    "0": ["###", "#.#", "#.#", "#.#", "###"],
    "1": [".#.", "##.", ".#.", ".#.", "###"],
    "2": ["###", "..#", "###", "#..", "###"],
    "3": ["###", "..#", "###", "..#", "###"],
    "4": ["#.#", "#.#", "###", "..#", "..#"],
    "5": ["###", "#..", "###", "..#", "###"],
    "6": ["###", "#..", "###", "#.#", "###"],
    "7": ["###", "..#", "..#", "..#", "..#"],
    "8": ["###", "#.#", "###", "#.#", "###"],
    "9": ["###", "#.#", "###", "..#", "###"],
    " ": ["...", "...", "...", "...", "..."],
    "!": [".#.", ".#.", ".#.", "...", ".#."],
    '"': ["#.#", "#.#", "...", "...", "..."],
    "#": ["#.#", "###", "#.#", "###", "#.#"],
    "$": [".##", "##.", ".#.", ".##", "#.."],
    "%": ["#.#", "..#", ".#.", "#..", "#.#"],
    "&": [".#.", "#.#", ".#.", "#.#", ".##"],
    "'": [".#.", ".#.", "...", "...", "..."],
    "(": ["..#", ".#.", ".#.", ".#.", "..#"],
    ")": ["#..", ".#.", ".#.", ".#.", "#.."],
    "*": ["...", "#.#", ".#.", "#.#", "..."],
    "+": ["...", ".#.", "###", ".#.", "..."],
    ",": ["...", "...", "...", ".#.", "#.."],
    "-": ["...", "...", "###", "...", "..."],
    ".": ["...", "...", "...", "...", ".#."],
    "/": ["..#", "..#", ".#.", "#..", "#.."],
    ":": ["...", ".#.", "...", ".#.", "..."],
    ";": ["...", ".#.", "...", ".#.", "#.."],
    "<": ["..#", ".#.", "#..", ".#.", "..#"],
    "=": ["...", "###", "...", "###", "..."],
    ">": ["#..", ".#.", "..#", ".#.", "#.."],
    "?": ["##.", "..#", ".#.", "...", ".#."],
    "@": [".#.", "#.#", "###", "#..", ".##"],
    "[": ["###", "#..", "#..", "#..", "###"],
    "\\": ["#..", "#..", ".#.", "..#", "..#"],
    "]": ["###", "..#", "..#", "..#", "###"],
    "^": [".#.", "#.#", "...", "...", "..."],
    "_": ["...", "...", "...", "...", "###"],
    "`": [".#.", "..#", "...", "...", "..."],
    "{": ["..#", ".#.", "#..", ".#.", "..#"],
    "|": [".#.", ".#.", ".#.", ".#.", ".#."],
    "}": ["#..", ".#.", "..#", ".#.", "#.."],
    "~": ["...", ".#.", "#.#", "...", "..."],
}

FIRST, LAST = 0x20, 0x7E


def rows_for(ch: str) -> list[str]:
    if ch in SHAPES:
        return SHAPES[ch]
    if ch.upper() in SHAPES:
        return SHAPES[ch.upper()]
    return SHAPES["?"]


def encode(rows: list[str]) -> list[int]:
    out: list[int] = []
    for row in rows:
        v = 0
        for i, c in enumerate(row):
            if c == "#":
                v |= 1 << i
        out.append(v)
    return out


def main() -> None:
    lines = [
        "// Automatisch erzeugt von tools/gen_pixelfont.py – nicht von Hand bearbeiten.",
        "// 3x5-Pixelschrift (ASCII 0x20..0x7E): je Zeichen 5 Zeilen, Bit 0 = linkes Pixel.",
        "// Kleinbuchstaben sind auf die Grossbuchstaben-Formen gelegt.",
        "#pragma once",
        "#include <cstdint>",
        "",
        "namespace esphome::idotmatrix {",
        "",
        f"constexpr uint8_t PIXEL3X5_FIRST = 0x{FIRST:02X};",
        f"constexpr uint8_t PIXEL3X5_LAST = 0x{LAST:02X};",
        "",
        "static const uint8_t PIXEL3X5[][5] = {",
    ]
    for code in range(FIRST, LAST + 1):
        ch = chr(code)
        vals = encode(rows_for(ch))
        label = ch if ch not in "\\" else "backslash"
        label = label.replace("*/", "* /")
        lines.append(f"    {{{','.join(f'0x{v:02X}' for v in vals)}}},  // 0x{code:02X} '{label}'")
    lines += ["};", "", "}  // namespace esphome::idotmatrix", ""]
    OUT.write_text("\n".join(lines))
    print(f"geschrieben: {OUT} ({OUT.stat().st_size} Bytes)")


if __name__ == "__main__":
    main()
