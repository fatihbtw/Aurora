"""Generate every Aurora logo asset from one SVG source.

Usage: python scripts/generate_aurora_assets.py <repository root>
Requires: cairosvg, numpy, pillow.

The repository keeps the historic file names (sunshine.svg, logo-sunshine-45.png, ...)
because build scripts, packaging and the tray code reference them.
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

GRADIENTS = '''<linearGradient id="aurora" x1="40" y1="220" x2="216" y2="40" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#1FE0A0"/>
      <stop offset="0.55" stop-color="#1FB4EA"/>
      <stop offset="1" stop-color="#7D5BFF"/>
    </linearGradient>
    <linearGradient id="wave" x1="40" y1="0" x2="220" y2="0" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#7D5BFF"/>
      <stop offset="1" stop-color="#C04DFF"/>
    </linearGradient>'''

A_PATH = "M52 214 L128 48 L204 214"
WAVE_PATH = "M44 166 C 80 132, 112 188, 148 160 S 196 136, 216 150"


def mark(transform=""):
    return f'''<g{f' transform="{transform}"' if transform else ''}>
    <path d="{A_PATH}" fill="none" stroke="url(#aurora)" stroke-width="34" stroke-linecap="round" stroke-linejoin="round"/>
    <path d="{WAVE_PATH}" fill="none" stroke="url(#wave)" stroke-width="22" stroke-linecap="round"/>
  </g>'''


# Status badges, drawn in the bottom-right corner with a light halo so they separate from the mark.
BADGES = {
    "playing": '<path d="M150 136 L232 186 L150 236 Z" fill="#22C55E" stroke="#FFFFFF" stroke-width="10" stroke-linejoin="round" paint-order="stroke"/>',
    "pausing": '<g fill="#22D3EE" stroke="#FFFFFF" stroke-width="10" paint-order="stroke">'
               '<rect x="150" y="140" width="30" height="96" rx="8"/><rect x="196" y="140" width="30" height="96" rx="8"/></g>',
    "locked": '<path d="M164 172 V156 a26 26 0 0 1 52 0 V172" fill="none" stroke="#FFFFFF" stroke-width="28"/>'
              '<path d="M164 172 V156 a26 26 0 0 1 52 0 V172" fill="none" stroke="#9CA3AF" stroke-width="16"/>'
              '<rect x="146" y="168" width="88" height="68" rx="12" fill="#9CA3AF" stroke="#FFFFFF" stroke-width="10" paint-order="stroke"/>',
}


def logo_svg(title, badge=None):
    return f'''<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <title>{title}</title>
  <defs>
    {GRADIENTS}
  </defs>
  {mark()}
  {BADGES[badge] if badge else ''}
</svg>
'''


def macos_tray_svg(title, badge=None):
    """Monochrome template icon: the wave and badge are cut out of the A so shapes stay readable."""
    badge_shape = {
        "playing": '<path d="M150 136 L232 186 L150 236 Z" stroke-linejoin="round"/>',
        "pausing": '<rect x="150" y="140" width="30" height="96" rx="8"/><rect x="196" y="140" width="30" height="96" rx="8"/>',
        "locked": '<rect x="146" y="168" width="88" height="68" rx="12"/>'
                  '<path d="M164 172 V156 a26 26 0 0 1 52 0 V172" fill="none" stroke-width="16"/>',
    }.get(badge, "")
    badge_gap = ""
    badge_fill = ""
    if badge:
        badge_gap = f'<g fill="#000000" stroke="#000000" stroke-width="20" stroke-linejoin="round">{badge_shape}</g>'
        badge_fill = f'<g fill="#ffffff" stroke="#ffffff">{badge_shape}</g>'
    return f'''<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <title>{title}</title>
  <defs>
    <mask id="cut" maskUnits="userSpaceOnUse" x="0" y="0" width="256" height="256">
      <rect width="256" height="256" fill="#ffffff"/>
      <path d="{WAVE_PATH}" fill="none" stroke="#000000" stroke-width="42" stroke-linecap="round"/>
      {badge_gap}
    </mask>
    <mask id="cutbadge" maskUnits="userSpaceOnUse" x="0" y="0" width="256" height="256">
      <rect width="256" height="256" fill="#ffffff"/>
      {badge_gap}
    </mask>
  </defs>
  <path d="{A_PATH}" fill="none" stroke="#ffffff" stroke-width="34" stroke-linecap="round" stroke-linejoin="round" mask="url(#cut)"/>
  <path d="{WAVE_PATH}" fill="none" stroke="#ffffff" stroke-width="22" stroke-linecap="round" mask="url(#cutbadge)"/>
  {badge_fill}
</svg>
'''


def macos_app_icon_svg():
    return f'''<?xml version="1.0" encoding="UTF-8"?>
<!-- macOS app icon source. The mark matches ../../sunshine.svg. -->
<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 256 256">
  <title>Aurora macOS app icon</title>
  <desc>Aurora logo on a borderless night-sky tile.</desc>
  <defs>
    {GRADIENTS}
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="256" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#16182B"/>
      <stop offset="1" stop-color="#0B0C16"/>
    </linearGradient>
  </defs>
  <rect width="256" height="256" rx="52" fill="url(#tile)"/>
  {mark("translate(25.6 25.6) scale(0.8)")}
</svg>
'''


def render(svg, size):
    data = cairosvg.svg2png(bytestring=svg.encode(), output_width=size, output_height=size)
    return Image.open(io.BytesIO(data)).convert("RGBA")


def save_png(svg, path, size):
    render(svg, size).save(path)


def save_ico(svg, path, sizes=(16, 24, 32, 48, 64, 128, 256)):
    images = [render(svg, s) for s in sizes]
    images[-1].save(path, format="ICO", sizes=[(s, s) for s in sizes], append_images=images[:-1])


def dmg_background(path, width=953, height=504):
    """Night sky with soft aurora curtains, no text."""
    y, x = np.mgrid[0:height, 0:width].astype(np.float32)
    sky_top = np.array([22, 24, 43], np.float32)
    sky_bottom = np.array([9, 10, 20], np.float32)
    t = (y / height)[..., None]
    img = sky_top * (1 - t) + sky_bottom * t

    def curtain(center, amp, freq, phase, color, width_px, strength):
        nonlocal img
        cy = center + amp * np.sin(x / width * freq * 2 * np.pi + phase)
        # Tall soft glow above the band, short fade below it, like real aurora curtains.
        d = (y - cy) / np.where(y < cy, width_px * 1.6, width_px * 0.35)
        glow = np.exp(-d * d)
        rays = 0.75 + 0.25 * np.sin(x / 9.0 + phase * 3)
        img = img + glow[..., None] * rays[..., None] * np.array(color, np.float32) * strength

    curtain(height * 0.42, 38, 1.1, 0.4, (31, 224, 160), 70, 0.55)
    curtain(height * 0.33, 30, 1.6, 2.1, (31, 180, 234), 55, 0.45)
    curtain(height * 0.25, 24, 0.8, 4.0, (125, 91, 255), 60, 0.40)
    rng = np.random.default_rng(7)
    stars = rng.random((height, width)) > 0.9985
    img[stars] = np.maximum(img[stars], 200)
    out = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").filter(ImageFilter.GaussianBlur(0.6))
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
    save_ico(master, IMAGES / "sunshine.ico", sizes=(16, 24, 32, 48, 64, 128, 256))

    for state in ("playing", "pausing", "locked"):
        svg = logo_svg(f"Aurora ({state})", state)
        (IMAGES / f"sunshine-{state}.svg").write_text(svg)
        save_png(svg, IMAGES / f"sunshine-{state}.png", 256)
        save_png(svg, IMAGES / f"sunshine-{state}-45.png", 45)
        save_png(svg, IMAGES / f"sunshine-{state}-16.png", 16)
        save_ico(svg, IMAGES / f"sunshine-{state}.ico")

    tray = MACOS / "tray"
    (tray / "macos-tray-sunshine.svg").write_text(macos_tray_svg("Aurora macOS menu bar icon"))
    for state in ("playing", "pausing", "locked"):
        (tray / f"macos-tray-{state}.svg").write_text(macos_tray_svg(f"Aurora macOS menu bar icon ({state})", state))

    app_icon = macos_app_icon_svg()
    (MACOS / "sunshine-icon.svg").write_text(app_icon)
    icns(app_icon, MACOS / "build/sunshine.icns")
    dmg_background(MACOS / "build/sunshine-background-72dpi.jpg")


if __name__ == "__main__":
    main()
