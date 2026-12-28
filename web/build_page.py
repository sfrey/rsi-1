#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The page, from web/index.html and build/rsi.wasm. Run web/build_wasm.sh, which calls this.

  build/rsi-1.html   one file that needs nothing else
  site/              the same page as a website that can be installed as an app and works offline (GitHub Pages)

RSI_HOME: where Copy link points when the page has no web address of its own."""
import base64, hashlib, json, os, pathlib, shutil, sys

sys.dont_write_bytecode = True
import fw_zip

ROOT = pathlib.Path(__file__).resolve().parent.parent
WEB, SITE = ROOT / "web", ROOT / "site"
HOME = "https://sfrey.github.io/rsi-1/"
FWURL = "https://github.com/sfrey/rsi-1/raw/main/download/rsi-fm1.fwsc"
ABOUT = "A synth that writes songs by rewriting them, and rewrites the editor that does the rewriting."


def b64(p):
    return base64.b64encode(p.read_bytes()).decode()


def page(head, sw, home):
    icon = (WEB / "icons/icon.svg").read_text().replace("\n", "")
    parts = {"HEAD": head, "SW": sw, "HOME": home, "FWURL": FWURL, "FWVER": fw_zip.VERSION,
             "ICON": icon.replace("<svg ", '<svg aria-hidden="true" ', 1),
             "FONT": b64(WEB / "vendor/gabarito.woff2"), "WASM": b64(ROOT / "build/rsi.wasm"),
             "FW": base64.b64encode(fw_zip.pack()).decode(), "LAME": (WEB / "vendor/lame.min.js").read_text()}
    h = (WEB / "index.html").read_text()
    for k, v in parts.items():
        if f"@@{k}@@" not in h:
            raise SystemExit(f"web/index.html has no @@{k}@@")
        h = h.replace(f"@@{k}@@", v)
    return h


def main():
    one = page(f'<link rel="icon" href="data:image/svg+xml;base64,{b64(WEB / "icons/icon.svg")}">', "", os.environ.get("RSI_HOME", HOME))
    (ROOT / "build/rsi-1.html").write_text(one)
    shutil.rmtree(SITE, ignore_errors=True)
    shutil.copytree(WEB / "icons", SITE / "icons")
    card = HOME + "icons/social-card.png"
    head = "\n".join(['<link rel="icon" href="icons/icon.svg" type="image/svg+xml">', '<link rel="apple-touch-icon" href="icons/apple-touch-icon.png">',
                      '<link rel="manifest" href="manifest.webmanifest">', '<meta name="apple-mobile-web-app-title" content="RSI-1">',
                      f'<link rel="canonical" href="{HOME}">', '<meta property="og:type" content="website">', f'<meta property="og:url" content="{HOME}">',
                      '<meta property="og:title" content="RSI-1: a synth that improves itself">', f'<meta property="og:description" content="{ABOUT}">',
                      f'<meta property="og:image" content="{card}">', '<meta property="og:image:width" content="1200">', '<meta property="og:image:height" content="630">',
                      '<meta property="og:image:alt" content="The RSI-1 icon, wavy growth rings on deep green, beside its name.">', '<meta name="twitter:card" content="summary_large_image">'])
    html = page(head, "if('serviceWorker'in navigator)navigator.serviceWorker.register('sw.js').catch(()=>{});\n", HOME)
    (SITE / "index.html").write_text(html)
    (SITE / "manifest.webmanifest").write_text(json.dumps({
        "id": "./", "name": "RSI-1 song synth", "short_name": "RSI-1", "description": ABOUT, "lang": "en", "start_url": "./", "scope": "./",
        "display": "standalone", "background_color": "#092a1f", "theme_color": "#092a1f", "categories": ["music", "entertainment"],
        "icons": [{"src": "icons/icon-192.png", "sizes": "192x192", "type": "image/png"}, {"src": "icons/icon-512.png", "sizes": "512x512", "type": "image/png"},
                  {"src": "icons/icon.svg", "sizes": "any", "type": "image/svg+xml"},
                  {"src": "icons/maskable-512.png", "sizes": "512x512", "type": "image/png", "purpose": "maskable"}]}, indent=2) + "\n")
    (SITE / "sw.js").write_text((WEB / "sw.js").read_text().replace("@@BUILD@@", hashlib.sha256(html.encode()).hexdigest()[:12]))
    (SITE / ".nojekyll").write_text("")
    print("page", len(one) // 1000, "KB, site/", sum(f.stat().st_size for f in SITE.rglob("*") if f.is_file()) // 1000, "KB")


if __name__ == "__main__":
    main()
