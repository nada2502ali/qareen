#!/usr/bin/env python3
"""a closed finding: the owner mark is hidden at the final full-width refit when no radio is held, on every board.

The row's closure line names owner_hidden=1 at the final refit. Nothing read that value, so the row could
only close on somebody's reading of a frame, and two earlier probes could not tell the fixed tree from the
broken one: at every width a board actually renders, the bar fits before the shed loop reaches the owner
step, so the state is never exercised. The squeeze walk is the only path in the tree that reaches it - it
walks the bar 160 px narrower than any board makes it and then puts it back - and the renderer reads the
mark's state after that final refit and refuses the frame when it is visible with no radio held.

This gate runs that walk on every board that has a panel size, and requires the run to say what it found:
a board whose output carries no `strip owner:` line is a check that did not run, which is not a pass. At
least one board must report the mark hidden, or the direction the row is about was never exercised.
"""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER = os.path.abspath(os.path.join(HERE, '..', 'render'))
BIN = os.path.join(RENDER, 'render')
MANIFESTS = os.path.abspath(os.path.join(HERE, '..', '..', 'components', 'qareen', 'boards', 'manifests'))

boards = []
for path in sorted(glob.glob(os.path.join(MANIFESTS, '*.json'))):
    name = os.path.splitext(os.path.basename(path))[0]
    try:
        with open(path, encoding='utf-8') as fh:
            man = json.load(fh)
    except (OSError, ValueError):
        continue
    w = str(man.get('width', '0'))
    h = str(man.get('height', '0'))
    if w.isdigit() and h.isdigit() and int(w) > 0 and int(h) > 0:
        boards.append(name)

if not boards:
    print('FAIL: no board manifest declares a panel size, so no board was measured')
    sys.exit(1)

hidden = 0
skipped = 0
bad = []
for b in boards:
    # Q777: the page this gate measures takes the radio, and a radio effect on a device that cannot check its image is
    # refused by design (Q732) - so the frame was refused before the strip was drawn and the gate reported the refusal as
    # a broken bar. The board is provisioned the way the bars gate provisions it: the crypto binary and a manifest for
    # that board, so the page draws and the strip is what is measured.
    root = '/tmp/hb-owner-' + b
    subprocess.run(['rm', '-rf', root], check=False)
    plan = subprocess.run([sys.executable, os.path.join(HERE, '..', 'tools', 'manifest_fixture.py'),
                           '--root', root, '--target', b], capture_output=True, text=True)
    prov = {}
    for ln in plan.stdout.splitlines():
        if '=' in ln:
            k, v = ln.split('=', 1)
            prov[k.strip()] = v.strip()
    bin_ = os.path.join(RENDER, 'render-crypto') if os.path.exists(os.path.join(RENDER, 'render-crypto')) else BIN
    env = dict(os.environ, HB_BOARD=b, HB_FAKE_APS='1', HB_STRIP_ORDER_CHECK='1',
               HB_FIT_FORCE='BAR 12PX', HB_ALLOW_DIRTY='1', **prov)
    out = subprocess.run([bin_, '03-defense-center'], cwd=RENDER, env=env, capture_output=True, text=True)
    if out.returncode != 0:
        bad.append((b, 'render exited %d: %s' % (out.returncode, (out.stderr.strip().splitlines() or [''])[-1])))
        continue
    line = [l for l in out.stdout.splitlines() if l.startswith('strip owner: ')]
    if not line:
        bad.append((b, 'the run said nothing about the owner mark - the check did not run'))
        continue
    if 'ok - hidden' in line[0]:
        hidden += 1
    elif 'skipped' in line[0]:
        skipped += 1
    else:
        bad.append((b, line[0]))

if bad:
    print('FAIL: %d of %d boards disagree with the owner mark' % (len(bad), len(boards)))
    for b, why in bad:
        print('  %s: %s' % (b, why))
    sys.exit(1)
if hidden == 0:
    print('FAIL: no board reported the mark hidden - the direction the row is about was never exercised')
    sys.exit(1)

print('%d/%d boards: owner mark hidden at the final full-width refit (%d skipped: a radio was held)'
      % (hidden, len(boards), skipped))
