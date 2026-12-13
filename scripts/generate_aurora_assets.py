"""Generate every Aurora logo asset from one SVG source.

Usage: python scripts/generate_aurora_assets.py <repository root>
Requires: cairosvg, numpy, pillow.

The repository keeps the historic file names (sunshine.svg,
logo-sunshine-45.png, ...) because build scripts, packaging and the tray
code reference them.
"""
import io
import sys
from pathlib import Path

import cairosvg
import numpy as np
from PIL import Image, ImageFilter

REPO = Path(sys.argv[1])
IMAGES = REPO / "src_assets/common/assets/web/public/images"
MACOS = REPO / "src_assets/macos"

GRADIENTS = """
    <linearGradient id="aurora" x1="40" y1="220" x2="216" y2="40"
        gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#1FE0A0"/>
      <stop offset="0.55" stop-color="#1FB4EA"/>
      <stop offset="1" stop-color="#7D5BFF"/>
    </linearGradient>
    <linearGradient id="wave" x1="40" y1="0" x2="220" y2="0"
        gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#7D5BFF"/>
      <stop offset="1" stop-color="#C04DFF"/>
    </linearGradient>"""

A_PATH = "M52 214 L128 48 L204 214"
WAVE_PATH = "M44 166 C 80 132, 112 188, 148 160 S 196 136, 216 150"
A_STROKE = ('stroke-width="34" stroke-linecap="round" '
            'stroke-linejoin="round"')
WAVE_STROKE = 'stroke-width="22" stroke-linecap="round"'

PLAY = '<path d="M150 136 L232 186 L150 236 Z" stroke-linejoin="round"/>'
PAUSE = ('<rect x="150" y="140" width="30" height="96" rx="8"/>'
         '<rect x="196" y="140" width="30" height="96" rx="8"/>')
SHACKLE = 'M164 172 V156 a26 26 0 0 1 52 0 V172'
LOCK_BODY = '<rect x="146" y="168" width="88" height="68" rx="12"/>'
HALO = 'stroke="#FFFFFF" stroke-width="10" paint-order="stroke"'

# Status badges in the bottom-right corner, with a light halo so they
# separate from the mark.
BADGES = {
    "playing": f'<g fill="#22C55E" {HALO}>{PLAY}</g>',
    "pausing": f'<g fill="#22D3EE" {HALO}>{PAUSE}</g>',
    "locked": (
        f'<path d="{SHACKLE}" fill="none" stroke="#FFFFFF" '
        'stroke-width="28"/>'
        f'<path d="{SHACKLE}" fill="none" stroke="#9CA3AF" '
        'stroke-width="16"/>'
        f'<g fill="#9CA3AF" {HALO}>{LOCK_BODY}</g>'
    ),
}

# Monochrome badge shapes for the macOS menu bar template icons.
TEMPLATE_BADGES = {
    "playing": PLAY,
    "pausing": PAUSE,
    "locked": (LOCK_BODY + f'<path d="{SHACKLE}" fill="none" '
               'stroke-width="16"/>'),
}


def clean(svg):
    """Remove trailing whitespace so the files pass the repository lint."""
    return "\n".join(line.rstrip() for line in svg.strip().splitlines()) + "\n"


def mark(transform=""):
    attribute = f' transform="{transform}"' if transform else ""
    return f"""<g{attribute}>
    <path d="{A_PATH}" fill="none" stroke="url(#aurora)" {A_STROKE}/>
    <path d="{WAVE_PATH}" fill="none" stroke="url(#wave)" {WAVE_STROKE}/>
  </g>"""


def logo_svg(title, badge=None):
    return clean(f"""<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256"
    viewBox="0 0 256 256">
  <title>{title}</title>
  <defs>{GRADIENTS}
  </defs>
  {mark()}
  {BADGES[badge] if badge else ''}
</svg>""")


def macos_tray_svg(title, badge=None):
    """Monochrome template icon.

    The wave and the badge are cut out of the A so the shapes stay readable.
    """
    shape = TEMPLATE_BADGES.get(badge, "")
    gap = ""
    fill = ""
    if badge:
        gap = (f'<g fill="#000000" stroke="#000000" stroke-width="20" '
               f'stroke-linejoin="round">{shape}</g>')
        fill = f'<g fill="#ffffff" stroke="#ffffff">{shape}</g>'
    return clean(f"""<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256"
    viewBox="0 0 256 256">
  <title>{title}</title>
  <defs>
    <mask id="cut" maskUnits="userSpaceOnUse" x="0" y="0"
        width="256" height="256">
      <rect width="256" height="256" fill="#ffffff"/>
      <path d="{WAVE_PATH}" fill="none" stroke="#000000"
          stroke-width="42" stroke-linecap="round"/>
      {gap}
    </mask>
    <mask id="cutbadge" maskUnits="userSpaceOnUse" x="0" y="0"
        width="256" height="256">
      <rect width="256" height="256" fill="#ffffff"/>
      {gap}
    </mask>
  </defs>
  <path d="{A_PATH}" fill="none" stroke="#ffffff" {A_STROKE}
      mask="url(#cut)"/>
  <path d="{WAVE_PATH}" fill="none" stroke="#ffffff" {WAVE_STROKE}
      mask="url(#cutbadge)"/>
  {fill}
</svg>""")


