"""Build the LightHub API reference and repair Doxygen 1.18 letter navigation."""

import re
import subprocess
from pathlib import Path


DOCS = Path(__file__).resolve().parent


def fix_index(page):
    source = page.read_text(encoding="utf-8")
    if "Doxygen 1.18.0" not in source:
        return
    # Split file-member indexes start with '_' on the unsuffixed page.
    # Doxygen's navigation menu is correct, but the per-page letter bar
    # assumes 'a' comes first and does not escape punctuation in anchors.
    text = re.sub(r'href="(globals(?:_defs|_func|_vars)?)__\.html#index__"',
                  r'href="\1.html#index__5F"', source)
    if text != source:
        text = text.replace('.html#index_a"', '_a.html#index_a"')
    text = text.replace('.html#index_~"', '.html#index__7E"')

    # Short, single-page lists have a letter bar but no section headings.
    for letter in set(re.findall(r'href="#index_([a-z])"', text)):
        if f'id="index_{letter}"' not in text:
            text = re.sub(f"<li>(?={letter})", f'<li id="index_{letter}">',
                          text, count=1, flags=re.IGNORECASE)
    if text != source:
        page.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    subprocess.run(["doxygen", "doxygen-docs/Doxyfile"], cwd=DOCS.parent, check=True)
    for pattern in ("globals*.html", "functions*.html"):
        for page in (DOCS / "html").glob(pattern):
            fix_index(page)
