"""The GDK's site: its pages are markdown files in pages/ beside this script, made
into html pages that show them with marked.js (the copy of valentsys.site).

    python make_site.py                 (writes public/ beside this script)
    python make_site.py docs            (writes docs/, which GitHub Pages can serve)
    python make_site.py --from-manual   (makes the pages from GDK_API.md, one folder up, once:
                                         a page that is there already is left as it is)

The pages:
    pages/menu.md      the sidebar: "## " a group, "- [Title](page.md)" its pages, in order
    pages/index.md     the start page
    pages/<page>.md    the others; the first "# " line is the page's title
    pages/img/         their pictures

Links between pages are to the .md files ([Materials](materials.md#some-heading)),
so they also work where the markdown itself is shown. A paragraph of nothing but
links becomes a row of buttons, and a list whose items start with a bold link
becomes cards. Every function in a table's first column gets an anchor, and all of
them are listed on functions.html (made here, not a page to edit) with a filter.

Plain Python, nothing to install. The pages need no server: the markdown is in
each html page, so public/index.html opens from the disk as well.
"""

import html
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = os.path.join(HERE, "pages")
MANUAL = os.path.join(HERE, "..", "GDK_API.md")
COPIED = ["marked.min.js", "logo.svg", "icon.svg"]  # (beside this script, into the site as they are)

FUNC = re.compile(r"^`([^`]*?\b((?:gdk::)?[A-Za-z_][\w:]*)\s*\([^`]*\))`")


def slug(text):
    """A heading's anchor (site.js makes the same)."""
    s = re.sub(r"[^a-z0-9 -]", "", text.lower()).strip()
    return re.sub(r"[ ]+", "-", s)


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n")


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


# --- the pages from the manual (once) -------------------------------------------------

# the site speaks of the GDK, not of a language, and has no examples until they are
# reworked: the manual's words that do
REWORDS = [
    ("GDK is a C/C++ facade over the Rastodon engine.", "The GDK is a layer of plain functions over the Rastodon engine."),
    ("for the full C++ API.", "for the full API."),
    ("**C++ API:** ", "**Namespaces:** "),
    (" (C++)", ""),
    ("For runnable examples see [Samples program](#samples-program).\n", ""),
    ("// samples-style: kinematic", "// kinematic"),
    (" Samples use this to run a per-frame tick function in the loop body instead of a delegate.", ""),
]
CUTS = [
    r"### Physics example\n\nFrom `gdk_physics_lab`:\n\n```cpp\n.*?\n```\n\n",
    r"The example `gameplay/gdk_fluid` has both kinds:[^\n]*\n\n",
    r"See `gameplay/gdk_physics_lab/physics_lab.cpp`[^\n]*\n\n",
]
LEFT_OUT = ["Contents", "Samples program"]

MENU = [
    ("Start", ["Application lifecycle", "Init config", "Loop delegate", "Scene updates",
               "Input", "Camera", "User interface", "Cube example"]),
    ("Scene", ["Objects", "Scene object search", "Meshes", "Materials", "Textures", "M3D loading notes",
               "Animation", "Asset resources"]),
    ("Rendering", ["Render passes", "Shaders", "Lights", "Visibility rooms and portals",
                   "Visual effects", "Debug draw"]),
    ("Motion", ["Collision", "Physics", "Splines", "Path followers", "Nav meshes"]),
    ("Data", ["Object graphs", "Object graph file format", "Object links", "Math helpers"]),
    ("Sound", ["Sound"]),
]

CARDS = {
    "Start": "A first game, the window, the frame loop and input, and what the player sees: the camera and the user interface.",
    "Scene": "Objects, meshes, materials, textures, M3D models and animation.",
    "Rendering": "Render passes, shaders, lights, rooms and portals, particles and decals.",
    "Motion": "Collision, rigid bodies and joints, splines, path followers and nav meshes.",
    "Data": "Object graphs, links between objects, math helpers.",
    "Sound": "Sounds and music from ogg and mp3 files: volumes, fades and pitch.",
}

