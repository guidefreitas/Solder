#!/usr/bin/env python3
"""Draws the app icon: a guitar leaning on a combo amp, on the drafting paper of the schematics.

    python3 tools/make_icon.py        needs Google Chrome or Chromium (CHROME=/path/to/it if it isn't found)

Writes assets/icon/solder.svg and solder-small.svg (fewer, bolder shapes for 16 and 32 pixels), and the PNGs that
CMake hands to JUCE, which turns them into the .icns and .ico.
"""
import os, pathlib, shutil, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "icon"
# plugin/Theme.h
PAPER, GRID, INK, ENAMEL, ENAMEL_HI, ENAMEL_LO = "#f1ebda", "#d9d1ba", "#1f2c36", "#202427", "#2b3034", "#17191b"
CHALK, JEWEL, PENCIL, AMBER = "#ece7d8", "#e2572f", "#c23b22", "#e0a030"

BODY = ("M-36 -92 C-54 -94 -60 -122 -74 -148 C-88 -174 -118 -172 -126 -138 C-133 -106 -114 -78 -108 -48 C-103 -20 -118 0 -132 34 "
        "C-158 104 -120 178 0 178 C120 178 158 106 134 38 C122 4 104 -14 106 -42 C108 -68 122 -84 118 -110 C113 -138 88 -140 74 -120 C62 -102 54 -88 36 -88 Z")
HEAD = "M-23 -432 C-23 -452 -40 -460 -40 -480 L-32 -566 C-30 -582 -14 -588 0 -580 C14 -588 30 -582 32 -566 L40 -480 C40 -460 23 -452 23 -432 Z"


def svg(inner, defs=""):
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">\n<defs>{defs}</defs>\n{inner}\n</svg>\n'


def knob(x, y, r, angle):
    return (f'<circle cx="{x}" cy="{y}" r="{r}" fill="{CHALK}"/><circle cx="{x}" cy="{y}" r="{r * .72:.1f}" fill="{ENAMEL}"/>'
            f'<path d="M{x} {y - r * .1:.1f}V{y - r * .72:.1f}" stroke="{CHALK}" stroke-width="{r * .24:.1f}" transform="rotate({angle} {x} {y})"/>')


