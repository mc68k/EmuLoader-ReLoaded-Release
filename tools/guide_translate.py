#!/usr/bin/env python3
"""The user guide in other languages.

    guide_translate.py extract <out.tsv>          the guide's texts, numbered (1<TAB>text)
    guide_translate.py build <code> [out.html]    lang/guide/<code>.txt -> the guide in that language
    guide_translate.py check <code>               what's missing or doesn't match

docs/EmuLoader-ReLoaded-Guide.html is the source. A translation (lang/guide/<code>.txt) has two
lines for each text: the English, then "=" and the translation; a text that changed in the
guide no longer matches and is asked for again, the rest stays.

In a translation [[Menu Options]] is the program's own text in that language, from lang/<code>.ini:
the guide always calls a menu or a button what the program does. [[Section|Text]] takes it from one
section, for a text translated differently in different places.
"""
import html, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
GUIDE = os.path.join(ROOT, "docs", "EmuLoader-ReLoaded-Guide.html")
BLOCK = "nav|main|div|h[1-6]|p|ul|ol|li|table|thead|tbody|tr|td|th|figure|figcaption|pre|img|body|br"
TAG = re.compile(r"(<!--.*?-->|</?(?:%s)\b[^>]*>)" % BLOCK, re.S | re.I)


def source():
    """The guide without its developer parts (they aren't in releases)"""
    page = open(GUIDE, encoding="utf-8").read()
    return re.sub(r"[ \t]*<!-- (developer) -->.*?<!-- /\1 -->[ \t]*\n?", "", page, flags=re.S)


def split(page):
    """[(is a text, piece)]: joined together they are the page. A text has no block tags in it."""
    out = []
    i = page.index("<title>") + 7
    j = page.index("</title>")
    body = page.index("<body")
    out += [(False, page[:i]), (True, page[i:j]), (False, page[j:body])]
    pre = nav = False
    for part in TAG.split(page[body:]):
        if not part:
            continue
        if TAG.fullmatch(part):
            low = part.lower()
            if low.startswith("<pre"): pre = True
            elif low.startswith("</pre"): pre = False
            elif low.startswith("<nav"): nav = True
            elif low.startswith("</nav"): nav = False
            m = re.search(r'(alt=")([^"]*)(")', part)
            if low.startswith("<img") and m and m[2]:
                out += [(False, part[:m.start(2)]), (True, m[2]), (False, part[m.end(2):])]
            else:
                out.append((False, part))
            continue
        pieces = re.split(r"(<a [^>]*>|</a>|<b>|</b>)", part) if nav else [part]
        for p in pieces:
            lead = p[:len(p) - len(p.lstrip())]
            tail = p[len(p.rstrip()):] if p.strip() else ""
            text = p.strip()
            words = re.sub(r"<[^>]*>|&\w+;", " ", text)
            if text and not (nav and text.startswith("<")) and re.search(r"[A-Za-z]{2}", words):
                out += [(False, lead), (True, text), (False, tail)]
            else:
                out.append((False, p))
    return out


def norm(t):
    return t if "\n" in t and t.startswith("<code>") else " ".join(t.split()) # (<pre>: its lines as they are)


def texts(page):
    seen, out = set(), []
    for is_text, p in split(page):
        if is_text and norm(p) not in seen:
            seen.add(norm(p))
            out.append(norm(p))
    return out


def esc(t): return t.replace("\\", "\\\\").replace("\n", "\\n")
def unesc(t): return re.sub(r"\\(.)", lambda m: "\n" if m[1] == "n" else m[1], t)


def read(code):
    path = os.path.join(ROOT, "lang", "guide", code + ".txt")
    tr, key = {}, None
    for line in open(path, encoding="utf-8-sig").read().split("\n"): # (as src/app/GuideText.cpp reads it)
        if line.startswith("=") and key is not None:
            tr[key] = unesc(line[1:])
            key = None
        elif line and not line.startswith("#"):
            key = unesc(line)
    return tr


def program_texts(code):
    import make_language_template as m
    d, _ = m.read_lang(os.path.join(ROOT, "lang", code + ".ini"))
    clean = lambda t: re.sub(r"\(&\w\)|&", "", t).strip()
    by, count = {}, {}
    for sec, texts_ in d.items():
        for k, v in texts_.items():
            if v:
                by[(sec, clean(k))] = clean(v)
                n = count.setdefault(clean(k), {})
                n[clean(v)] = n.get(clean(v), 0) + (3 if sec == "Menus" else 1)
    for k, n in count.items():
        by[k] = max(n, key=n.get)
    if ("Menus", "About...") in by:  # the window, not a game's "About" (its page's heading)
        by["About"] = by[("Menus", "About...")].rstrip(".")
    return by


def fill(t, names, problems):
    def one(m):
        w = html.unescape(m[1])
        sec, _, text = w.rpartition("|")
        v = names.get((sec, text)) if sec else names.get(text)
        if v is None and text.endswith("..."):
            v = names.get(text[:-3])
        if v is None:
            problems.append("no such text in the program: [[%s]]" % w)
            return m[1]
        return html.escape(v.split("|")[0], quote=False)
    return re.sub(r"\[\[(.+?)\]\](?!\])", one, t)


def french(t):
    """The spaces French puts before : ; ? ! and inside « » don't break (code is left alone)"""
    out, code = [], 0
    for part in re.split(r"(<[^>]*>)", t):
        if part.startswith("<"):
            code += part.startswith(("<code", "<kbd")) - part.startswith(("</code", "</kbd"))
        elif not code:
            part = re.sub(r"(« |&laquo; )", lambda m: m[1][:-1] + "\u00a0", re.sub(r" (?=[:;?!%»]|&raquo;)", "\u00a0", part))
        out.append(part)
    return "".join(out)


def build(code):
    page = source()
    tr, names, problems, out = read(code), program_texts(code), [], []
    for is_text, p in split(page):
        if not is_text:
            out.append(p)
            continue
        t = tr.get(norm(p))
        if not t:
            if code != "en_GB":  # (it has only the texts spelt differently)
                problems.append("not translated: " + norm(p)[:90])
            out.append(p)
            continue
        v = fill(t, names, problems)
        if code == "fr":
            v = french(v)
        for what, rx in (("tags", r"</?(\w+)"), ("links", r'href="([^"]*)"'), ("images", r'src="([^"]*)"')):
            a, b = sorted(re.findall(rx, p)), sorted(re.findall(rx, v))
            if a != b:
                problems.append("%s differ in: %s\n      English %s\n      here    %s" % (what, norm(p)[:80],
                                [x for x in a if a.count(x) != b.count(x)], [x for x in b if a.count(x) != b.count(x)]))
        out.append(v)
    s = "".join(out)
    s = s.replace('<html lang="en">', '<html lang="%s"%s>' % (code.replace("_", "-"), ' dir="rtl"' if code in ("ar", "he", "fa", "ur") else ""), 1)
    return s, problems


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    what, arg = sys.argv[1:3]
    if what == "extract":
        page = source()
        assert "".join(p for _, p in split(page)) == page
        with open(arg, "w", encoding="utf-8") as f:
            for i, t in enumerate(texts(page), 1):
                f.write("%d\t%s\n" % (i, esc(t)))
        return
    s, problems = build(arg)
    if what == "build":
        path = sys.argv[3] if len(sys.argv) > 3 else arg + ".html"
        open(path, "w", encoding="utf-8").write(s)
    print("%s: %d problems" % (arg, len(problems)))
    for p in problems[:60]:
        print("   " + p)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
