#!/usr/bin/env python3
"""Both font converters take a kerning pair from the first PairPos subtable of a lookup that matches it."""

import ast
import sys
from pathlib import Path
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = [
    ROOT / "lib/EpdFont/scripts/fontconvert.py",
    ROOT / "lib/EpdFont/scripts/fontconvert_sdcard.py",
]


def load_extractor(path):
    tree = ast.parse(path.read_text(encoding="utf-8"))
    nodes = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "_extract_pairpos_subtable"]
    if len(nodes) != 1:
        raise AssertionError(f"{path.name}: expected one _extract_pairpos_subtable, found {len(nodes)}")
    namespace = {}
    exec(compile(ast.Module(body=nodes, type_ignores=[]), str(path), "exec"), namespace)
    return namespace["_extract_pairpos_subtable"]


def value(x_advance):
    return SimpleNamespace(XAdvance=x_advance)


def format1(pairs):
    lefts = sorted({left for left, _ in pairs})
    return SimpleNamespace(
        Format=1,
        Coverage=SimpleNamespace(glyphs=lefts),
        PairSet=[
            SimpleNamespace(
                PairValueRecord=[
                    SimpleNamespace(SecondGlyph=right, Value1=value(xa))
                    for (left, right), xa in pairs.items()
                    if left == lead
                ]
            )
            for lead in lefts
        ],
    )


def format2(lefts, rights, x_advance):
    return SimpleNamespace(
        Format=2,
        Coverage=SimpleNamespace(glyphs=list(lefts)),
        ClassDef1=SimpleNamespace(classDefs={g: 1 for g in lefts}),
        ClassDef2=SimpleNamespace(classDefs={g: 1 for g in rights}),
        Class1Count=2,
        Class2Count=2,
        Class1Record=[
            SimpleNamespace(Class2Record=[SimpleNamespace(Value1=value(0)), SimpleNamespace(Value1=value(0))]),
            SimpleNamespace(Class2Record=[SimpleNamespace(Value1=value(0)), SimpleNamespace(Value1=value(x_advance))]),
        ],
    )


def run_lookup(extract, subtables, glyphs):
    glyph_to_cp = {g: i for i, g in enumerate(glyphs)}
    raw_kern = {}
    claimed_pairs, claimed_left = set(), set()
    for subtable in subtables:
        extract(subtable, glyph_to_cp, raw_kern, claimed_pairs, claimed_left)
    return raw_kern


def check(name, got, want):
    if got != want:
        raise AssertionError(f"{name}: got {got}, want {want}")


def main():
    glyphs = ["T", "o", "period", "A"]
    for path in SCRIPTS:
        extract = load_extractor(path)
        label = path.name

        exception_then_class = run_lookup(
            extract,
            [format1({("T", "period"): -40}), format2(["T"], ["o", "period"], -120)],
            glyphs,
        )
        check(f"{label}: specific pair wins over class rule", exception_then_class.get(("T", "period")), -40)
        check(f"{label}: other class pairs keep the class value", exception_then_class.get(("T", "o")), -120)

        zero_exception = run_lookup(
            extract,
            [format1({("T", "period"): 0}), format2(["T"], ["o", "period"], -120)],
            glyphs,
        )
        check(f"{label}: a zero exception still claims the pair", zero_exception.get(("T", "period")), None)

        class_then_pair = run_lookup(
            extract,
            [format2(["T"], ["o"], -120), format1({("T", "period"): -40, ("A", "period"): -30})],
            glyphs,
        )
        check(f"{label}: a class subtable claims its whole left glyph", class_then_pair.get(("T", "period")), None)
        check(f"{label}: unclaimed left glyphs still kern", class_then_pair.get(("A", "period")), -30)

        separate_lookups = {}
        for subtable in (format1({("T", "o"): -40}), format2(["T"], ["o"], -10)):
            extract(subtable, {g: i for i, g in enumerate(glyphs)}, separate_lookups, set(), set())
        check(f"{label}: separate lookups still add up", separate_lookups.get(("T", "o")), -50)

    print("font kerning subtable checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
