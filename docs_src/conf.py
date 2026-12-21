# Sphinx configuration for the cookjson-cpp documentation, set up like cookcc-cpp's.
#
# The API reference is generated from the comments in include/ by Doxygen, which has to be
# installed. Build from the repository root with
#   sphinx-build -W --keep-going -b html docs_src build/docs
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
import re
import subprocess
import sys

project = 'cookjson-cpp'
copyright = '2026, Heng Yuan'
author = 'Heng Yuan'

_docs = pathlib.Path(__file__).resolve().parent
_root = _docs.parent
sys.path.insert(0, str(_docs / '_ext'))

_header = (_root / 'include/cookjson/version.h').read_text(encoding='utf-8')
version = '.'.join(re.search(r'#define COOKJSON_VERSION_%s ([0-9]+)' % part, _header).group(1)
                   for part in ('MAJOR', 'MINOR', 'PATCH'))
release = version

extensions = ['breathe', 'sphinx.ext.extlinks', 'sphinx.ext.githubpages', 'ai_text']
source_suffix = {'.rst': 'restructuredtext'}
root_doc = 'index'
language = 'en'
exclude_patterns = ['_build', 'Thumbs.db', '.DS_Store']
highlight_language = 'cpp'

# :source:`title <path>` is a file in the repository.
extlinks = {
    'source': ('https://github.com/coconut2015/cookjson-cpp/blob/master/%s', None),
}

# Doxygen reads the headers, and Breathe shows what it finds.
_doxygen = _root / 'build' / 'doxygen'
_doxygen.mkdir(parents=True, exist_ok=True)
subprocess.run(['doxygen', '-'], check=True, text=True, cwd=_root, input=f'''
INPUT = include
RECURSIVE = YES
OUTPUT_DIRECTORY = "{_doxygen.as_posix()}"
GENERATE_HTML = NO
GENERATE_LATEX = NO
GENERATE_XML = YES
XML_PROGRAMLISTING = NO
# as C++17, for the conversion to std::string_view
MACRO_EXPANSION = YES
PREDEFINED = __cplusplus=201703L
SEARCH_INCLUDES = NO
QUIET = YES
WARN_IF_UNDOCUMENTED = NO
WARN_AS_ERROR = FAIL_ON_WARNINGS
''')
breathe_projects = {'cookjson': str(_doxygen / 'xml')}
breathe_default_project = 'cookjson'
breathe_default_members = ('members',)
breathe_show_include = False

html_baseurl = 'https://coconut2015.github.io/cookjson-cpp/'
html_theme = 'sphinx_rtd_theme'
html_title = 'cookjson-cpp %s documentation' % release
html_static_path = ['_static']
html_css_files = ['theme_overrides.css']
html_theme_options = {
    'navigation_depth': 3,
    'collapse_navigation': False,
}
html_context = {
    'display_github': True,
    'github_user': 'coconut2015',
    'github_repo': 'cookjson-cpp',
    'github_version': 'master',
    'conf_py_path': '/docs_src/',
}
html_show_sourcelink = False
html_copy_source = False

# For ai_text, which writes the pages as text: the start of llms.txt.
ai_text_summary = '''
cookjson-cpp is a header-only C++11 library to read and write UTF-8 and UTF-16 JSON, with no
dependencies. It has a DOM, `JsonValue`, a pull parser, `JsonReader`, and a writer, `JsonWriter`.
'''
ai_text_notes = '''
- Include `<cookjson.h>`. Everything is in the namespace `cookjson`.
- Use `parseJson ()` to read a document into memory, and `JsonReader` for large documents or to
  fill your own classes. Both work together with `readValue (reader)`.
- With the reader, call `next ()` to move to the next event. `hasNext ()` is false after the root value.
- After `KEY_NAME`, call `next ()` to move to the value before reading it.
- The result of `getString ()` of the reader is only valid until the next `next ()` or `finish ()`. To keep the
  text, or to compare a key after moving to its value, copy it with `getString (str)`.
- Call `skipValue ()` of the reader for keys that you do not know, since their values can be objects
  or arrays. It moves to the end of the value. `skipObject ()` and `skipArray ()` skip the rest of
  the object or array that the reader is in, which is something else.
- `getInt<T> ()` throws if the number does not fit, or has a fraction or an exponent.
- Call `finish ()` at the end to check that nothing follows the document.
- `JsonValue value = parseJson (text);` reads a whole document into memory, and
  `readValue (reader)` the value at the current event. `value["key"]` throws if the key is
  missing and never adds it, `value.find ("key")` returns `nullptr`.
  `value.isInt<T> ()` tells if `getInt<T> ()` works.
- `value.findPointer ("/items/0/id")` finds a value with a JSON Pointer, or returns `nullptr`.
  `value.setPointer ("/a/b", 1)` sets one and creates the objects and arrays on the way, and
  `value.removePointer ("/a/b")` removes one.
  `==` compares two values with everything in them.
- All errors are a `cookjson::JsonException`.
- A `JsonValue` is a normal value: `=` copies it. `getArray ()` returns a view with `size ()`,
  `[]`, `begin ()`, `push_back ()` and `erase ()`, and `getObject ().set ("key", value)` adds or
  replaces a key. A view is valid until the value is moved, which adding to its parent can do.
- As in RapidJSON, a value does not keep its allocator. With `std::allocator` nothing changes.
  With an allocator that has state, such as cookmem, pass it as the last argument of
  `push_back ()`, `add ()`, `set ()`, `setPointer ()` and string constructors, copy with
  `Value (other, allocator)`, and free with `value.destroy (allocator)` or with the memory of the
  allocator.
- `toJson (value)` returns a `JsonValue` as text, and `toJson (value, 2)` indents it. To write piece
  by piece, use `JsonWriter` with `startObject ()`, `write ("key", value)`, `endObject ()` and
  others. Always call its `finish ()` at the end, or the last part is missing. `writeRaw ()` writes
  text that is already JSON. In an indented document, `setSingleLineArrays (true)` of the writer
  puts the arrays that start after it in one line. `setMaxDecimalPlaces (n)` of the writer rounds
  doubles, `setEscapeNonAscii (true)` writes `\\u` escapes for all that is not ASCII, and
  `setWriteNanAndInfinity (true)` writes NaN and infinity instead of throwing.
- `toUtf8 (text)` and `toUtf16 (text)` convert a text to the other encoding.
- The reader only accepts JSON. `setAllowComments (true)`, `setAllowTrailingCommas (true)`,
  `setAllowNanAndInfinity (true)` and `setAllowEscapedApostrophe (true)` allow more.
- `AutoSource<StreamSource<> >` reads UTF-8, or UTF-16 in either byte order, found from the first
  bytes, and gives the reader UTF-8. `EncodedOutput<StringOutput>` writes any of them. UTF-32 is
  not supported: reading it throws `JsonError::SYNTAX`, and `getEncoding ()` is then `UTF32LE` or
  `UTF32BE`. `getEncoding ()` is `Encoding::UNKNOWN` before the first `read ()`.
- `setValidateEncoding (true)` of the reader and the writer checks that strings are valid UTF-8 or
  UTF-16. They are not checked by default.
- The source must outlive the reader. `FileSource<>` and `StreamSource<>` are templates,
  and so are `Utf16FileSource<>` and `Utf16StreamSource<>` for UTF-16.
'''
