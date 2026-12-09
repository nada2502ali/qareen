#!/usr/bin/env python3
"""Item 6: the build header names the commit, and a build with no git produces no header at all.

Two directions, because the header is only worth having if both hold:
  * with git, it carries HEAD's commit and the tree's dirty state, read from git by this gate independently of the
    generator's own reading;
  * without git on the path, the generator exits non-zero, writes nothing, and says which way it refused. "unknown"
    would be a boot line that names no image, which is the defect the header exists to remove, so the build has to
    fail instead. A non-zero exit on its own is not the answer this direction wants: a traceback also exits
    non-zero, and a plant that broke the generator's syntax would satisfy it while proving nothing.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
GEN = os.path.join(HERE, 'gen_build.py')
OUT = '/tmp/hb-gen-check'
NEG = '/tmp/hb-gen-check-nogit'

for d in (OUT, NEG):
    shutil.rmtree(d, ignore_errors=True)

bad = []

# Direction one: with git, the header says what git says.
res = subprocess.run([sys.executable, GEN, '--out', OUT, '--root', ROOT], capture_output=True, text=True)
if res.returncode != 0:
    bad.append('the generator failed with git present: %s' % (res.stderr.strip() or res.stdout.strip()))
else:
    path = os.path.join(OUT, 'hb_build.h')
    if not os.path.exists(path):
        bad.append('the generator exited 0 and wrote no header')
    else:
        head = subprocess.run(['git', '-C', ROOT, 'rev-parse', '--short=12', 'HEAD'],
                              capture_output=True, text=True).stdout.strip()
        porcelain = subprocess.run(['git', '-C', ROOT, 'status', '--porcelain'],
                                   capture_output=True, text=True).stdout.strip()
        with open(path, encoding='utf-8') as fh:
            text = fh.read()
        if '"%s"' % head not in text:
            bad.append('the header does not carry HEAD (%s), which git says is %s' % (head, head))
        want = '#define HB_BUILD_DIRTY  1' if porcelain else '#define HB_BUILD_DIRTY  0'
        if want not in text:
            bad.append('the header does not carry the dirty state this gate read from git')
        # The generator's own answer about what it writes, and it has to be the file that is actually there: a checker
        # reading a list of generated names needs that list to come from the generator, not from beside it.
        named = subprocess.run([sys.executable, GEN, '--out', OUT, '--print-out'],
                               capture_output=True, text=True)
        if named.returncode != 0:
            bad.append('--print-out failed: %s' % (named.stderr.strip() or named.stdout.strip()))
        elif named.stdout.strip() != path:
            bad.append('--print-out named %r but the header is at %r' % (named.stdout.strip(), path))

# Direction two: with no git on the path, the generator fails and writes nothing.
env = dict(os.environ, PATH='/nonexistent')
res = subprocess.run([sys.executable, GEN, '--out', NEG, '--root', ROOT],
                     capture_output=True, text=True, env=env)
if res.returncode == 0:
    bad.append('the generator exited 0 with no git on the path - a build that cannot name its commit must fail')
else:
    # A non-zero exit is not the same as a refusal: a traceback also exits non-zero, and a plant that breaks the
    # generator's syntax would satisfy this direction while proving nothing about the rule it claims to check. The
    # refusal has to be the generator's own sentence.
    said = (res.stderr or '') + (res.stdout or '')
    # The sentence the generator actually produces in this state is the no-commit one: git() is called with
    # fatal=False, so a missing git is a failed lookup, and the refusal comes from the guard that finds neither git
    # nor a COMMIT file. Either sentence is the generator's own refusal; a traceback is not.
    if not any(s in said for s in ('git is not available', 'no git commit for')):
        bad.append('the generator failed with no git on the path, but not by its own refusal: %r'
                   % said.strip()[:160])
    if 'Traceback' in said:
        bad.append('the generator crashed instead of refusing: %r' % said.strip()[:160])
if os.path.exists(os.path.join(NEG, 'hb_build.h')):
    bad.append('the generator wrote a header with no git on the path')

if bad:
    print('FAIL: %d of 2 directions wrong' % len(bad))
    for b in bad:
        print('  %s' % b)
    sys.exit(1)

print('2/2 directions: the header carries HEAD and the dirty state, and no git means no header and a failed build')
