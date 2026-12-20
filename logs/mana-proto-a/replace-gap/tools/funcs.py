#!/usr/bin/env python3
"""List top-level function definitions (incl. inside namespaces / anonymous namespaces) with line spans.
usage: funcs.py file.cpp  -> TSV: start end lines name"""
import re, sys
src = open(sys.argv[1], encoding='utf-8', errors='replace').read()
# blank out comments and string/char literals, preserving newlines
out = []; i = 0; n = len(src)
while i < n:
    c = src[i]
    if src.startswith('//', i):
        j = src.find('\n', i); j = n if j < 0 else j; out.append(' ' * (j - i)); i = j
    elif src.startswith('/*', i):
        j = src.find('*/', i + 2); j = n if j < 0 else j + 2; out.append(''.join(ch if ch == '\n' else ' ' for ch in src[i:j])); i = j
    elif src.startswith('R"', i) and (i == 0 or not (src[i-1].isalnum() or src[i-1] == '_')):
        m = re.match(r'R"([^(]*)\(', src[i:]); d = m.group(1); end = src.find(')' + d + '"', i); j = end + len(d) + 2
        out.append(''.join(ch if ch == '\n' else ' ' for ch in src[i:j])); i = j
    elif c == '"' or (c == "'" and not (i > 0 and src[i-1].isalnum())):
        q = c; j = i + 1
        while j < n and src[j] != q:
            j += 2 if src[j] == '\\' else 1
        j += 1; out.append(q + ' ' * (j - i - 2) + q); i = j
    else:
        out.append(c); i += 1
s = ''.join(out)
stack = []  # entries: ('ns'|'fn'|'other', start_line, name)
line = 1; last_stmt_start = 0; res = []
for idx, ch in enumerate(s):
    if ch == '\n': line += 1; continue
    if ch in ';}{':
        if ch == '{':
            head = s[last_stmt_start:idx]
            h = ' '.join(head.split())
            kind = 'other'; name = ''
            in_fn = any(k == 'fn' for k, _, _ in stack)
            if not in_fn and re.search(r'\bnamespace\b', h) and '(' not in h:
                kind = 'ns'
            elif not in_fn and not re.search(r'\b(struct|class|union|enum)\b[^()]*$', h) and ')' in h and not h.endswith('='):
                # function definition: name is the identifier before the first '(' at top paren level
                m = re.search(r'([~\w:<>]+(?:operator\s*[^\s(]+)?)\s*\((?!.*\b(?:if|for|while|switch)\b)', h)
                if m and not re.match(r'^(if|for|while|switch|return)$', m.group(1)):
                    kind = 'fn'; name = m.group(1)
            stack.append((kind, line, name))
            last_stmt_start = idx + 1
        elif ch == '}':
            if stack:
                k, st, nm = stack.pop()
                if k == 'fn' and not any(x[0] == 'fn' for x in stack):
                    res.append((st, line, line - st + 1, nm))
            last_stmt_start = idx + 1
        else:
            last_stmt_start = idx + 1
for r in sorted(res):
    print('%d\t%d\t%d\t%s' % r)
