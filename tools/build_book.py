"""Render the Traditional Chinese handbook into GitHub Pages' docs folder."""
import json
import re
import subprocess
from functools import cache
from html import escape, unescape
from pathlib import Path

from markdown_it import MarkdownIt

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / "docs"
REV = "57f5cf6476051a68525219dbef75d93a89b5b6f9"
REPO = "https://github.com/johnson931128/WUWACP"
MD = MarkdownIt("commonmark").enable("table")
PARTS = {1: "機器與指令", 5: "特權與記憶體", 10: "裝置與資料傳輸", 15: "載入與開機", 18: "操作與查考"}
CH = {}
INDEX = []
TRACES = {int(n): item for n, item in json.loads(
    (ROOT / "book/traces.json").read_text(encoding="utf8")).items()}
for path in sorted((ROOT / "book").glob("[0-9][0-9]-*.md")):
    title, lead, files, body = path.read_text(encoding="utf8").split("\n", 3)
    CH[int(path.name[:2])] = (path.stem + ".html", title, lead, files.split(), body)


def write(path, data):
    dest = SITE / path
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text("\n".join(line.rstrip() for line in data.splitlines()) + "\n" if data else "",
                    encoding="utf8", newline="\n")


@cache
def source(path):
    return subprocess.check_output(["git", "show", f"{REV}:{path}"], cwd=ROOT).decode().splitlines()


def link(path, label="", line="", end=""):
    suffix = f"#L{line}" if line else ""
    if end:
        suffix += f"-L{end}"
    return f'<a href="{REPO}/blob/{REV}/{path}{suffix}">{escape(label or path)}</a>'


def locate(path, key):
    for n, line in enumerate(source(path), 1):
        if key in line:
            return n
    raise ValueError((path, key))


def table(headers, rows):
    head = "".join(f"<th>{h}</th>" for h in headers)
    body = "\n".join("<tr>" + "".join(f"<td>{v}</td>" for v in row) + "</tr>" for row in rows)
    return f"<table><thead><tr>{head}</tr></thead><tbody>{body}</tbody></table>"


def reference(kind):
    if kind == "files":
        paths = subprocess.check_output(["git", "ls-tree", "-r", "--name-only", REV, "src", "include"],
                                        cwd=ROOT).decode().splitlines()
        return '<div class="files">' + "".join(map(link, paths)) + "</div>"
    if kind == "opcodes":
        dec, exe = "src/cpu/decoder.cpp", "src/cpu/executor.cpp"
        pairs = re.findall(r'case Opcode::(\w+):\s+return "([^"]+)";', "\n".join(source(dec)))
        rows = []
        for op, name in sorted(pairs, key=lambda pair: pair[1]):
            key = f"case Opcode::{op}:"
            rows.append([link(dec, name, locate(dec, key)), link(exe, op, locate(exe, key))])
        return table(["Mnemonic", "Opcode"], rows)
    if kind == "csrs":
        path = "include/wuwacp/cpu/csr.hpp"
        rows = []
        for name, addr in re.findall(r"uint16_t k(\w+)\s*=\s*(0x\w{3})u", "\n".join(source(path))):
            a = int(addr, 16)
            rows.append([addr.lower(), link(path, name.lower(), locate(path, "k" + name)),
                         "USHM"[a >> 8 & 3], "RO" if a >> 10 == 3 else "RW"])
        return table(["地址", "CSR", "最低權限", "編碼"], sorted(rows))
    if kind == "exceptions":
        path = "include/wuwacp/cpu/exception.hpp"
        codes = re.findall(r"^\s+(\w+)\s+= (\d+),", "\n".join(source(path)), re.M)
        return table(["Code", "ExceptionCode"], [(n, link(path, k, locate(path, k))) for k, n in codes])
    raise ValueError(kind)


def url(num, home=False):
    return ("book/" if home else "") + CH[num][0]