INDEX = """# Rastodon GDK

The **GDK**, the Game Development Kit of the Rastodon engine: make games with plain functions.

One header, `gdk/gdk.h`, with functions that take and give whole numbers for the things in the world.
Create an object, give it a mesh and a material, light it, move it, let physics push it. The engine
draws it with deferred lighting, shadows and a sky.

The GDK is inspired by projects like [Dark GDK](https://en.wikipedia.org/wiki/The_Game_Creators): a game is plain function calls on objects you refer to by integer handles, with no framework to learn first.

[Start with the manual](application-lifecycle.md) [All functions](functions.md)

## What is open

The GDK is open: its headers, this manual and this site. The Rastodon engine under it is closed
source for now and comes as built libraries; it may become open source later.

## What is in it

%(cards)s

## Good for AI agents

The GDK works well with AI coding agents, for a few plain reasons:

- **It is small and all in one place.** The whole GDK is one header and one manual. An agent can read all of it before it writes a line, instead of guessing.
- **Objects are integer handles.** A model, a light, a texture is an `int` you get back and pass on. There are no classes to build up, no ownership and no lifetimes to get wrong.
- **The names say what they do.** `positionObject`, `setLightColor`, `loadMesh`: an agent can find the function it needs by its name, and a person can read what the agent wrote.
- **The data is text.** Asset lists, materials, render pipelines and scenes are JSON, and shaders are text files. An agent can read and change them like code.
- **It runs from the command line, and says what went wrong.** A game is built and started with ordinary commands, and a mistake ends up in the log in words. An agent can try its own work and fix it.

## About the manual

%(preface)s
"""


def prose_gdk(text):
    """"gdk" in the text (not in code) as GDK, the Game Development Kit."""
    out = []
    for i, part in enumerate(re.split(r"(```.*?```|`[^`\n]*`)", text, flags=re.S)):
        if i % 2 == 0:
            part = re.sub(r"(?<![\w/.\-])gdk(?![\w/.:\-])", "GDK", part)
        out.append(part)
    return "".join(out)


def from_manual():
    manual = read(MANUAL)
    for old, new in REWORDS:
        manual = manual.replace(old, new)
    for cut in CUTS:
        manual = re.sub(cut, "", manual, flags=re.S)
    manual = prose_gdk(manual)

    intro, sections, cur = [], [], None
    for line in manual.split("\n"):
        if line.startswith("## "):
            cur = [line[3:].strip(), []]
            sections.append(cur)
        elif cur is None:
            intro.append(line)
        else:
            cur[1].append(line)
    sections = [s for s in sections if s[0] not in LEFT_OUT]

    # where each heading is, for the manual's links (#heading)
    where = {}
    for title, lines in sections:
        where[slug(title)] = slug(title) + ".md"
        for line in lines:
            m = re.match(r"^#{3,4} (.*)$", line.strip())
            if m:
                where[slug(m.group(1))] = slug(title) + ".md#" + slug(m.group(1))

    def links(text):
        def a(m):
            target = where.get(m.group(2))
            return "[%s](%s)" % (m.group(1), target) if target else m.group(1)
        text = re.sub(r"\[([^\]]+)\]\(#([^)]+)\)", a, text)
        return re.sub(r"\[([^\]]+)\]\((?:\.\./)[^)]+\)", r"\1", text)  # (files of the repository)

    os.makedirs(PAGES, exist_ok=True)
    made = []

    def page(name, text):
        path = os.path.join(PAGES, name)
        if os.path.exists(path):
            return
        write(path, text.rstrip("\n") + "\n")
        made.append(name)

    for title, lines in sections:
        while lines and (not lines[-1].strip() or re.match(r"^-{3,}$", lines[-1].strip())):
            lines.pop()
        page(slug(title) + ".md", "# %s\n%s" % (title, links("\n".join(lines))))

    titles = [t for t, _ in sections]
    menu, used = [], set()
    for group, names in MENU:
        names = [n for n in names if n in titles]
        used.update(names)
        menu.append("## %s\n\n%s" % (group, "\n".join("- [%s](%s.md)" % (n, slug(n)) for n in names)))
    rest = [t for t in titles if t not in used]
    if rest:
        menu.append("## More\n\n" + "\n".join("- [%s](%s.md)" % (n, slug(n)) for n in rest))
    page("menu.md", "\n\n".join(menu))

    cards = "\n".join("- **[%s](%s.md)** %s" % (g, slug(next(n for n in names if n in titles)), CARDS[g])
                      for g, names in MENU if any(n in titles for n in names))
    preface = [l for l in intro if not l.startswith("# ") and not re.match(r"^- \[", l.strip())]
    page("index.md", INDEX % {"cards": cards, "preface": links("\n".join(preface).strip())})
    print("%s: %d pages made%s" % (PAGES, len(made), (": " + ", ".join(made)) if made else " (all were there)"))


