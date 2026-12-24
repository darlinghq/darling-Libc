#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Writes darling/assets/locale/UTF-8/LC_CTYPE, the character classification, column width and
# case mapping table of every UTF-8 locale, from the Unicode Character Database.
#
#   generate-utf8-ctype.py UCD_DIR [OUTPUT]
#
# UCD_DIR holds UnicodeData.txt, PropList.txt, Scripts.txt and EastAsianWidth.txt of one Unicode
# version from https://www.unicode.org/Public/<version>/ucd/ (Unicode License V3, see
# UNICODE-LICENSE.txt next to the table). The committed table is made from Unicode 17.0.0.
#
# The classification follows what macOS answers for the same code points (observed through the
# public wide-character functions on macOS 26.7.3 and 10.14.4, which classify fewer code points
# than Unicode 17.0 assigns).
#
# QUIRK: where the two releases differ and Unicode doesn't decide, the table takes the wider
# answer: iswpunct() is true for the symbol categories,
# the soft hyphen is printable and has one column, spacing characters (category Zs) are blank, and
# iswideogram(), iswphonogram() and iswspecial() keep the classes of the older release.
# Evidence: black-box observation (tier 2). Affected: macOS 26 dropped them.
# Test: tests/wide-character-classes.c in darlinghq/darling.
import os
import struct
import sys

UNICODE_VERSION = "17.0"

# <_ctype.h> classes
ALPHA = 0x00000100
CNTRL = 0x00000200
DIGIT = 0x00000400
GRAPH = 0x00000800
LOWER = 0x00001000
PUNCT = 0x00002000
SPACE = 0x00004000
UPPER = 0x00008000
XDIGIT = 0x00010000
BLANK = 0x00020000
PRINT = 0x00040000
IDEOGRAM = 0x00080000
SPECIAL = 0x00100000
PHONOGRAM = 0x00200000
WIDTH0 = 0x20000000
WIDTH2 = 0x80000000

CACHED = 256
PHONOGRAM_SCRIPTS = {"Hiragana", "Katakana", "Hangul", "Ethiopic", "Canadian_Aboriginal", "Yi"}


def read_properties(path):
    """Returns {property or value name: set of code points} for a UCD property file."""
    result = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("#")[0].strip()
            if not line:
                continue
            fields = [field.strip() for field in line.split(";")]
            first, _, last = fields[0].partition("..")
            result.setdefault(fields[1], set()).update(range(int(first, 16), int(last or first, 16) + 1))
    return result


def read_unicode_data(path):
    """Returns {code point: fields of UnicodeData.txt}, with the First/Last ranges expanded."""
    result = {}
    first = None
    with open(path, encoding="utf-8") as f:
        for line in f:
            fields = line.rstrip("\n").split(";")
            code = int(fields[0], 16)
            if fields[1].endswith("First>"):
                first = code
            elif fields[1].endswith("Last>"):
                for c in range(first, code + 1):
                    result[c] = fields
            else:
                result[code] = fields
    return result


def is_conjoining_vowel_or_final(c):
    return 0x1160 <= c <= 0x11FF


def classify(c, fields, props, phonogram, wide):
    category = fields[2]
    if category == "Cs":
        return 0

    bits = 0
    if category == "Cc":
        bits = CNTRL
    elif category == "Cf" and c != 0x00AD:
        bits = CNTRL
    else:
        bits = PRINT
        if category[0] != "Z":
            bits |= GRAPH

    if category[0] == "L":
        bits |= ALPHA
        if category == "Lu" or c in props["Other_Uppercase"]:
            bits |= UPPER
        if category == "Ll" or c in props["Other_Lowercase"]:
            bits |= LOWER
        # The conjoining jamo (U+1100..U+11FF) are no phonograms in the older release.
        if c in phonogram and not 0x1100 <= c <= 0x11FF:
            bits |= PHONOGRAM
    elif category == "Nd":
        # Only the ASCII digits and hexadecimal letters carry a value, as on macOS.
        bits |= DIGIT | XDIGIT
        if c < 0x80:
            bits |= int(fields[8])
    elif category in ("Nl", "No"):
        bits |= SPECIAL
    elif category[0] == "P" or category[0] == "S":
        bits |= PUNCT

    if 0x41 <= c <= 0x46 or 0x61 <= c <= 0x66:
        bits |= XDIGIT | ((c | 0x20) - ord("a") + 10)
    if c in props["White_Space"]:
        bits |= SPACE
        if category == "Zs" or c == 0x09:
            bits |= BLANK
    if c in props["Ideographic"]:
        bits |= IDEOGRAM

    # Columns: controls have none (wcwidth() answers -1); 1 is the default of a printable
    # character and needs no bit.
    if category in ("Cc",) or (category in ("Cf",) and c in (0x00AD, 0xFEFF)):
        return bits
    if category in ("Cf", "Zl", "Zp", "Mn", "Me") or is_conjoining_vowel_or_final(c):
        bits |= WIDTH0
    elif c in wide:
        bits |= WIDTH2
    elif category == "Mc":
        bits |= WIDTH0
    return bits