def macos_app_icon_svg():
    return clean(f"""<?xml version="1.0" encoding="UTF-8"?>
<!-- macOS app icon source. The mark matches ../../sunshine.svg. -->
<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024"
    viewBox="0 0 256 256">
  <title>Aurora macOS app icon</title>
  <desc>Aurora logo on a borderless night-sky tile.</desc>
  <defs>{GRADIENTS}
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="256"
        gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#16182B"/>
      <stop offset="1" stop-color="#0B0C16"/>
    </linearGradient>
  </defs>
  <rect width="256" height="256" rx="52" fill="url(#tile)"/>
  {mark("translate(25.6 25.6) scale(0.8)")}
</svg>""")


def render(svg, size):
    data = cairosvg.svg2png(bytestring=svg.encode(),
                            output_width=size, output_height=size)
    return Image.open(io.BytesIO(data)).convert("RGBA")


def save_png(svg, path, size):
    render(svg, size).save(path)


def save_ico(svg, path, sizes=(16, 24, 32, 48, 64, 128, 256)):
    images = [render(svg, s) for s in sizes]
    images[-1].save(path, format="ICO", sizes=[(s, s) for s in sizes],
                    append_images=images[:-1])


def dmg_background(path, width=953, height=504):
    """Night sky with soft aurora curtains, no text."""
    y, x = np.mgrid[0:height, 0:width].astype(np.float32)
    sky_top = np.array([22, 24, 43], np.float32)
    sky_bottom = np.array([9, 10, 20], np.float32)
    t = (y / height)[..., None]
    img = sky_top * (1 - t) + sky_bottom * t

    def curtain(center, amp, freq, phase, color, width_px, strength):
        cy = center + amp * np.sin(x / width * freq * 2 * np.pi + phase)
        # Tall soft glow above the band, short fade below it, like real
        # aurora curtains.
        spread = np.where(y < cy, width_px * 1.6, width_px * 0.35)
        d = (y - cy) / spread
        glow = np.exp(-d * d)
        rays = 0.75 + 0.25 * np.sin(x / 9.0 + phase * 3)
        light = glow[..., None] * rays[..., None]
        return light * np.array(color, np.float32) * strength

    img = img + curtain(height * 0.42, 38, 1.1, 0.4, (31, 224, 160), 70, 0.55)
    img = img + curtain(height * 0.33, 30, 1.6, 2.1, (31, 180, 234), 55, 0.45)
    img = img + curtain(height * 0.25, 24, 0.8, 4.0, (125, 91, 255), 60, 0.40)
    rng = np.random.default_rng(7)
    stars = rng.random((height, width)) > 0.9985
    img[stars] = np.maximum(img[stars], 200)
    pixels = np.clip(img, 0, 255).astype(np.uint8)
    out = Image.fromarray(pixels, "RGB").filter(ImageFilter.GaussianBlur(0.6))
    out.save(path, quality=90)


def icns(svg, path):
    images = [render(svg, s) for s in (16, 32, 64, 128, 256, 512, 1024)]
    images[-1].save(path, format="ICNS", append_images=images[:-1])


def main():
    master = logo_svg("Aurora")
    (REPO / "sunshine.svg").write_text(master)
    save_png(master, REPO / "sunshine.png", 256)
    save_ico(master, REPO / "sunshine.ico")

    save_png(master, IMAGES / "logo-sunshine-45.png", 45)
    save_png(master, IMAGES / "logo-sunshine-16.png", 16)
    save_ico(master, IMAGES / "sunshine.ico")

    for state in ("playing", "pausing", "locked"):
        svg = logo_svg(f"Aurora ({state})", state)
        (IMAGES / f"sunshine-{state}.svg").write_text(svg)
        save_png(svg, IMAGES / f"sunshine-{state}.png", 256)
        save_png(svg, IMAGES / f"sunshine-{state}-45.png", 45)
        save_png(svg, IMAGES / f"sunshine-{state}-16.png", 16)
        save_ico(svg, IMAGES / f"sunshine-{state}.ico")

    tray = MACOS / "tray"
    (tray / "macos-tray-sunshine.svg").write_text(
        macos_tray_svg("Aurora macOS menu bar icon"))
    for state in ("playing", "pausing", "locked"):
        (tray / f"macos-tray-{state}.svg").write_text(
            macos_tray_svg(f"Aurora macOS menu bar icon ({state})", state))

    app_icon = macos_app_icon_svg()
    (MACOS / "sunshine-icon.svg").write_text(app_icon)
    icns(app_icon, MACOS / "build/sunshine.icns")
    dmg_background(MACOS / "build/sunshine-background-72dpi.jpg")


if __name__ == "__main__":
    main()
