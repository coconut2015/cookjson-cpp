# Writes the documentation in a form that AI tools can read, next to the HTML pages:
#
#   llms.txt        a summary and a list of the pages, see https://llmstxt.org
#   llms-full.txt   all pages in one file
#   <page>.txt      each page as plain text
#
# Everything comes from the same source as the HTML, including the API reference. Each HTML page
# has a link to its text, as <link rel="alternate" type="text/plain">.
#
# Copyright (c) 2026, Heng Yuan
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

import pathlib

from docutils import nodes
from sphinx.builders.text import TextBuilder


def page_order(app):
    """The pages in the order of the table of contents."""
    order = []

    def visit(name):
        if name not in order:
            order.append(name)
            for child in app.env.toctree_includes.get(name, []):
                visit(child)

    visit(app.config.root_doc)
    return order


def first_sentence(doctree):
    """The first sentence of a page, to describe it."""
    for paragraph in doctree.findall(nodes.paragraph):
        text = ' '.join(paragraph.astext().split())
        return text.split('. ')[0].rstrip('.:') + '.'
    return ''


def write_text(app, exception):
    if exception is not None or app.builder.name != 'html':
        return

    builder = TextBuilder(app, app.env)
    builder.init()
    out = pathlib.Path(app.outdir)
    base = app.config.html_baseurl
    links = []
    texts = []
    for name in page_order(app):
        title = app.env.titles[name].astext()
        doctree = app.env.get_and_resolve_doctree(name, builder)
        translator = builder.create_translator(doctree, builder)
        doctree.walkabout(translator)
        text = translator.body

        path = out / (name + '.txt')
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8')
        texts.append(f'Source: {base}{name}.html\n\n{text}')
        links.append(f'- [{title}]({base}{name}.txt): {first_sentence(doctree)}')

    head = (f'# {app.config.project}\n\n> '
            + app.config.ai_text_summary.strip().replace('\n', '\n> ')
            + '\n\n' + app.config.ai_text_notes.strip() + '\n')
    (out / 'llms.txt').write_text(
        head + '\n## Documentation\n\n' + '\n'.join(links)
        + f'\n\n## Optional\n\n- [Everything in one file]({base}llms-full.txt)\n',
        encoding='utf-8')
    (out / 'llms-full.txt').write_text(
        head + ''.join(f'\n{"=" * 72}\n{text}' for text in texts), encoding='utf-8')


def add_link(app, pagename, templatename, context, doctree):
    if doctree is not None:
        link = f'{context["pathto"](pagename + ".txt", 1)}'
        context['metatags'] = (context.get('metatags', '')
                               + f'\n<link rel="alternate" type="text/plain" href="{link}">')


def setup(app):
    app.add_config_value('ai_text_summary', '', 'html')
    app.add_config_value('ai_text_notes', '', 'html')
    app.connect('html-page-context', add_link)
    app.connect('build-finished', write_text)
    return {'parallel_read_safe': True, 'parallel_write_safe': True}