# --- the site -------------------------------------------------------------------------


class Page:
    def __init__(self, name):
        self.name = name  # (without .md)
        self.text = read(os.path.join(PAGES, name + ".md"))
        m = re.search(r"^# (.+)$", self.text, flags=re.M)
        self.title = m.group(1).strip() if m else name
        self.html = name + ".html"
        self.subheads = [(slug(h), h) for h in re.findall(r"^### (.+)$", self.text, flags=re.M)]
        self.functions = []  # (name, signature, what it does, anchor)
        seen = set()
        for line in self.text.split("\n"):
            if not line.startswith("|"):
                continue
            cells = [c.strip() for c in re.split(r"(?<!\\)\|", line.strip().strip("|"))]
            fm = FUNC.match(cells[0])
            if not fm:
                continue
            anchor = "f-" + re.sub(r"[^\w]+", "-", fm.group(2)).strip("-")
            while anchor in seen:
                anchor += "-"
            seen.add(anchor)
            self.functions.append((fm.group(2), fm.group(1), cells[1] if len(cells) > 1 else "", anchor))


def read_menu():
    groups = []
    for line in read(os.path.join(PAGES, "menu.md")).split("\n"):
        if line.startswith("## "):
            groups.append((line[3:].strip(), []))
        m = re.match(r"^\s*[-*] \[[^\]]*\]\(([\w-]+)\.md\)", line)
        if m and groups:
            groups[-1][1].append(m.group(1))
    return groups


def sidebar(groups, pages, current):
    out = ['<nav class="side"><input id="q" type="search" placeholder="Find a function" autocomplete="off">',
           '<div id="hits"></div>',
           '<p class="grp"><a href="index.html"%s>Home</a> &middot; <a href="functions.html"%s>All functions</a></p>'
           % tuple(' class="on"' if current == f else "" for f in ("index", "functions"))]
    for group, names in groups:
        out.append("<h4>%s</h4><ul>" % html.escape(group))
        for n in names:
            if n in pages:
                out.append('<li><a href="%s.html"%s>%s</a></li>' % (n, ' class="on"' if n == current else "",
                                                                    html.escape(pages[n].title)))
        out.append("</ul>")
    out.append("</nav>")
    return "\n".join(out)


def frame(title, side, markdown, extra="", toc="", anchors=None):
    return """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%(title)s</title>
<link rel="icon" href="icon.svg">
<link rel="stylesheet" href="style.css">
<script>try{document.documentElement.dataset.theme=localStorage.getItem('gdk-theme')||'rastodon'}catch(e){}</script>
<noscript><style>.md-src{display:block}</style></noscript>
</head>
<body>
<header><a class="brand" href="index.html"><img src="logo.svg" alt="Rastodon GDK"></a>
<span class="tag">The GDK: the Game Development Kit of the Rastodon engine</span>
<a class="gh" href="https://github.com/raster-realms/Rastodon-Game-Development-Kit" title="The GDK on GitHub"><svg viewBox="0 0 16 16" width="20" height="20" aria-hidden="true"><path fill="currentColor" d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z"/></svg><span>GitHub</span></a>
<button class="menu" aria-label="Contents" onclick="document.body.classList.toggle('open')">&#9776;</button></header>
<div class="wrap">
%(side)s
<main>
<div id="md-doc"><pre class="md-src">%(md)s</pre></div>
%(extra)s
%(foot)s
</main>
%(toc)s
</div>
<script>var GDK_ANCHORS = %(anchors)s;</script>
<script src="marked.min.js"></script>
<script src="site.js"></script>
</body>
</html>
""" % {"title": html.escape(title), "side": side, "md": html.escape(markdown, quote=False), "extra": extra,
       "foot": FOOT, "toc": toc, "anchors": json.dumps(anchors or {})}


def toc(page):
    if len(page.subheads) < 2:
        return ""
    items = "".join('<li><a href="#%s">%s</a></li>' % (a, html.escape(re.sub(r"[`*]", "", h))) for a, h in page.subheads)
    return '<aside class="toc"><h4>On this page</h4><ul>%s</ul></aside>' % items