def diagram(home):
    nodes = [(2, 18, 48, "Hart", "執行指令"), (8, 202, 48, "MMU", "換算位址"),
             (7, 386, 48, "RAM", "存放程式資料"), (11, 18, 240, "CLINT", "計時與通知"),
             (10, 202, 240, "UART", "收發文字"), (13, 386, 240, "VirtIO", "讀寫磁碟"),
             (12, 202, 366, "PLIC", "選出中斷來源")]
    items = ""
    for n, x, y, label, sub in nodes:
        items += f'''<a href="{url(n, home)}" transform="translate({x} {y})">
<rect width="146" height="70" rx="7"/><text x="73" y="30">{label}</text>
<text x="73" y="53" class="sub">{sub}</text></a>'''
    return f'''<figure><svg viewBox="0 0 550 462" aria-label="Firmware 模式硬體接線，點選方塊閱讀對應章節">
<defs><pattern id="grid" width="16" height="16" patternUnits="userSpaceOnUse"><circle cx="2" cy="2" r="1" fill="#375062"/></pattern></defs>
<rect width="550" height="462" fill="url(#grid)"/>
<text x="22" y="28" class="sub" style="text-anchor:start">FIG. 01  /  FIRMWARE MODE</text>
<path d="M164 83H202M275 118V166M459 118V166M91 208V240M275 208V240M459 208V240M368 208V342H323V366" stroke="#69dfbc"/>
<a href="{url(7, home)}"><rect x="18" y="166" width="514" height="42" rx="6" style="fill:#8ce5c9"/><text x="275" y="194" style="fill:#102738">匯流排　Bus</text></a>
<path d="M275 310V366M459 310V401H348M202 401H7V83H18M91 275H7" stroke="#ffc184" stroke-dasharray="6 4"/>
{items}<text x="104" y="346" class="sub" style="fill:#ffc184">↑ 中斷</text></svg>
<figcaption>點選方塊看它怎麼運作。實線是處理器讀寫資料的路徑，虛線是裝置提醒處理器有事待辦的路徑。</figcaption></figure>'''


def block(line):
    kind, _, data = line[1:].partition(" ")
    if kind == "src":
        path, key, count = data.split("|")
        start = locate(path, key)
        end = min(len(source(path)), start + int(count) - 1)
        code = escape("\n".join(source(path)[start-1:end]))
        caption = link(path, f"{path}  L{start}–{end} ↗", start, end)
        return f'<div class="source">{caption}<pre><code>{code}</code></pre></div>'
    if kind == "widget":
        return f'<div class="widget" data-kind="{data}" hidden></div>'
    if kind == "map":
        return diagram(False)
    if kind == "flow":
        return '<ol class="flow">' + "".join(f"<li>{escape(s)}</li>" for s in data.split("|")) + "</ol>"
    if kind == "answer":
        return f'<details><summary>展開解答</summary>{MD.render(data)}</details>'
    return reference(kind)


def directory(current):
    out = ""
    for n, (_, title, lead, _, _) in CH.items():
        if n in PARTS:
            if n > 1:
                out += "</section>"
            out += f'<section><h2>{PARTS[n]}</h2>'
        desc = "" if current else f"<small>{lead}</small>"
        active = ' aria-current="page"' if n == current else ""
        out += f'<a{active} href="{url(n, not current)}"><b>{n:02}</b><span>{title}{desc}</span></a>\n'
    return out + "</section>"


def walkthrough(n):
    item = TRACES[n]
    data = escape(json.dumps(item, ensure_ascii=False), quote=True)
    summary = ""
    for option, tail in item.get("paths", {"": []}).items():
        rows = ""
        for step in item["start"] + tail:
            a, b, label, explanation, changes, *kind = step
            assert a != b and item["nodes"][a] and item["nodes"][b]
            assert all(item["nodes"][int(k)] for k in changes)
            rows += f"<li><strong>{escape(label)}</strong>　{escape(explanation)}</li>\n"
        summary += f"<b>{escape(option)}</b><ol>{rows}</ol>"
    return f'''<section class="trace" id="trace" data-trace="{data}">
<h3>{escape(item["title"])}</h3><p>{escape(item["hint"])}</p>
<details><summary>閱讀完整步驟</summary>{summary}</details></section>'''


def shell(n, content):
    base = "../" if n else ""
    title = (CH[n][1] + " · " if n else "") + "WUWACP 架構與實作"
    menu = '<button id="menu" aria-expanded="false">目錄</button>' if n else ""
    player = '<script defer src="../assets/trace.js"></script>' if n in TRACES else ""
    return f'''<!doctype html>
<html lang="zh-Hant"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<link rel="icon" href="{base}assets/wuwacp-logo.svg">
<link rel="stylesheet" href="{base}assets/book.css">
<link rel="stylesheet" href="{base}assets/trace.css">{player}
<script defer src="{base}assets/search.js"></script><script defer src="{base}assets/book.js"></script>
</head><body data-base="{base}">
<header><nav>{menu}<a class="brand" href="{base}index.html"><img width="36" height="36" alt="" src="{base}assets/wuwacp-logo.svg">WUWACP</a>
<a class="chapters" href="{base}index.html#contents">全書目錄</a>
<button id="find">搜尋全書 <kbd>/</kbd></button><a href="{REPO}">GitHub ↗</a></nav></header>
<dialog><form method="dialog"><input type="search" aria-label="搜尋" placeholder="輸入關鍵字，例如 UART 或頁表" autofocus><button>關閉</button></form><div id="results"></div></dialog>
{content}
<footer>WUWACP　／　RV64 全系統模擬器　 ·　<a href="{REPO}/tree/{REV}">原始碼 {REV[:7]} ↗</a></footer>
</body></html>'''


