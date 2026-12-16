import argparse
import html
import posixpath
import re
import sys
from pathlib import Path

from markdown_it import MarkdownIt
from mdit_py_plugins.anchors import anchors_plugin

kSite = 'https://ddd2951.github.io/whitakerLib/'
kRepository = 'https://github.com/ddd2951/whitakerLib/blob/main/'

kPages = [
  {
    'source': 'README.md',
    'page': 'documentation/',
    'title': "whitakerLib: a C++ reimplementation of William Whitaker's WORDS",
    'description': "A Latin word lookup in C++, with C, Python and JavaScript bindings. Under a microsecond a word, "
                   "offline, and checked against WORDS on 102 books.",
  },
  {
    'source': 'codegen/README.md',
    'page': 'documentation/codegen/',
    'title': "Inside whitakerLib's code generator: C++26 reflection for Latin morphology",
    'description': "Using C++26 static reflection with GCC 16 to build the code generator for whitakerLib, a Latin "
                   "morphological analyser, while keeping reflection out of the library itself.",
  },
]

kNavigation = [('', 'Web reader'), ('documentation/', 'Documentation'), ('documentation/codegen/', 'Code generator')]


def githubSlug(title):
  return re.sub(r'[^\w\- ]', '', title.strip().lower()).replace(' ', '-')


def relativeTo(page, target):
  path = posixpath.relpath(target or '.', page or '.')
  return '' if path == '.' else path + '/'


def rewriteLink(href, source, page, pageOf):
  if re.match(r'^[a-z]+:|^#', href):
    return href
  path, _, fragment = href.partition('#')
  target = posixpath.normpath(posixpath.join(posixpath.dirname(source), path))
  anchor = '#' + fragment if fragment else ''
  if target in pageOf:
    return (relativeTo(page, pageOf[target]) or './') + anchor
  return kRepository + target + anchor


def render(text, source, page, pageOf):
  markdown = MarkdownIt('commonmark').enable('table').use(anchors_plugin, min_level=1, max_level=3,
                                                           slug_func=githubSlug)
  tokens = markdown.parse(text)
  for token in tokens:
    for child in token.children or []:
      if child.type == 'link_open':
        child.attrSet('href', rewriteLink(child.attrGet('href'), source, page, pageOf))
  return markdown.renderer.render(tokens, markdown.options, {})


def brokenLinks(body, page, pageOf):
  ids = set(re.findall(r'\bid="([^"]+)"', body))
  pages = {relativeTo(page, target) or './' for target in pageOf.values()}
  broken = []
  for attribute, value in re.findall(r'\b(href|src)="([^"]*)"', body):
    path, _, fragment = value.partition('#')
    if re.match(r'^[a-z]+:', value):
      continue
    if not path and fragment not in ids:
      broken.append(f'{attribute}="{value}" names no heading on the page')
    elif path and path not in pages:
      broken.append(f'{attribute}="{value}" is relative, and not a documentation page')
  return broken


def document(entry, body):
  page = entry['page']
  root = relativeTo(page, '') or './'
  url = kSite + page
  title = html.escape(entry['title'])
  description = html.escape(entry['description'])
  current = ' aria-current="page"'
  links = ' · '.join(f'<a href="{relativeTo(page, target) or "./"}"{current if target == page else ""}>{name}</a>'
                     for target, name in kNavigation)
  return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy"
      content="default-src 'none'; style-src 'self'; img-src 'self' https:; base-uri 'none'; form-action 'none'">
<title>{title}</title>
<meta name="description" content="{description}">
<link rel="canonical" href="{url}">
<meta property="og:type" content="article">
<meta property="og:site_name" content="whitakerLib">
<meta property="og:url" content="{url}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="{description}">
<link rel="icon" href="{root}icon.svg" type="image/svg+xml">
<link rel="stylesheet" href="{root}documentation.css">
</head>
<body>
<nav>{links}</nav>
<main>
<article>
{body}</article>
</main>
</body>
</html>
'''


def main():
  parser = argparse.ArgumentParser(description='Write the documentation pages from the READMEs.')
  parser.add_argument('--source', required=True, type=Path, help="the repository's root")
  parser.add_argument('--site', required=True, type=Path, help='the folder the site is built into')
  arguments = parser.parse_args()
  pageOf = {entry['source']: entry['page'] for entry in kPages}
  for entry in kPages:
    text = (arguments.source / entry['source']).read_text(encoding='utf-8')
    body = render(text, entry['source'], entry['page'], pageOf)
    broken = brokenLinks(body, entry['page'], pageOf)
    if broken:
      print('\n'.join(f"{entry['source']}: {link}" for link in broken), file=sys.stderr)
      return 1
    out =arguments.site / entry['page'] / 'index.html'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(document(entry, body), encoding='utf-8')
  return 0


if __name__ == '__main__':
  sys.exit(main())