def build(out):
    if not os.path.exists(os.path.join(PAGES, "menu.md")):
        sys.exit("no pages in %s: make them with --from-manual" % PAGES)
    pages = {}
    for f in sorted(os.listdir(PAGES)):
        if f.endswith(".md") and f != "menu.md":
            pages[f[:-3]] = Page(f[:-3])
    groups = read_menu()
    listed = [n for _, names in groups for n in names if n in pages]
    rest = [n for n in pages if n not in listed and n != "index"]
    if rest:
        groups.append(("More", rest))
        listed += rest

    os.makedirs(out, exist_ok=True)
    for i, n in enumerate(listed):
        p = pages[n]
        prev = pages[listed[i - 1]] if i > 0 else None
        nxt = pages[listed[i + 1]] if i + 1 < len(listed) else None
        pager = '<p class="cta pager">%s%s</p>' % (
            '<a class="btn ghost" href="%s">&larr; %s</a>' % (prev.html, html.escape(prev.title)) if prev else "",
            '<a class="btn ghost" href="%s">%s &rarr;</a>' % (nxt.html, html.escape(nxt.title)) if nxt else "")
        anchors = {sig: a for _, sig, _, a in p.functions}
        write(os.path.join(out, p.html), frame(p.title + " - Rastodon GDK", sidebar(groups, pages, n), p.text,
                                               pager, toc(p), anchors))
    if "index" in pages:
        write(os.path.join(out, "index.html"),
              frame("Rastodon GDK - the Game Development Kit", sidebar(groups, pages, "index"), pages["index"].text))

    # every function: made here (from the pages' tables), not a page to edit
    every = sorted(((name, sig, what, p, a) for p in pages.values() for name, sig, what, a in p.functions),
                   key=lambda f: f[0].replace("gdk::", "").lower())
    rows = ["| Function | What it does | Section |", "|---|---|---|"]
    for name, sig, what, p, a in every:
        rows.append("| [`%s`](%s.md#%s) | %s | [%s](%s.md) |" % (sig, p.name, a, what, p.title, p.name))
    filt = ('<div class="filter"><input id="filter" type="search" placeholder="Filter by name or text" '
            'autocomplete="off"><span><b id="count">%d</b> functions</span></div>' % len(every))
    md = "# All functions\n\n" + "\n".join(rows) + "\n"
    write(os.path.join(out, "functions.html"),
          frame("All functions - Rastodon GDK", sidebar(groups, pages, "functions"), md).replace(
              '<div id="md-doc">', filt + '<div id="md-doc" class="all">'))
    write(os.path.join(out, "functions.js"), "window.GDK_FUNCTIONS=%s;\n" % json.dumps(
        [[name, "%s#%s" % (p.html, a)] for name, _, _, p, a in every]))

    write(os.path.join(out, "style.css"), theme_css() + STYLE)
    write(os.path.join(out, "site.js"), SITE_JS)
    write(os.path.join(out, ".nojekyll"), "")
    for f in COPIED:
        shutil.copyfile(os.path.join(HERE, f), os.path.join(out, f))
    shutil.copytree(os.path.join(PAGES, "img"), os.path.join(out, "img"), dirs_exist_ok=True)
    print("%s: %d pages, %d functions" % (out, len(pages) + 1, len(every)))


# --- the look -------------------------------------------------------------------------

# the editors' themes (gameplay/editor_common/editor_theme.cpp): four colours,
# background, controls, highlight and text; all others mixed from them as there
THEMES = [
    ("Rastodon", (0x1d1e1e, 0x353837, 0x3f8f60, 0xe2e5e3)),
    ("Forest", (0x17211c, 0x2a3d33, 0x4a9d68, 0xe0eae2)),
    ("Ocean", (0x1b1f25, 0x323a45, 0x3d7fc0, 0xe1e6ec)),
    ("Ember", (0x201d1b, 0x3b3530, 0xbc7430, 0xebe5de)),
]


