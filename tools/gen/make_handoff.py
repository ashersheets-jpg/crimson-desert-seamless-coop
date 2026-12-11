"""make_handoff.py: put HANDOFF.md together from docs/handoff/NN-*.md (run from the repo root).
The parts stay the place to edit; HANDOFF.md is generated. Three short texts are filled in here so that the state of
the last day can be updated in one place."""
import glob
import io
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
VALUES_FILE = os.path.join(ROOT, 'docs', 'handoff', 'values.txt')


def values():
    out = {}
    key = None
    for line in io.open(VALUES_FILE, encoding='utf-8').read().splitlines():
        m = re.match(r'^\[([A-Z]+)\]$', line)
        if m:
            key = m.group(1)
            out[key] = []
        elif key is not None:
            out[key].append(line)
    return {k: '\n'.join(v).strip() for k, v in out.items()}


def main():
    vals = values()
    parts = sorted(glob.glob(os.path.join(ROOT, 'docs', 'handoff', '[0-9][0-9]-*.md')))
    chunks = []
    toc = []
    for p in parts:
        text = io.open(p, encoding='utf-8').read().strip()
        for k, v in vals.items():
            text = text.replace(k, v)
        left = re.findall(r'\b(PP86RESULT|FRESHCLONE|PORTSTATUS|DECOMPNOTES)\b', text)
        assert not left, (p, left)
        title = re.search(r'^# (.+)$', text, re.M).group(1)
        name = os.path.basename(p)
        if not name.startswith('00-'):
            toc.append('- **%s** (`docs/handoff/%s`)' % (title, name))
            text = '<!-- from docs/handoff/%s -->\n\n%s' % (name, text)
        chunks.append(text)
    head = chunks[0]
    body = '\n\n---\n\n'.join(chunks[1:])
    out = (head + '\n\nThe parts, in the order they follow below:\n\n' + '\n'.join(toc) +
           '\n\n---\n\n' + body + '\n')
    io.open(os.path.join(ROOT, 'HANDOFF.md'), 'w', encoding='utf-8', newline='\n').write(out)
    print('HANDOFF.md: %d parts, %d lines' % (len(parts), out.count('\n')))


main()
