"""docs/INSTRUCTION.md -> PDF через Edge без окна.

    python tools/make_instruction.py <выходной.pdf>

Разбирается только то, что есть в инструкции: заголовки, абзацы, списки,
картинка, `код` и ссылки.
"""
import html
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EDGE = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Microsoft/Edge/Application/msedge.exe"

STYLE = """
@font-face { font-family: Plex; font-weight: 400; src: url('FONTS/PlexSans-Regular.ttf'); }
@font-face { font-family: Plex; font-weight: 500 700; src: url('FONTS/PlexSans-Medium.ttf'); }
@font-face { font-family: Mono; src: url('FONTS/JetBrainsMono-Regular.ttf'); }
@page { size: A4; margin: 16mm 15mm 18mm;
        @bottom-right { content: counter(page); font: 9pt Plex; color: #5a6172; } }
* { box-sizing: border-box; }
body { margin: 0; color: #141821; font: 10.5pt/1.5 Plex, 'Segoe UI', sans-serif; }
header { display: flex; gap: 14px; align-items: center; border-bottom: 1px solid #dfe3ec; padding-bottom: 14px; }
header img { width: 44px; height: 44px; }
h1 { font-size: 22pt; line-height: 1.15; margin: 0; }
.version { color: #5a6172; margin: 0; }
h2 { font-size: 15pt; margin: 22px 0 8px; break-after: avoid; }
h3 { font-size: 11.5pt; margin: 14px 0 4px; break-after: avoid; }
p { margin: 7px 0; }
.intro { break-after: avoid; }
ul { margin: 6px 0; padding-left: 18px; }
li { margin: 3px 0; break-inside: avoid; }
ul li::marker { color: #2f55e0; }
ol.steps { list-style: none; padding: 0; counter-reset: step; }
ol.steps > li { counter-increment: step; position: relative; padding-left: 32px; margin: 8px 0; }
ol.steps > li::before { content: counter(step); position: absolute; left: 0; top: 0; width: 20px; height: 20px;
    border-radius: 6px; background: #2f55e0; color: #fff; font-size: 9pt; font-weight: 700; text-align: center; line-height: 20px; }
nav { background: #f1f3fa; border-radius: 10px; padding: 10px 16px; margin: 16px 0; }
nav ol { columns: 2; margin: 0; padding-left: 20px; }
figure { margin: 12px 0; break-inside: avoid; }
figure img { width: 100%; border-radius: 8px; display: block; }
code { font: 9pt Mono, Consolas, monospace; background: #eef0f6; border-radius: 4px; padding: 1px 4px; }
a { color: #2f55e0; text-decoration: none; }
"""


def inline(text):
    text = html.escape(text, quote=False)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    return re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', text)


def convert(markdown):
    lines = markdown.splitlines()
    title = lines.pop(0).lstrip("# ")
    while lines and not lines[0].strip():
        lines.pop(0)
    version = lines.pop(0)
    mark = (ROOT / "assets/mark.svg").as_uri()
    out = [f'<header><img src="{mark}" alt=""><div><h1>{inline(title)}</h1>'
           f'<p class="version">{inline(version)}</p></div></header>']
    open_list = None
    contents = False

    def close():
        nonlocal open_list, contents
        if open_list:
            out.append(f"</{open_list}>" + ("</nav>" if contents else ""))
            open_list, contents = None, False

    for line in lines:
        line = line.rstrip()
        if not line:
            close()
        elif line == "Разделы:":
            close()
            contents = True
        elif heading := re.match(r"(#{2,3}) (.+)", line):
            close()
            level = len(heading[1])
            out.append(f"<h{level}>{inline(heading[2])}</h{level}>")
        elif image := re.match(r"!\[([^\]]*)\]\(([^)]+)\)$", line):
            close()
            source = (ROOT / "docs" / image[2]).as_uri()
            out.append(f'<figure><img src="{source}" alt="{html.escape(image[1])}"></figure>')
        elif item := re.match(r"(- |\d+\. )(.+)", line):
            kind = "ul" if item[1] == "- " else "ol"
            if open_list != kind:
                if open_list:
                    close()
                if kind == "ul":
                    out.append("<ul>")
                else:
                    out.append("<nav><ol>" if contents else '<ol class="steps">')
                open_list = kind
            out.append(f"<li>{inline(item[2])}</li>")
        else:
            close()
            css = ' class="intro"' if line.endswith(":") else ""
            out.append(f"<p{css}>{inline(line)}</p>")
    close()
    style = STYLE.replace("FONTS", (ROOT / "assets/fonts").as_uri())
    return (f'<!doctype html><html lang="ru"><head><meta charset="utf-8"><title>{html.escape(title)}</title>'
            f"<style>{style}</style></head><body>{''.join(out)}</body></html>")


def main():
    pdf = Path(sys.argv[1]).resolve()
    pdf.parent.mkdir(parents=True, exist_ok=True)
    pdf.unlink(missing_ok=True)
    markdown = (ROOT / "docs/INSTRUCTION.md").read_text(encoding="utf-8-sig")
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temp:
        page = Path(temp) / "instruction.html"
        page.write_text(convert(markdown), encoding="utf-8")
        subprocess.run([str(EDGE), "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                        "--allow-file-access-from-files", f"--user-data-dir={Path(temp) / 'edge'}",
                        f"--print-to-pdf={pdf}", page.as_uri()],
                       check=True, timeout=120, capture_output=True)
    if not pdf.exists():
        sys.exit(f"Edge не создал {pdf}")


if __name__ == "__main__":
    main()