def theme_css():
    def rgb(h):
        return ((h >> 16) & 255, (h >> 8) & 255, h & 255)

    def mix(a, b, t):
        return tuple(x + (y - x) * t for x, y in zip(a, b))

    def hexc(c):
        return "#%02x%02x%02x" % tuple(int(round(v)) for v in c)

    out = []
    for i, (name, four) in enumerate(THEMES):
        back, button, green, text = (rgb(h) for h in four)
        black, white = (0, 0, 0), (255, 255, 255)
        moss = mix(green, black, 0.25)
        v = {
            "back": back, "controls": button, "green": green, "text": text,
            "night": mix(back, black, 0.27), "raised": mix(back, button, 0.25), "field": mix(back, button, 0.50),
            "fieldHover": mix(back, button, 0.92), "buttonHover": mix(button, text, 0.08),
            "edge": mix(button, text, 0.02), "moss": moss, "leaf": mix(green, white, 0.30),
            "dim": mix(text, back, 0.45), "rowAlt": mix(back, white, 0.025), "mossFaint": mix(back, moss, 0.35),
            "amber": rgb(0xf2b544),
        }
        sel = ":root,[data-theme=%s]" % name.lower() if i == 0 else "[data-theme=%s]" % name.lower()
        out.append(sel + "{" + ";".join("--%s:%s" % (k, hexc(c)) for k, c in v.items()) + "}")
    return "\n".join(out) + "\n"


FOOT = ('<footer><label class="theme">Theme: <select id="theme">%s</select></label>'
        'Rastodon GDK &middot; markdown shown with <a href="https://github.com/markedjs/marked" rel="noopener">marked</a>'
        '</footer>' % "".join('<option value="%s">%s</option>' % (n.lower(), n) for n, _ in THEMES))

