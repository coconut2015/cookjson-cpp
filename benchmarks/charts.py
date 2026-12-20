#!/usr/bin/env python3
"""Draw charts of the benchmark results as SVG files.

    build/benchmark_rapidjson > plain.md
    build/benchmark_rapidjson_simd > simd.md
    benchmarks/charts.py plain.md simd.md [before.md]

This writes utf8.svg and utf16.svg to the current directory.  With the results
of an older version, it also writes before-after.svg.
"""
import math
import sys
from html import escape

# Colors that can be told apart with any kind of color vision.
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"
TEXT, MUTED, GRID, LINK = "#191919", "#666666", "#e6e6e6", "#b5b5b5"

LEFT, RIGHT, TOP, ROW = 190, 30, 96, 26
WIDTH = 860


def load(path):
    """Read {section: {input: {column: speed}}}."""
    sections, rows, header = {}, None, None
    with open(path, encoding="utf-8") as file:
        for line in file:
            if line.startswith("## "):
                rows = sections.setdefault(line[3:].strip(), {})
                header = None
            elif line.startswith("| ") and rows is not None and "---" not in line:
                cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
                if header is None:
                    header = cells
                elif all(cell.isdigit() for cell in cells[1:]):
                    rows[cells[0]] = dict(zip(header[1:], map(int, cells[1:])))
    return sections


def draw(path, title, subtitle, series, names, arrow=False):
    """Draw a dot for each series and name.  A series is (label, color, hollow, values)."""
    values = [s[3][name] for s in series for name in names]
    low = math.log10(min(values)) - 0.06
    high = math.log10(max(values)) + 0.06
    plot = WIDTH - LEFT - RIGHT
    bottom = TOP + ROW * len(names)
    height = bottom + 48

    def x(value):
        return LEFT + (math.log10(value) - low) / (high - low) * plot

    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}" '
        f'font-family="system-ui, -apple-system, Segoe UI, Helvetica, Arial, sans-serif" role="img">',
        f"<title>{escape(title)}</title>",
        f'<rect width="{WIDTH}" height="{height}" fill="#ffffff"/>',
        f'<text x="20" y="30" font-size="18" font-weight="600" fill="{TEXT}">{escape(title)}</text>',
        f'<text x="20" y="50" font-size="12.5" fill="{MUTED}">{escape(subtitle)}</text>',
    ]
    position = 20
    for label, color, hollow, _ in series:
        out.append(dot(position + 6, 72, color, hollow))
        out.append(f'<text x="{position + 18}" y="76" font-size="12.5" fill="{TEXT}">{escape(label)}</text>')
        position += 18 + 7.2 * len(label) + 22

    for tick in (200, 500, 1000, 2000, 5000, 10000, 20000):
        if low <= math.log10(tick) <= high:
            out.append(f'<line x1="{x(tick):.1f}" x2="{x(tick):.1f}" y1="{TOP}" y2="{bottom}" stroke="{GRID}"/>')
            out.append(f'<text x="{x(tick):.1f}" y="{bottom + 17}" font-size="11.5" fill="{MUTED}" '
                       f'text-anchor="middle">{tick:,}</text>')
    out.append(f'<text x="{LEFT + plot / 2:.1f}" y="{bottom + 36}" font-size="11.5" fill="{MUTED}" '
               f'text-anchor="middle">MB per second, log scale</text>')

    for i, name in enumerate(names):
        y = TOP + ROW * i + ROW / 2
        points = [x(s[3][name]) for s in series]
        ends = points[:2] if arrow else (min(points), max(points))
        out.append(f'<text x="{LEFT - 14}" y="{y + 4:.1f}" font-size="12.5" fill="{TEXT}" '
                   f'text-anchor="end">{escape(name)}</text>')
        out.append(f'<line x1="{ends[0]:.1f}" x2="{ends[1]:.1f}" y1="{y}" y2="{y}" stroke="{LINK}" stroke-width="2"/>')
        # The first series is drawn last, so that it is on top.
        for (label, color, hollow, data), point in reversed(list(zip(series, points))):
            out.append(dot(point, y, color, hollow, f"{name}, {label}: {data[name]:,} MB/s"))
    out.append("</svg>")
    with open(path, "w", encoding="utf-8") as file:
        file.write("\n".join(out) + "\n")


def dot(x, y, color, hollow, title=None):
    tip = f"<title>{escape(title)}</title>" if title else ""
    if hollow:
        return f'<circle cx="{x:.1f}" cy="{y}" r="4.5" fill="#ffffff" stroke="{color}" stroke-width="2">{tip}</circle>'
    return f'<circle cx="{x:.1f}" cy="{y}" r="6" fill="{color}" stroke="#ffffff" stroke-width="1.5">{tip}</circle>'


def column(sections, section, name):
    return {key: row[name] for key, row in sections[section].items()}


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    plain, simd = load(sys.argv[1]), load(sys.argv[2])
    note = "Getting every string and number from memory, with exact numbers. Further right is faster."

    utf8 = "UTF-8, get the values"
    cook = column(plain, utf8, "cookjson")
    rapid = column(plain, utf8, "RapidJSON exact")
    rapid_simd = column(simd, utf8, "RapidJSON exact")
    names = sorted(cook, key=lambda name: -cook[name] / rapid[name])
    draw("utf8.svg", "CookJson and RapidJSON, UTF-8", note,
         [("cookjson", BLUE, False, cook), ("RapidJSON", ORANGE, False, rapid),
          ("RapidJSON with SIMD", AQUA, False, rapid_simd)], names)

    utf16 = "UTF-16, get the values"
    cook16 = column(plain, utf16, "cookjson")
    rapid16 = column(plain, utf16, "RapidJSON exact")
    draw("utf16.svg", "CookJson and RapidJSON, UTF-16", note,
         [("cookjson", BLUE, False, cook16), ("RapidJSON", ORANGE, False, rapid16)],
         sorted(cook16, key=lambda name: -cook16[name] / rapid16[name]))

    if len(sys.argv) == 4:
        before = column(load(sys.argv[3]), utf8, "cookjson")
        draw("before-after.svg", "CookJson before and after, UTF-8", note,
             [("cookjson before", BLUE, True, before), ("cookjson after", BLUE, False, cook),
              ("RapidJSON", ORANGE, False, rapid)],
             sorted(cook, key=lambda name: -cook[name] / before[name]), arrow=True)


if __name__ == "__main__":
    main()
