"""Language files of the mod (dist/lang/*.txt), made from the texts of the source code.

  py tools\\make_lang.py          writes dist/lang/_english.txt, the list to translate
  py tools\\make_lang.py --check  checks that the list is up to date and that every translation is complete and safe
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
LANG = os.path.join(ROOT, 'dist', 'lang')
LIST = os.path.join(LANG, '_english.txt')
STR = r'"(?:[^"\\\n]|\\.)*"'
LITS = r'(%s(?:\s*%s)*)' % (STR, STR)
ESC = {'n': '\n', 't': '\t', '\\': '\\', '"': '"', "'": "'"}
# tables of names: (file, name of the table, regular expression whose group 1 is the English text)
TABLES = [('zombie.cpp', 'kBonus[B_COUNT]', r'\{\s*%s,\s*%s,' % (LITS.replace('(', '(?:', 1), LITS)),
          ('zombie.cpp', 'g_shop', r'\{\s*%s,\s*%s,\s*\d' % (LITS.replace('(', '(?:', 1), LITS)),
          ('perks.h', 'kDef[COUNT]', r'\{\s*%s,\s*%s,\s*%s,\s*%s,' % ((LITS.replace('(', '(?:', 1),) * 3 + (LITS,)))]
MAPS = ['Prison', 'Junkyard', 'Port Area', 'Zoo', 'Backrooms']  # dist/zones.txt and assets/maps

HEAD = """# Leonida Undead - texts of the mod, to translate it into your language.
#
#  1. Copy this file in the same folder (mods\\ZombieMode\\lang) and name the copy after your language, for example es.txt
#     (a file whose name starts with _ is not read).
#  2. Fill in @name just below: it is the name shown in the menu.
#  3. Write your text after each = sign. Do not change what is before it. A line left empty stays in English.
#  4. Save as UTF-8. In the game, open the menu (F4): Settings > Language. Each time you open the menu, the file is read again.
#
# Keep %s, %d and %.0f, in the same order: the mod puts names and numbers there. If they differ, the line is ignored
# and ZombieMode.log says which one. Texts in capitals are titles and buttons: keep them short.
# Update of the mod: this list is replaced. New lines are at the place where they are used; missing ones stay in English.

@name =

"""


def literal(s):
    out = bytearray()
    for part in re.findall(STR, s):
        i, body = 0, part[1:-1]
        while i < len(body):
            if body[i] != '\\':
                out += body[i].encode('utf8')
                i += 1
            elif body[i + 1] == 'x':
                h = re.match(r'[0-9A-Fa-f]+', body[i + 2:]).group()
                out.append(int(h, 16))
                i += 2 + len(h)
            else:
                out += ESC[body[i + 1]].encode()
                i += 2
    return out.decode('utf8')


def texts():
    """[(file, [English texts])], without doubles, in the order of the code"""
    seen, res = set(), []
    for f in ['zombie.cpp'] + sorted(n for n in os.listdir(os.path.join(ROOT, 'src')) if n.endswith('.h')):
        src = open(os.path.join(ROOT, 'src', f), encoding='utf8').read()
        found = [(m.start(), literal(m.group(1))) for m in re.finditer(r'\bT\(\s*%s\s*,\s*%s\s*\)' % (LITS.replace('(', '(?:', 1), LITS), src)]
        for name, at in [(t[1], t[2]) for t in TABLES if t[0] == f]:
            a = src.index(name)
            b = src.index('\n};', a)
            rows = [(a + m.start(), literal(m.group(1))) for m in re.finditer(at, src[a:b])]
            assert rows, name
            found += rows
        calls = len(re.findall(r'\bT\(\s*"', src))
        assert calls <= len(found), '%s: %d texts read out of %d' % (f, len(found), calls)
        one = []
        for _, t in sorted(found):
            t = t.strip()
            if t and t not in seen:
                assert '=' not in t and '\n' not in t and t[0] not in '#;@', t
                seen.add(t)
                one.append(t)
        if one:
            res.append((f, one))
    res.append(('maps', [m for m in MAPS if m not in seen]))
    return res


def specs(s):
    return re.findall(r'%[-+ #0-9.]*.?', s)


def parse(path):
    lines = {}
    for line in open(path, encoding='utf-8-sig'):
        line = line.strip()
        if line and line[0] not in '#;' and '=' in line:
            k, v = line.split('=', 1)
            lines[k.strip()] = v.strip()
    return lines


def make():
    return HEAD + '\n'.join('# --- %s ---\n%s\n' % (f, '\n'.join(t + ' =' for t in l)) for f, l in texts())


def problems():
    want = [t for _, l in texts() for t in l]
    bad = []
    if not os.path.isfile(LIST) or open(LIST, encoding='utf8').read() != make():
        bad.append('_english.txt is out of date: run tools/make_lang.py')
    for f in sorted(os.listdir(LANG)):
        if f.startswith('_') or not f.endswith('.txt') or f.lower().startswith('readme'):
            continue
        have = parse(os.path.join(LANG, f))
        if not have.pop('@name', ''):
            bad.append(f + ': @name is missing')
        bad += ['%s: not translated: %s' % (f, t) for t in want if not have.get(t)]
        bad += ['%s: unknown text: %s' % (f, t) for t in have if t not in want]
        bad += ['%s: %%s, %%d differ: %s' % (f, t) for t in want if have.get(t) and specs(have[t]) != specs(t)]
    return bad


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf8')
    if '--check' in sys.argv:
        bad = problems()
        print('\n'.join(bad) or 'languages: all good')
        sys.exit(bool(bad))
    os.makedirs(LANG, exist_ok=True)
    with open(LIST, 'w', encoding='utf8', newline='\n') as h:
        h.write(make())
    print(sum(len(l) for _, l in texts()), 'texts')
