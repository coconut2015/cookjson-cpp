#!/usr/bin/env python3
"""Draw charts of the benchmark results as SVG files.

    build/benchmark_rapidjson > plain.md
    build/benchmark_rapidjson_simd > simd.md
    benchmarks/charts.py plain.md simd.md [before.md]

This writes utf8.svg and utf16.svg for the parser, and write-utf8.svg and
write-utf16.svg for the writer, to the current directory.  With the results of an older
version, it also writes before-after.svg.  Benchmarks that are not in the results, such as
with -b, are left out.

    benchmarks/charts.py --ratios gcc "GCC 15.2 on x64" plain1.md simd1.md [plain2.md simd2.md ...]

This is for computers whose speed changes from run to run, such as shared ones.  It
writes the same charts as utf8-gcc.svg and so on, with how many times as fast as RapidJSON
cookjson is.  Both are from the same run, and the dot is the median of the runs.
"""
import math
import statistics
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


def start(title, subtitle, height):
    """The start of a chart, up to the titles."""
    return [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}" '
        f'font-family="system-ui, -apple-system, Segoe UI, Helvetica, Arial, sans-serif" role="img">',
        f"<title>{escape(title)}</title>",
        f'<rect width="{WIDTH}" height="{height}" fill="#ffffff"/>',
        f'<text x="20" y="30" font-size="18" font-weight="600" fill="{TEXT}">{escape(title)}</text>',
        f'<text x="20" y="50" font-size="12.5" fill="{MUTED}">{escape(subtitle)}</text>',
    ]


def write(path, out):
    with open(path, "w", encoding="utf-8") as file:
        file.write("\n".join(out + ["</svg>"]) + "\n")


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

    out = start(title, subtitle, height)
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
    write(path, out)


def draw_ratios(path, title, subtitle, series, names):
    """Draw the median and the range of the ratios.  A series is (label, color, {name: ratios})."""
    # The same scale in all charts, so that they can be compared.
    low, high = math.log10(0.33), math.log10(20)
    plot = WIDTH - LEFT - RIGHT
    top = TOP + 18
    bottom = top + ROW * len(names)
    height = bottom + 48

    def x(value):
        return LEFT + (math.log10(value) - low) / (high - low) * plot

    out = start(title, subtitle, height)
    position = 20
    for label, color, _ in series:
        out.append(dot(position + 6, 72, color, False))
        out.append(f'<text x="{position + 18}" y="76" font-size="12.5" fill="{TEXT}">{escape(label)}</text>')
        position += 18 + 7.2 * len(label) + 22

    for tick in (0.5, 1, 2, 5, 10, 20):
        line = f'stroke="{MUTED}" stroke-width="1.5"' if tick == 1 else f'stroke="{GRID}"'
        out.append(f'<line x1="{x(tick):.1f}" x2="{x(tick):.1f}" y1="{top}" y2="{bottom}" {line}/>')
        out.append(f'<text x="{x(tick):.1f}" y="{bottom + 17}" font-size="11.5" fill="{MUTED}" '
                   f'text-anchor="middle">{tick}\u00d7</text>')
    for text, offset, anchor in (("RapidJSON is faster", -8, "end"), ("cookjson is faster", 8, "start")):
        out.append(f'<text x="{x(1) + offset:.1f}" y="{top - 7}" font-size="11.5" fill="{MUTED}" '
                   f'text-anchor="{anchor}">{text}</text>')
    out.append(f'<text x="{LEFT + plot / 2:.1f}" y="{bottom + 36}" font-size="11.5" fill="{MUTED}" '
               f'text-anchor="middle">times as fast as RapidJSON, log scale</text>')

    for i, name in enumerate(names):
        middle = top + ROW * i + ROW / 2
        out.append(f'<text x="{LEFT - 14}" y="{middle + 4:.1f}" font-size="12.5" fill="{TEXT}" '
                   f'text-anchor="end">{escape(name)}</text>')
        for k, (label, color, data) in enumerate(series):
            y = middle + 11 * (k - (len(series) - 1) / 2)
            ratios = data[name]
            assert low < math.log10(min(ratios)) and math.log10(max(ratios)) < high, name
            median = statistics.median(ratios)
            out.append(f'<line x1="{x(min(ratios)):.1f}" x2="{x(max(ratios)):.1f}" y1="{y}" y2="{y}" '
                       f'stroke="{color}" stroke-width="2" stroke-opacity="0.45"/>')
            out.append(dot(x(median), y, color, False,
                           f"{name}, {label}: {median:.2f} ({min(ratios):.2f} to {max(ratios):.2f})", 5))
    write(path, out)