SITE_JS = r"""// the page's markdown shown (marked), its headings and functions given anchors,
// the Theme box, the first visit's notice, and the search
(function () {
  var CPP = ('auto bool break case char class const continue default delete do double else enum extern false float ' +
    'for if include int long namespace new nullptr private protected public return short static struct switch true ' +
    'typedef unsigned virtual void while').split(' ');
  function esc(s) { return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }
  function highlight(code, lang) {
    if (lang && ['cpp', 'c', 'json'].indexOf(lang) < 0) return esc(code);
    return code.split('\n').map(function (line) {
      var cut = line.indexOf('//'), body = cut < 0 ? line : line.slice(0, cut), rest = cut < 0 ? '' : line.slice(cut);
      body = body.replace(/("(?:[^"\\]|\\.)*")|(#\w+)|\b(\d+(?:\.\d+)?f?)\b|\b([A-Za-z_]\w*)\b|([^"#\w]+)/g,
        function (m, s, pre, num, word, other) {
          if (s) return '<span class="s">' + esc(s) + '</span>';
          if (pre) return '<span class="k">' + pre + '</span>';
          if (num) return '<span class="n">' + num + '</span>';
          if (word) return CPP.indexOf(word) >= 0 ? '<span class="k">' + word + '</span>' : word;
          return esc(other);
        });
      return body + (rest ? '<span class="m">' + esc(rest) + '</span>' : '');
    }).join('\n');
  }
  function slug(t) { return t.toLowerCase().replace(/[^a-z0-9 -]/g, '').trim().replace(/ +/g, '-'); }

  var doc = document.getElementById('md-doc'), src = doc && doc.querySelector('.md-src');
  if (doc && src && window.marked) {
    var r = new marked.Renderer();
    r.link = function (href, title, text) {  // (the pages' links are to their .md files)
      href = href.replace(/^([\w-]+)\.md(#|$)/, '$1.html$2');
      return marked.Renderer.prototype.link.call(this, href, title, text);
    };
    doc.innerHTML = marked(src.textContent, { renderer: r, gfm: true, tables: true, headerIds: false, highlight: highlight });
    var hs = doc.querySelectorAll('h1,h2,h3,h4');
    for (var i = 0; i < hs.length; i++) {
      hs[i].id = slug(hs[i].textContent);
      var a = document.createElement('a');
      a.className = 'hash'; a.href = '#' + hs[i].id; a.textContent = '#';
      hs[i].appendChild(a);
    }
    var pres = doc.querySelectorAll('pre');
    for (i = 0; i < pres.length; i++) pres[i].className = 'code';
    var tables = doc.querySelectorAll('table');
    for (i = 0; i < tables.length; i++) {
      var box = document.createElement('div');
      box.className = 'table';
      tables[i].parentNode.insertBefore(box, tables[i]);
      box.appendChild(tables[i]);
      if (doc.className === 'all') tables[i].id = 'all';
    }
    var anchors = window.GDK_ANCHORS || {}, rows = doc.querySelectorAll('tbody tr');
    for (i = 0; i < rows.length; i++) {
      var first = rows[i].querySelector('td code'), id = first && anchors[first.textContent.trim()]; // (its first name)
      if (id) rows[i].id = id;
    }
    // a paragraph of nothing but links: buttons; a list of bold links first: cards
    var ps = doc.querySelectorAll('p');
    for (i = 0; i < ps.length; i++) {
      var links = ps[i].querySelectorAll('a');
      if (links.length && ps[i].textContent.replace(/\s/g, '') === Array.prototype.map.call(links, function (l) {
        return l.textContent; }).join('').replace(/\s/g, '')) {
        ps[i].className = 'cta';
        for (var k = 0; k < links.length; k++) links[k].className = k ? 'btn ghost' : 'btn';
      }
    }
    var uls = doc.querySelectorAll('ul');
    for (i = 0; i < uls.length; i++) {
      var lis = uls[i].children, cards = lis.length > 0;
      for (k = 0; k < lis.length; k++) {
        var f = lis[k].firstElementChild;
        cards = cards && f && f.tagName === 'STRONG' && f.firstElementChild && f.firstElementChild.tagName === 'A';
      }
      if (!cards) continue;
      uls[i].className = 'cards';
      for (k = 0; k < lis.length; k++) {
        var link = lis[k].querySelector('a'), card = document.createElement('a');
        card.className = 'card'; card.href = link.getAttribute('href');
        var b = document.createElement('b'); b.textContent = link.textContent;
        var s = document.createElement('span');
        s.textContent = lis[k].textContent.slice(link.textContent.length).trim();
        card.appendChild(b); card.appendChild(s);
        lis[k].innerHTML = ''; lis[k].appendChild(card);
      }
    }
    if (location.hash) {  // (the anchor was not there when the page came)
      var to = document.getElementById(decodeURIComponent(location.hash.slice(1)));
      if (to) to.scrollIntoView();
    }
  }

  // the Theme box at the bottom of the page (the choice kept in this browser's local
  // storage, for the next pages and visits), and the notice that says so, on every page
  // until it is ticked away
  var root = document.documentElement, theme = document.getElementById('theme');
  function store(key, value) { try { localStorage.setItem(key, value); } catch (e) {} }
  function stored(key) { try { return localStorage.getItem(key); } catch (e) { return null; } }
  if (theme) {
    theme.value = root.dataset.theme || 'rastodon';
    theme.onchange = function () { root.dataset.theme = theme.value; store('gdk-theme', theme.value); };
    if (!stored('gdk-hello')) {
      var note = document.createElement('div');
      note.id = 'hello';
      note.setAttribute('role', 'dialog');
      note.innerHTML = '<p>The site comes in the editors&#39; four themes: pick one with <b>Theme</b> at the bottom of ' +
        'the page. Your choice is kept in this browser&#39;s local storage; nothing is sent anywhere and there are no ' +
        'cookies.</p><label><input type="checkbox"> Don&#39;t show this again</label><button>Got it</button>';
      document.body.appendChild(note);
      note.querySelector('button').onclick = function () {
        if (note.querySelector('input').checked) {
          store('gdk-hello', '1');
        }
        note.remove();
      };
    }
  }

  // the sidebar's search: the functions whose names hold what is typed
  var q = document.getElementById('q'), hits = document.getElementById('hits'), list = null;
  function load(done) {
    if (list) return done();
    var js = document.createElement('script');
    js.src = 'functions.js';
    js.onload = function () { list = window.GDK_FUNCTIONS || []; done(); };
    document.head.appendChild(js);
  }
  if (q) {
    q.addEventListener('input', function () {
      var t = q.value.trim().toLowerCase();
      if (!t) { hits.innerHTML = ''; return; }
      load(function () {
        var out = [];
        for (var i = 0; i < list.length && out.length < 14; i++) {
          if (list[i][0].toLowerCase().indexOf(t) >= 0) {
            out.push('<a href="' + list[i][1] + '">' + esc(list[i][0].replace(/^gdk::/, '')) + '</a>');
          }
        }
        hits.innerHTML = out.length ? out.join('') : '<span>Nothing by that name</span>';
      });
    });
    q.addEventListener('keydown', function (e) {
      if (e.key === 'Enter') { var a = hits.querySelector('a'); if (a) location.href = a.href; }
    });
  }
  // (the all-functions page: its table filtered as well)
  var filter = document.getElementById('filter');
  if (filter) filter.addEventListener('input', function () {
    var t = filter.value.trim().toLowerCase(), n = 0, rows = document.querySelectorAll('#all tbody tr');
    for (var i = 0; i < rows.length; i++) {
      var on = rows[i].textContent.toLowerCase().indexOf(t) >= 0;
      rows[i].style.display = on ? '' : 'none';
      n += on ? 1 : 0;
    }
    document.getElementById('count').textContent = n;
  });
})();
"""

