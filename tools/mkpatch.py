#!/usr/bin/env python3
"""Make a patch to a file of the xnu-hd2 tree from an edit function.
Usage from Python: mkpatch(out, subject, body, [(path_in_repo, edit_fn), ...], strip_prefix)
path_in_repo - path in references/xnu-hd2 (e.g. 'xnu/makedefs/MakeInc.def');
strip_prefix - 'xnu/' for patches/xnu, '' for patches/root.
New file: a path missing from HEAD; edit_fn gets '' and returns the contents."""
import subprocess, difflib, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def blob(path):
    r = subprocess.run(['git', '-c', 'core.autocrlf=false', '-C', os.path.join(ROOT, 'references/xnu-hd2'),
                        'show', 'HEAD:' + path], capture_output=True)
    if r.returncode != 0:
        return None  # new file
    return r.stdout.decode('utf-8')
def mkpatch(out, subject, body, edits, strip_prefix='xnu/'):
    text = f"From: galaxys port\nSubject: [PATCH] {subject}\n\n{body.rstrip()}\n---\n"
    for path, fn in edits:
        old = blob(path); new = fn(old if old is not None else ''); assert new != old, path
        rel = path[len(strip_prefix):] if strip_prefix and path.startswith(strip_prefix) else path
        src = 'a/' + rel if old is not None else '/dev/null'
        text += ''.join(difflib.unified_diff((old or '').splitlines(True), new.splitlines(True), src, 'b/' + rel))
    with open(os.path.join(ROOT, out), 'w', encoding='utf-8', newline='\n') as f: f.write(text)