def dot(x, y, color, hollow, title=None, radius=6):
    tip = f"<title>{escape(title)}</title>" if title else ""
    if hollow:
        return f'<circle cx="{x:.1f}" cy="{y}" r="4.5" fill="#ffffff" stroke="{color}" stroke-width="2">{tip}</circle>'
    return f'<circle cx="{x:.1f}" cy="{y}" r="{radius}" fill="{color}" stroke="#ffffff" stroke-width="1.5">{tip}</circle>'


# The start of the file name, the section without the encoding, what cookjson is compared
# with, the title, and the description.
CHARTS = (
    ("", "get the values", "RapidJSON exact", "", "Getting every string and number from memory, with exact numbers."),
    ("write-", "write the values", "RapidJSON", "writer, ", "Writing the same strings and numbers to memory."),
)


def column(sections, section, name):
    return {key: row[name] for key, row in sections[section].items()}


def ratios(runs, section, rapid_name):
    """Get {input: [ratio of each run]}."""
    cook = [column(run, section, "cookjson") for run in runs]
    rapid = [column(run, section, rapid_name) for run in runs]
    return {name: [c[name] / r[name] for c, r in zip(cook, rapid)] for name in cook[0]}


def main_ratios(suffix, system, *paths):
    plain, simd = [load(path) for path in paths[::2]], [load(path) for path in paths[1::2]]
    for prefix, kind, rapid_name, title, note in CHARTS:
        for encoding in ("UTF-8", "UTF-16"):
            section = f"{encoding}, {kind}"
            if section not in plain[0]:
                continue
            series = [("compared with RapidJSON", ORANGE, ratios(plain, section, rapid_name))]
            if encoding == "UTF-8":     # RapidJSON has no SIMD code for UTF-16
                series.append(("compared with RapidJSON with SIMD", AQUA, ratios(simd, section, rapid_name)))
            data = series[0][2]
            draw_ratios(f"{prefix}{encoding.lower().replace('-', '')}-{suffix}.svg",
                        f"cookjson-cpp and RapidJSON, {title}{encoding}, {system}",
                        f"{note}  Dots are the median of {len(plain)} runs, lines their range.", series,
                        sorted(data, key=lambda name: -statistics.median(data[name])))


def main():
    if len(sys.argv) >= 6 and sys.argv[1] == "--ratios" and len(sys.argv) % 2 == 0:
        main_ratios(*sys.argv[2:])
        return
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    plain, simd = load(sys.argv[1]), load(sys.argv[2])

    for prefix, kind, rapid_name, title, note in CHARTS:
        for encoding in ("UTF-8", "UTF-16"):
            section = f"{encoding}, {kind}"
            if section not in plain:
                continue
            cook = column(plain, section, "cookjson")
            rapid = column(plain, section, rapid_name)
            series = [("cookjson", BLUE, False, cook), ("RapidJSON", ORANGE, False, rapid)]
            if encoding == "UTF-8":
                series.append(("RapidJSON with SIMD", AQUA, False, column(simd, section, rapid_name)))
            draw(f"{prefix}{encoding.lower().replace('-', '')}.svg",
                 f"cookjson-cpp and RapidJSON, {title}{encoding}", f"{note} Further right is faster.", series,
                 sorted(cook, key=lambda name: -cook[name] / rapid[name]))

    if len(sys.argv) == 4:
        section = "UTF-8, get the values"
        cook = column(plain, section, "cookjson")
        rapid = column(plain, section, "RapidJSON exact")
        before = column(load(sys.argv[3]), section, "cookjson")
        draw("before-after.svg", "cookjson-cpp before and after, UTF-8", CHARTS[0][4] + " Further right is faster.",
             [("cookjson before", BLUE, True, before), ("cookjson after", BLUE, False, cook),
              ("RapidJSON", ORANGE, False, rapid)],
             sorted(cook, key=lambda name: -cook[name] / before[name]), arrow=True)


if __name__ == "__main__":
    main()
