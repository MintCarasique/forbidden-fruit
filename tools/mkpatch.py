#!/usr/bin/env python3
"""Сделать патч к файлу дерева xnu-hd2 из функции-правки.
Использование из Python: mkpatch(out, subject, body, [(path_in_repo, edit_fn), ...], strip_prefix)
path_in_repo — путь в references/xnu-hd2 (например 'xnu/makedefs/MakeInc.def');
strip_prefix — 'xnu/' для patches/xnu, '' для patches/root.
Новый файл: путь, которого нет в HEAD; edit_fn получает '' и возвращает содержимое."""
import subprocess, difflib, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def blob(path):
    r = subprocess.run(['git', '-c', 'core.autocrlf=false', '-C', os.path.join(ROOT, 'references/xnu-hd2'),
                        'show', 'HEAD:' + path], capture_output=True)
    if r.returncode != 0:
        return None  # новый файл
    return r.stdout.decode('utf-8')
def mkpatch(out, subject, body, edits, strip_prefix='xnu/'):
    text = f"From: galaxys port\nSubject: [PATCH] {subject}\n\n{body.rstrip()}\n---\n"
    for path, fn in edits:
        old = blob(path); new = fn(old if old is not None else ''); assert new != old, path
        rel = path[len(strip_prefix):] if strip_prefix and path.startswith(strip_prefix) else path
        src = 'a/' + rel if old is not None else '/dev/null'
        text += ''.join(difflib.unified_diff((old or '').splitlines(True), new.splitlines(True), src, 'b/' + rel))
    with open(os.path.join(ROOT, out), 'w', encoding='utf-8', newline='\n') as f: f.write(text)