def full():
    defs = f'''
<linearGradient id="tile" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#faf6e9"/><stop offset="1" stop-color="#e6dec7"/></linearGradient>
<linearGradient id="box" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3a4045"/><stop offset=".12" stop-color="{ENAMEL_HI}"/><stop offset="1" stop-color="{ENAMEL_LO}"/></linearGradient>
<linearGradient id="body" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#f07a4b"/><stop offset=".45" stop-color="{JEWEL}"/><stop offset="1" stop-color="#b8371b"/></linearGradient>
<linearGradient id="wood" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#eec283"/><stop offset="1" stop-color="#cf9650"/></linearGradient>
<radialGradient id="cone"><stop offset="0" stop-color="#4b4a43"/><stop offset=".3" stop-color="#4b4a43"/><stop offset=".31" stop-color="#8d897a"/><stop offset="1" stop-color="#a7a291"/></radialGradient>
<pattern id="grid" width="48" height="48" patternUnits="userSpaceOnUse" x="104" y="104"><path d="M48 0H0V48" fill="none" stroke="{GRID}" stroke-width="3"/></pattern>
<pattern id="cloth" width="12" height="12" patternUnits="userSpaceOnUse"><path d="M0 3H12M3 0V12" stroke="#7d7868" stroke-width="2.5" opacity=".38"/></pattern>
<clipPath id="clip"><rect x="100" y="100" width="824" height="824" rx="186"/></clipPath>
<filter id="drop" x="-20%" y="-20%" width="140%" height="140%"><feDropShadow dx="0" dy="12" stdDeviation="12" flood-color="#000" flood-opacity=".32"/></filter>
<filter id="lift" x="-30%" y="-30%" width="160%" height="160%"><feDropShadow dx="0" dy="10" stdDeviation="11" flood-color="#000" flood-opacity=".5"/></filter>'''
    amp = f'''
<g filter="url(#lift)">
<path d="M350 330V312Q350 288 374 288H496Q520 288 520 312V330" fill="none" stroke="{ENAMEL_LO}" stroke-width="24"/>
<rect x="236" y="778" width="60" height="26" rx="8" fill="#0e1011"/><rect x="630" y="778" width="60" height="26" rx="8" fill="#0e1011"/>
<rect x="190" y="322" width="546" height="466" rx="36" fill="url(#box)"/></g>
<rect x="224" y="356" width="478" height="92" rx="12" fill="{ENAMEL_LO}" stroke="#59615f" stroke-width="4"/>
{knob(278, 402, 28, -45)}{knob(354, 402, 28, 15)}{knob(430, 402, 28, 60)}
<rect x="224" y="470" width="478" height="284" rx="14" fill="#c9c4b0"/>
<circle cx="372" cy="612" r="116" fill="url(#cone)"/>
<rect x="224" y="470" width="478" height="284" rx="14" fill="url(#cloth)"/>
<rect x="224" y="470" width="478" height="284" rx="14" fill="none" stroke="{CHALK}" stroke-width="7"/>'''
    frets = "".join(f'<path d="M-21 {y}H21" stroke="#8a5f2c" stroke-width="4"/>' for y in (-396, -358, -322, -288, -256, -226, -198, -172, -148))
    dots = "".join(f'<circle cx="0" cy="{y}" r="6" fill="{INK}"/>' for y in (-340, -272, -212, -160))
    pegs = "".join(f'<circle cx="{s * 48}" cy="{y}" r="11" fill="{INK}"/>' for s in (-1, 1) for y in (-484, -518, -552))
    face = "".join(f'<circle cx="{s * 20}" cy="{y}" r="7" fill="{INK}"/>' for s in (-1, 1) for y in (-484, -518, -552))
    strings = "".join(f'<path d="M{x * .72} -432L{x} 92" stroke="#fffaf0" stroke-width="2.2" opacity=".9"/>' for x in (-15, -9, -3, 3, 9, 15))
    pickup = "".join(f'<rect x="-46" y="{y}" width="92" height="36" rx="10" fill="{ENAMEL_LO}"/>' + "".join(f'<circle cx="{x}" cy="{y + 18}" r="4" fill="{CHALK}"/>' for x in (-30, -18, -6, 6, 18, 30)) for y in (-58, 26))
    guitar = f'''
<g transform="translate(648 684) rotate(17) scale(.92)">
<g filter="url(#lift)">{pegs}<path d="{HEAD}" fill="url(#wood)"/><path d="{BODY}" fill="url(#body)"/></g>
<path d="{BODY}" fill="none" stroke="#fff" stroke-width="5" opacity=".28" transform="scale(.965)"/>
<path d="M-42 -86 C-66 -78 -84 -40 -80 0 C-78 40 -84 70 -66 96 C-30 122 20 112 56 128 C92 142 112 110 98 70 C88 36 70 20 74 -24 C76 -54 66 -78 42 -82 Z" fill="{CHALK}"/>
<rect x="-23" y="-434" width="46" height="364" rx="4" fill="url(#wood)"/><rect x="-24" y="-438" width="48" height="9" fill="{INK}"/>
{frets}{dots}{face}{pickup}
<rect x="-42" y="82" width="84" height="24" rx="6" fill="#737b80"/>{strings}
<circle cx="72" cy="66" r="14" fill="{ENAMEL}"/><circle cx="84" cy="108" r="14" fill="{ENAMEL}"/>
</g>'''
    return svg(f'<rect x="100" y="100" width="824" height="824" rx="186" fill="url(#tile)" filter="url(#drop)"/>'
               f'<g clip-path="url(#clip)"><rect x="100" y="100" width="824" height="824" fill="url(#grid)"/></g><g transform="translate(6 14)">{amp}</g>{guitar}', defs)


def small():
    return svg(f'''<rect x="32" y="32" width="960" height="960" rx="210" fill="{PAPER}"/>
<rect x="112" y="300" width="640" height="560" rx="56" fill="{ENAMEL}"/>
<circle cx="220" cy="396" r="40" fill="{CHALK}"/><circle cx="350" cy="396" r="40" fill="{CHALK}"/>
<rect x="176" y="492" width="512" height="304" rx="20" fill="#c9c4b0"/><circle cx="330" cy="644" r="112" fill="#77735f"/>
<g transform="translate(672 694) rotate(17) scale(1.02)">
<path d="{BODY}" fill="{PAPER}" stroke="{PAPER}" stroke-width="56"/><path d="M-32 -120V-560H32V-120" fill="{PAPER}" stroke="{PAPER}" stroke-width="50"/>
<path d="{BODY}" fill="{JEWEL}"/><rect x="-30" y="-440" width="60" height="400" fill="#c98a3e"/><rect x="-50" y="-560" width="100" height="136" rx="20" fill="{INK}"/>
<rect x="-56" y="6" width="112" height="60" rx="10" fill="{ENAMEL}"/></g>''')


def chrome():
    for c in (os.environ.get("CHROME"), "google-chrome", "chromium", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"):
        if c and shutil.which(c): return shutil.which(c)
    sys.exit("Needs Google Chrome or Chromium: set CHROME to its path.")


def png(source, size, target):
    """Draws one size of the icon, with a clear background."""
    with tempfile.TemporaryDirectory() as d:
        page = pathlib.Path(d) / "icon.html"
        page.write_text(f'<style>body{{margin:0}}svg{{display:block;width:{size}px;height:{size}px}}</style>{source}')
        subprocess.run([chrome(), "--headless", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1", "--default-background-color=00000000",
                        f"--window-size={size},{size}", f"--user-data-dir={d}/profile", f"--screenshot={target}", page.as_uri()], check=True, stderr=subprocess.DEVNULL)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "solder.svg").write_text(full())
    (OUT / "solder-small.svg").write_text(small())
    png(full(), 1024, OUT / "solder-1024.png")
    png(small(), 32, OUT / "solder-32.png")