STYLE = """*{box-sizing:border-box}
html{scroll-padding-top:76px;color-scheme:dark}
body{margin:0;font:16px/1.6 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:var(--text);background:var(--back)}
header{position:sticky;top:0;z-index:5;display:flex;align-items:center;gap:18px;height:60px;padding:0 22px;background:var(--night);border-bottom:1px solid var(--edge);color:var(--dim)}
header .brand img{height:30px;display:block;image-rendering:pixelated}
header .tag{font-size:14px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
header .gh{margin-left:auto;display:flex;align-items:center;gap:8px;color:var(--text);text-decoration:none;font-size:14px;white-space:nowrap}
header .gh:hover{opacity:.75}
header .menu{display:none;background:none;border:0;color:var(--text);font-size:24px;cursor:pointer}
footer{margin-top:60px;color:var(--dim);font-size:13px}
footer a{color:var(--dim)}
footer .theme{float:right;display:flex;align-items:center;gap:8px}
footer select{padding:4px 8px;border:0;border-radius:4px;background:var(--controls);color:var(--text);font:13px inherit;cursor:pointer}
footer select:hover{background:var(--buttonHover)}
footer select:focus{outline:1px solid var(--green)}
#hello{position:fixed;z-index:9;right:22px;bottom:22px;max-width:360px;padding:16px 18px;background:var(--night);border:1px solid var(--edge);border-radius:6px;box-shadow:0 10px 30px rgba(0,0,0,.5);font-size:14.5px}
#hello p{margin:0 0 12px}
#hello label{display:flex;align-items:center;gap:8px;margin:0 0 12px;cursor:pointer;color:var(--muted,var(--text))}
#hello input{accent-color:var(--green);margin:0}
#hello button{padding:6px 16px;border:0;border-radius:4px;background:var(--moss);color:var(--text);font:inherit;font-weight:600;cursor:pointer}
#hello button:hover{background:var(--green)}
.wrap{display:grid;grid-template-columns:250px minmax(0,1fr) 210px;gap:34px;max-width:1380px;margin:0 auto;padding:0 22px}
nav.side{position:sticky;top:60px;align-self:start;max-height:calc(100vh - 60px);overflow:auto;padding:20px 4px 40px 0;font-size:14.5px}
nav.side h4{margin:18px 0 4px;font-size:12px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
nav.side ul{list-style:none;margin:0;padding:0}
nav.side li a{display:block;padding:3px 10px;border-radius:4px;color:var(--text);text-decoration:none}
nav.side a:hover{background:var(--raised)}
nav.side a.on{background:var(--moss);color:var(--text);font-weight:600}
nav.side .grp{margin:12px 0 0}
nav.side .grp a{color:var(--leaf);text-decoration:none}
#q{width:100%;padding:7px 10px;border:0;border-radius:4px;font:inherit;background:var(--field);color:var(--text)}
#q:hover{background:var(--fieldHover)}
#q:focus{outline:1px solid var(--green)}
#hits a{display:block;padding:3px 10px;font:13px ui-monospace,Consolas,monospace;color:var(--text);text-decoration:none;border-radius:4px}
#hits a:hover{background:var(--raised)}
#hits span{display:block;padding:4px 10px;color:var(--dim)}
main{min-width:0;padding:26px 0 80px}
.md-src{display:none;white-space:pre-wrap}
aside.toc{position:sticky;top:60px;align-self:start;padding:26px 0;font-size:13.5px}
aside.toc h4{margin:0 0 6px;font-size:12px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
aside.toc ul{list-style:none;margin:0;padding:0;border-left:2px solid var(--edge)}
aside.toc a{display:block;padding:2px 12px;color:var(--dim);text-decoration:none}
aside.toc a:hover{color:var(--text)}
h1{font-size:34px;line-height:1.2;margin:8px 0 14px}
h2{font-size:24px;margin:38px 0 10px;padding-top:6px;border-top:1px solid var(--edge)}
h3{font-size:19px;margin:28px 0 8px}
h4{font-size:16px;margin:20px 0 6px}
#md-doc h1+p{font-size:18px}
#md-doc img{display:block;max-width:100%;border:1px solid var(--edge);border-radius:6px}
.hash{margin-left:8px;color:var(--dim);text-decoration:none;opacity:0;font-weight:400}
h1:hover .hash,h2:hover .hash,h3:hover .hash,h4:hover .hash{opacity:1}
a{color:var(--leaf)}
code{font:.88em ui-monospace,Consolas,"Cascadia Mono",monospace;background:var(--field);color:var(--text);padding:.1em .35em;border-radius:4px}
pre.code{background:var(--night);border:1px solid var(--edge);color:var(--text);padding:16px 18px;border-radius:6px;overflow:auto;line-height:1.5;font-size:14px}
pre.code code{background:none;padding:0;color:inherit;font-size:inherit}
pre .k{color:var(--leaf)}pre .s{color:var(--amber)}pre .n{color:var(--amber)}pre .m{color:var(--dim);font-style:italic}
.table{overflow-x:auto;margin:14px 0;border:1px solid var(--edge);border-radius:6px}
table{border-collapse:collapse;width:100%;font-size:14.5px}
th,td{text-align:left;vertical-align:top;padding:8px 10px;border-bottom:1px solid var(--field)}
tbody tr:nth-child(even){background:var(--rowAlt)}
tbody tr:last-child td{border-bottom:0}
th{font-size:12.5px;text-transform:uppercase;letter-spacing:.05em;color:var(--dim);background:var(--field)}
td:first-child{width:46%}
td:first-child code{background:none;padding:0;color:var(--text);overflow-wrap:anywhere}
tbody tr:target{background:var(--mossFaint);box-shadow:inset 3px 0 var(--green)}
hr{border:0;border-top:1px solid var(--edge);margin:30px 0}
blockquote{margin:14px 0;padding:8px 16px;border-left:4px solid var(--amber);background:var(--raised)}
.cta{display:flex;gap:10px;flex-wrap:wrap;margin-top:20px}
.btn{display:inline-block;padding:8px 18px;border-radius:4px;background:var(--moss);color:var(--text);text-decoration:none;font-weight:600}
.btn:hover{background:var(--green)}
.btn.ghost{background:var(--controls)}
.btn.ghost:hover{background:var(--buttonHover)}
ul.cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(230px,1fr));gap:14px;list-style:none;padding:0}
.card{display:block;height:100%;padding:16px 18px;border:1px solid var(--edge);border-radius:6px;background:var(--raised);text-decoration:none;color:var(--text)}
.card:hover{background:var(--field)}
.card b{display:block;margin-bottom:4px}
.card span{font-size:14.5px;color:var(--dim)}
.filter{display:flex;align-items:center;gap:12px;margin:8px 0 4px}
.filter input{flex:1;max-width:420px;padding:8px 11px;border:0;border-radius:4px;font:inherit;background:var(--field);color:var(--text)}
.filter input:focus{outline:1px solid var(--green)}
.filter span{color:var(--dim);font-size:14px}
.all td:first-child{width:auto}
@media (max-width:1150px){.wrap{grid-template-columns:230px minmax(0,1fr)}aside.toc{display:none}}
@media (max-width:820px){.wrap{display:block}nav.side{display:none;position:static;max-height:none}body.open nav.side{display:block}
header .menu{display:block}header .tag{display:none}h1{font-size:28px}
.table thead{display:none}.table tr{display:block;padding:8px 0;border-bottom:1px solid var(--field)}.table td{display:block;width:auto;border:0;padding:2px 10px}}
"""


if __name__ == "__main__":
    if "--from-manual" in sys.argv[1:]:
        from_manual()
    else:
        build(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "public"))
