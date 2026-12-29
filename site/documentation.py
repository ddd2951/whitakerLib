import argparse
import html
import itertools
import posixpath
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path

from markdown_it import MarkdownIt
from markdown_it.token import Token
from mdit_py_plugins.anchors import anchors_plugin

kSite = 'https://ddd2951.github.io/whitakerLib/'
kRepository = 'https://github.com/ddd2951/whitakerLib/blob/main/'

# INFO: Every .md file in docs/ is a page. They stand in the menu with kFirst first, and then come the two from outside.
kFirst = ['reader', 'solving', 'terminal']
kOutsideDocs = [('README.md', 'documentation/', 'Documentation'),
                ('codegen/README.md', 'documentation/codegen/', 'Code generator')]

kLanguages = {'cpp': 'C++', 'c': 'C', 'python': 'Python', 'js': 'JavaScript'}
kTableTabs = ['Function', *kLanguages.values(), 'Cost']


@dataclass
class Page:
  file: str
  place: str
  menu: str
  title: str
  description: str
  text: str


def placesOfPages(source):
  names = [file.stem for file in (source / 'docs').glob('*.md')]
  rank = lambda name: kFirst.index(name) if name in kFirst else len(kFirst)
  names.sort(key=lambda name: (rank(name), name))
  return [(f'docs/{name}.md', f'documentation/{name}/', None) for name in names] + kOutsideDocs


def readPages(source):
  pages = []
  fileOf = {}
  for file, place, menu in placesOfPages(source):
    if not re.fullmatch('[a-z0-9_/-]+', place):
      sys.exit(f'{file}: only a-z, 0-9, - and _ can be in the name of a page')
    if place in fileOf:
      sys.exit(f'{file} and {fileOf[place]} would both be the page {place}')
    fileOf[place] = file
    pages.append(readPage(source, file, place, menu))
  return pages


def readPage(source, file, place, menu):
  text = (source / file).read_text(encoding='utf-8')
  heading, paragraph = headingAndParagraph(text, file)
  title = heading if 'whitakerLib' in heading else f'{heading} · whitakerLib'
  return Page(file, place, menu or heading, title, paragraph, text)


# INFO: The first of each. A paragraph with only pictures has no words, and does not count.
def headingAndParagraph(text, file):
  tokens = MarkdownIt('commonmark').parse(text)
  first = {}
  for opening, inline in zip(tokens, tokens[1:]):
    words = wordsIn(inline) if inline.type == 'inline' else ''
    if words:
      first.setdefault(opening.type, words)

  if 'heading_open' not in first or 'paragraph_open' not in first:
    sys.exit(f'{file}: a page needs a heading and a paragraph')
  return first['heading_open'], first['paragraph_open']


def wordsIn(inline):
  parts = [' ' if child.type == 'softbreak' else child.content for child in inline.children
           if child.type in ('text', 'code_inline', 'softbreak')]
  return ' '.join(''.join(parts).split())


# INFO: Where a page has one of these, a table of what Sager or its page says about the commands goes in.
kManual = 'Sager/generated/manual_generated.inc'
kTerminal = 'site/terminal.hpp'
kLists = {'<!-- commands -->': (kManual, 'kManual'), '<!-- names -->': (kManual, 'kNames'),
          '<!-- card commands -->': (kTerminal, 'kCardLines')}


def withLists(text, source):
  for mark, (file, name) in kLists.items():
    if mark in text:
      text = text.replace(mark, tableOf(source / file, name))
  return text


def tableOf(file, name):
  entries = re.search(rf'Page {name}\[\] = \{{\n(.*?)\n\}};', file.read_text(encoding='utf-8'), re.S)[1]
  rows = re.findall(r'\{"([^"]*)", "([^"]*)", "([^"]*)"\}', entries)
  head = '| Name | What it can be |' if name == 'kNames' else '| Write | What it does |'
  return '\n'.join([head, '|---|---|', *(f'| `{use}` | {says} |' for _, use, says in rows)])


# INFO: Where a page has this, a list of its sections goes in, each a link to jump there.
kContents = '<!-- contents -->'


def withContents(text):
  tokens = MarkdownIt('commonmark').parse(text)
  sections = [wordsIn(inline) for opening, inline in zip(tokens, tokens[1:])
              if opening.type == 'heading_open' and opening.tag == 'h2']
  return text.replace(kContents, '\n'.join(f'- [{title}](#{githubSlug(title)})' for title in sections))


def githubSlug(title):
  return re.sub(r'[^\w\- ]', '', title.strip().lower()).replace(' ', '-')


def linkTo(place, target):
  path = posixpath.relpath(target or '.', place or '.')
  return './' if path == '.' else path + '/'


# INFO: A link to a file that is a page goes to the page, and to any other file it goes to GitHub.
def rewriteLink(link, page, placeOf):
  if isOutside(link) or link.startswith('#'):
    return link
  path, _, heading = link.partition('#')
  file = posixpath.normpath(posixpath.join(posixpath.dirname(page.file), path))
  start = linkTo(page.place, placeOf[file]) if file in placeOf else kRepository + file
  return start + ('#' + heading if heading else '')


def isOutside(link):
  return re.match('[a-z]+:', link) is not None


def render(page, source, placeOf):
  markdown = MarkdownIt('commonmark').enable('table').use(anchors_plugin, min_level=1, max_level=3,
                                                           slug_func=githubSlug)
  tokens = markdown.parse(withContents(withLists(page.text, source)))
  for token in tokens:
    for child in token.children or []:
      if child.type == 'link_open':
        child.attrSet('href', rewriteLink(child.attrGet('href'), page, placeOf))
  return markdown.renderer.render(withTabs(withWideRows(tokens)), markdown.options, {})