def simple_case(c, fields, index):
    return int(fields[index], 16) if fields[index] else c


def type_ranges(values):
    """Packs {code point: bits} above the cached range into (min, max, value, per-code list)."""
    runs = []
    for c in sorted(values):
        if runs and runs[-1][1] + 1 == c and runs[-1][2] == values[c]:
            runs[-1][1] = c
        else:
            runs.append([c, c, values[c]])

    # A range costs 16 bytes and a listed value 4, so adjacent short runs share one listed range.
    ranges = []
    pending = []

    def flush():
        if len(pending) == 1:
            ranges.append((pending[0][0], pending[0][1], pending[0][2], None))
        elif pending:
            listed = [value for low, high, value in pending for _ in range(low, high + 1)]
            ranges.append((pending[0][0], pending[-1][1], 0, listed))
        del pending[:]

    for low, high, value in runs:
        if pending and (pending[-1][1] + 1 != low or high - low >= 4):
            flush()
        pending.append((low, high, value))
        if high - low >= 4:
            flush()
    flush()
    return ranges


def case_ranges(mapping):
    """Packs {code point: target} into (min, max, target of min)."""
    ranges = []
    for c in sorted(mapping):
        if ranges and ranges[-1][1] + 1 == c and ranges[-1][2] + c - ranges[-1][0] == mapping[c]:
            ranges[-1][1] = c
        else:
            ranges.append([c, c, mapping[c]])
    return ranges


def build(ucd_dir):
    data = read_unicode_data(os.path.join(ucd_dir, "UnicodeData.txt"))
    props = read_properties(os.path.join(ucd_dir, "PropList.txt"))
    scripts = read_properties(os.path.join(ucd_dir, "Scripts.txt"))
    widths = read_properties(os.path.join(ucd_dir, "EastAsianWidth.txt"))
    wide = widths["W"] | widths["F"]
    phonogram = set().union(*(scripts[name] for name in PHONOGRAM_SCRIPTS))

    types, lower, upper = {}, {}, {}
    for c, fields in data.items():
        bits = classify(c, fields, props, phonogram, wide)
        if bits:
            types[c] = bits
        if simple_case(c, fields, 13) != c:
            lower[c] = simple_case(c, fields, 13)
        if simple_case(c, fields, 12) != c:
            upper[c] = simple_case(c, fields, 12)

    name = ("Unicode %s Character Types" % UNICODE_VERSION).encode("ascii") + b"\0"
    ext_types = type_ranges({c: v for c, v in types.items() if c >= CACHED})
    ext_lower = case_ranges({c: v for c, v in lower.items() if c >= CACHED})
    ext_upper = case_ranges({c: v for c, v in upper.items() if c >= CACHED})

    # The big-endian "RuneMagA" layout that mklocale(1) writes (locale/FreeBSD/runefile.h).
    out = [b"RuneMagA", b"UTF-8".ljust(32, b"\0"), struct.pack(">3i", 0, 0, 0)]
    out.append(struct.pack(">256I", *(types.get(c, 0) for c in range(CACHED))))
    out.append(struct.pack(">256i", *(lower.get(c, c) for c in range(CACHED))))
    out.append(struct.pack(">256i", *(upper.get(c, c) for c in range(CACHED))))
    out.append(struct.pack(">10i", len(ext_types), 0, len(ext_lower), 0, len(ext_upper), 0,
                           0, len(name), 0, 0))
    for low, high, value, _ in ext_types:
        out.append(struct.pack(">2iIi", low, high, value, 0))
    for low, high, target in ext_lower + ext_upper:
        out.append(struct.pack(">4i", low, high, target, 0))
    for _, _, _, listed in ext_types:
        if listed is not None:
            out.append(struct.pack(">%dI" % len(listed), *listed))
    out.append(name)
    return b"".join(out)


def main(argv):
    if len(argv) not in (2, 3):
        sys.exit("usage: generate-utf8-ctype.py UCD_DIR [OUTPUT]")
    default = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                           "..", "assets", "locale", "UTF-8", "LC_CTYPE")
    table = build(argv[1])
    with open(argv[2] if len(argv) == 3 else default, "wb") as f:
        f.write(table)


if __name__ == "__main__":
    main(sys.argv)