def chapter(n):
    file, title, lead, files, body = CH[n]
    toc, html = "", ""
    intro, detail = body.split("\n@deeper\n")
    sections = re.split(r"^## ", intro, flags=re.M)[1:]
    # Keep existing links to the technical sections stable.
    for i, section in enumerate(sections + re.split(r"^## ", detail, flags=re.M)[1:], 1):
        heading, rest = section.split("\n", 1)
        anchor = f"intro{i}" if i <= len(sections) else f"s{i - len(sections)}"
        if anchor == "s1":
            if n in TRACES:
                html += walkthrough(n)
                toc += '<a href="#trace">▶ 互動圖解</a>'
                INDEX.append([url(n, True) + "#trace", f"{n:02}  {title}", "互動圖解",
                              TRACES[n]["title"] + " " + TRACES[n]["hint"]])
            next_read = (f'<a href="{url(n+1)}">接著讀第 {n+1} 章　{CH[n+1][1]} →</a>'
                         if n+1 in CH else '<a href="../index.html#contents">回全書目錄 →</a>')
            html += f'<nav class="continue">{next_read}<a href="#s1">深入本章規格 ↓</a></nav>\n'
            toc += '<b>深入閱讀</b>'
        toc += f'<a href="#{anchor}">{heading}</a>'
        rendered = "".join(block(x.strip()) if x.startswith("@") else MD.render(x)
                           for x in re.split(r"(^@.*$)", rest, flags=re.M))
        rendered = rendered.replace("<table>", '<div class="scroll"><table>').replace("</table>", "</table></div>")
        html += f'<h2 id="{anchor}"><a href="#{anchor}">{heading}</a></h2>\n{rendered}\n'
        plain = unescape(re.sub("<[^>]+>", " ", rendered))
        INDEX.append([url(n, True) + "#" + anchor, f"{n:02}  {title}", heading, " ".join(plain.split())])
    for path in files:
        source(path)
    refs = "".join(link(p) for p in files)
    pager = "".join(f'<a href="{url(m)}">{arrow} {CH[m][1]}</a>'
                    for m, arrow in [(n-1, "←"), (n+1, "→")] if m in CH)
    part = PARTS[max(k for k in PARTS if k <= n)]
    jump = '<a class="watch" href="#trace">▶ 逐步看圖解</a>' if n in TRACES else ""
    write("book/" + file, shell(n, f'''<div class="reader">
<aside>{directory(n)}</aside><main><article>
<div class="label">CHAPTER {n:02}　 /　 {part}</div><h1>{title}</h1><p class="lead">{lead}</p>{jump}
{html}<h2 id="sources">延伸閱讀與原始碼</h2><div class="files">{refs}</div>
<nav class="pager">{pager}</nav></article></main>
<nav class="toc"><b>本章內容</b>{toc}<a href="#sources">原始碼</a></nav></div>'''))


if __name__ == "__main__":
    for number in CH:
        chapter(number)
    write("assets/search.js", "const handbook = " + json.dumps(INDEX, ensure_ascii=False, indent=1) + ";")
    write(".nojekyll", "")
    gallery = "".join(f'<a href="{url(n, True)}#trace"><b>{n:02}</b> {escape(t["title"])}</a>'
                      for n, t in TRACES.items())
    write("index.html", shell(0, f'''<main class="home">
<div class="hero"><section><div class="label">WUWACP　 /　 RV64 SYSTEM EMULATOR</div>
<h1>RISC-V 全系統模擬器<br><em>架構與實作</em></h1>
<p class="lead">一個程式怎麼變成一台電腦？從螢幕上的第一個 A 開始，跟著資料走過處理器、記憶體和磁碟，直到 WUWAOS 開機。</p>
<a class="start" href="{url(1, True)}">從零開始讀　→</a><a href="#animations">▶ 看互動圖解</a>
</section>{diagram(True)}</div>
<section class="guide"><h2>第一次讀電腦架構？</h2>
<p>不用先學程式設計。每章前半用例子說明，讀到「接著讀」就能前往下一章。想知道每個數字怎麼來，再往下讀規格和程式碼。</p>
<a href="{url(2, True)}">CPU 怎麼算出 42？</a>
<a href="{url(7, True)}#trace">跟著 A 看整機接線 →</a>
<a href="{url(10, True)}">按鍵後，字跑去哪裡？</a>
<a href="{url(19, True)}">怎麼自己開機試一次？</a></section>
<section id="animations"><h2>互動圖解</h2><p>按「下一步」跟著箭頭走，也可以自動播放。部分圖解能切換條件，看看哪一步會改變。</p>
<div class="gallery">{gallery}</div></section>
<div id="contents"><h2>全書目錄</h2><span>05 篇　 /　 {len(CH)} 章　 ·　 版本 {REV[:7]}</span></div>
<div class="directory">{directory(0)}</div></main>'''))
    print(f"Generated {len(CH)} chapters, {len(INDEX)} searchable sections.")