# INFO: A row with only its first cell filled is a heading in the table, so that cell takes the whole row.
def withWideRows(tokens):
  out = []
  for token in tokens:
    out.append(token)
    if token.type != 'tr_close':
      continue
    start = max(at for at, each in enumerate(out) if each.type == 'tr_open')
    cells = [at for at in range(start, len(out)) if out[at].type == 'td_open']
    if len(cells) > 1 and not any(out[at + 1].content for at in cells[1:]):
      out[cells[0]].attrSet('colspan', str(len(cells)))
      del out[cells[1]:-1]
  return out


# INFO: The name on a tab. For code it is what stands after the language, as in ```cpp Python, or else the language. For
#  a table it is the first cell of its head, when that is one of kTableTabs. What a program prints has none, so it stays
#  under its code.
def tabName(block):
  if block[0].type == 'fence':
    language, _, name = block[0].info.partition(' ')
    return name or kLanguages.get(language, '')
  if block[0].type == 'table_open':
    head = next(token.content for token in block if token.type == 'inline')
    return head if head in kTableTabs else ''
  return ''


# INFO: A whole table is one block, and every other token is a block of its own.
def blocksOf(tokens):
  blocks = []
  inTable = False
  for token in tokens:
    if inTable:
      blocks[-1].append(token)
    else:
      blocks.append([token])
    inTable = token.type == 'table_open' or inTable and token.type != 'table_close'
  return blocks


# INFO: Code blocks or tables right after each other become tabs, when each has a name of its own.
def withTabs(tokens):
  out = []
  for named, group in itertools.groupby(blocksOf(tokens), lambda block: tabName(block) != ''):
    group = list(group)
    names = [tabName(block) for block in group]
    if not named or len(names) < 2 or len(set(names)) < len(names):
      out += itertools.chain.from_iterable(group)
      continue
    start = group[0][0].map[0]
    out.append(htmlOf('<div class="tabs">\n'))
    for at, (name, block) in enumerate(zip(names, group)):
      tab = f'tab-{start}-{at}'
      checked = ' checked' if at == 0 else ''
      out.append(htmlOf(f'<input type="radio" name="tabs-{start}" id="{tab}"{checked}>'
                        f'<label for="{tab}">{html.escape(name)}</label>\n'))
      out += block
    out.append(htmlOf('</div>\n'))
  return out


def htmlOf(text):
  return Token('html_block', '', 0, content=text)


def brokenLinks(page, bodyAt):
  placeBehind = {linkTo(page.place, place): place for place in bodyAt}
  broken = []
  for attribute, link in re.findall(r'\b(href|src)="([^"]*)"', bodyAt[page.place]):
    if isOutside(link):
      continue
    path, _, heading = link.partition('#')
    place = placeBehind.get(path) if path else page.place
    if place is None:
      broken.append(f'{page.file}: {attribute}="{link}" is relative, and not a documentation page')
    elif '#' in link and heading not in headingsOf(bodyAt[place]):
      broken.append(f'{page.file}: {attribute}="{link}" names no heading on the page')
  return broken


def headingsOf(body):
  return re.findall(r'\bid="([^"]+)"', body)


def menuOf(page, pages):
  entries = [('', 'whitakerLib'), *((other.place, other.menu) for other in pages)]
  links = []
  for place, name in entries:
    current = ' aria-current="page"' if place == page.place else ''
    links.append(f'<a href="{linkTo(page.place, place)}"{current}>{html.escape(name)}</a>')
  return ' · '.join(links)


def document(page, body, pages):
  root = linkTo(page.place, '')
  url = kSite + page.place
  title = html.escape(page.title)
  description = html.escape(page.description)
  return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy"
      content="default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' https:; base-uri 'none'; form-action 'none'">
<title>{title}</title>
<meta name="description" content="{description}">
<link rel="canonical" href="{url}">
<meta property="og:type" content="article">
<meta property="og:site_name" content="whitakerLib">
<meta property="og:url" content="{url}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="{description}">
<link rel="icon" href="{root}icon.svg" type="image/svg+xml">
<link rel="stylesheet" href="{root}colours.css">
<link rel="stylesheet" href="{root}day.css" media="(prefers-color-scheme: light)">
<script src="{root}day_or_night.js"></script>
<link rel="stylesheet" href="{root}documentation.css">
</head>
<body>
<nav>{menuOf(page, pages)}</nav>
<main>
<article>
{body}</article>
</main>
</body>
</html>
'''


def sitemap(pages):
  places = ''.join(f'  <url>\n    <loc>{kSite}{place}</loc>\n  </url>\n'
                   for place in ['', *sorted(page.place for page in pages)])
  return ('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
          f'{places}</urlset>\n')


def main():
  parser = argparse.ArgumentParser(description='Write the documentation pages from the READMEs.')
  parser.add_argument('--source', required=True, type=Path, help="the repository's root")
  parser.add_argument('--site', required=True, type=Path, help='the folder the site is built into')
  arguments = parser.parse_args()

  pages = readPages(arguments.source)
  placeOf = {page.file: page.place for page in pages}
  bodyAt = {page.place: render(page, arguments.source, placeOf) for page in pages}
  broken = [link for page in pages for link in brokenLinks(page, bodyAt)]
  if broken:
    sys.exit('\n'.join(broken))

  # INFO: Only now, so a mistake in a text leaves the old pages. A page that was renamed or removed goes with them.
  shutil.rmtree(arguments.site / 'documentation', ignore_errors=True)
  for page in pages:
    folder = arguments.site / page.place
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'index.html').write_text(document(page, bodyAt[page.place], pages), encoding='utf-8')
  (arguments.site / 'sitemap.xml').write_text(sitemap(pages), encoding='utf-8')


if __name__ == '__main__':
  main()
