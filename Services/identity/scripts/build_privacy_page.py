#!/usr/bin/env python3
"""Generate public/privacy.html from Docs/GooglePlay/PRIVACY_POLICY.md (the single source of truth).

Handles the subset used there: # headings, paragraphs, - lists, | tables |, **bold**, `code`,
[text](url) and bare https:// links. Run after editing the policy:
    python3 Services/identity/scripts/build_privacy_page.py
"""
import html
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[3]
SRC = ROOT / "Docs" / "GooglePlay" / "PRIVACY_POLICY.md"
OUT = ROOT / "Services" / "identity" / "public" / "privacy.html"


def inline(text: str) -> str:
    t = html.escape(text, quote=False)
    t = re.sub(r"`([^`]+)`", r"<code>\1</code>", t)
    t = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", t)
    t = re.sub(r"\*([^*]+)\*", r"<em>\1</em>", t)
    t = re.sub(r"\[([^\]]+)\]\((https://[^)\s]+)\)", r'<a href="\2">\1</a>', t)
    t = re.sub(r"(?<![\"'>])(https://[^\s<]+[^\s<.,)])", r'<a href="\1">\1</a>', t)
    return t


def convert(md: str) -> str:
    out, para, lst, table = [], [], [], []

    def flush():
        if para:
            out.append(f"<p>{inline(' '.join(para))}</p>")
            para.clear()
        if lst:
            out.append("<ul>" + "".join(f"<li>{inline(i)}</li>" for i in lst) + "</ul>")
            lst.clear()
        if table:
            rows = [r for r in table if not re.fullmatch(r"\|?\s*:?-{3,}.*", r)]
            cells = [[c.strip() for c in r.strip().strip("|").split("|")] for r in rows]
            head, body = cells[0], cells[1:]
            out.append("<table><thead><tr>" + "".join(f"<th>{inline(c)}</th>" for c in head) + "</tr></thead><tbody>"
                       + "".join("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>" for r in body)
                       + "</tbody></table>")
            table.clear()

    for line in md.splitlines():
        s = line.rstrip()
        if not s.strip():
            flush()
            continue
        m = re.match(r"^(#{1,3})\s+(.*)", s)
        if m:
            flush()
            n = len(m.group(1))
            out.append(f"<h{n}>{inline(m.group(2))}</h{n}>")
        elif s.lstrip().startswith("|"):
            if para or lst:
                flush()
            table.append(s.strip())
        elif re.match(r"^\s*-\s+", s):
            if para or table:
                flush()
            lst.append(re.sub(r"^\s*-\s+", "", s))
        else:
            if lst or table:
                flush()
            para.append(s.strip())
    flush()
    return "\n".join(out)


body = convert(SRC.read_text(encoding="utf-8"))
OUT.write_text(f"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ODYSSEY privacy policy</title>
  <link rel="stylesheet" href="/assets/delete-account.css">
  <link rel="stylesheet" href="/assets/privacy.css">
</head>
<body>
  <main>
    <p class="brand">ODYSSEY</p>
{body}
  </main>
</body>
</html>
""", encoding="utf-8")
print(f"wrote {OUT.relative_to(ROOT)}")
