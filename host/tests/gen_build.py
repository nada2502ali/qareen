#!/usr/bin/env python3
"""Generate hb_build.h: the commit this image was built from, and whether the tree was clean.

Item 6. A log copied off a device has to say which image produced it. HB_FW_VERSION is hand-written and two builds of
the same version are different images, so the hash is generated here rather than typed anywhere.

The header goes into the calling build's own output directory, never into the source tree: a file in the tree that no
commit produced is a file a reader will try to edit, and the host build compiles a globbed source list, so a header
appearing there is a dependency nothing declares.

A build that cannot name its commit does not produce a header. There is no "unknown" - a boot line naming no image is
the defect this exists to remove - so a missing git, or a tree that is not a checkout, is an error the build sees.

  gen_build.py --out DIR     write DIR/hb_build.h
"""
import argparse
import os
import subprocess
import sys

HEADER = 'hb_build.h'


def git(root, *args, fatal=False):
    '''Run git and answer with its output, or empty when it cannot answer.

    An extracted source archive has no .git and no git history, and that is a tree people build from: the snapshot the
    audit measures, and any copy made without git. A failed git call is not fatal here - the caller decides, and the
    only case that is fatal is a tree with neither git nor a COMMIT file. A build that cannot name its commit still
    does not produce a header; it just finds out after both answers are in.
    '''
    try:
        out = subprocess.run(['git', '-C', root] + list(args), capture_output=True, text=True)
    except OSError:
        if fatal:
            raise SystemExit('gen_build: git is not available - a build that cannot name its commit does not produce '
                             'a header')
        return ''
    if out.returncode != 0:
        if fatal:
            raise SystemExit('gen_build: git %s failed: %s' % (' '.join(args), out.stderr.strip()))
        return ''
    return out.stdout.strip()


def commit_from_file(root):
    '''The commit an extracted archive was cut from, from the COMMIT file snapshot.sh writes.'''
    for name in ('COMMIT', os.path.join('..', 'COMMIT')):
        path = os.path.join(root, name)
        try:
            with open(path) as f:
                sha = f.read().strip()
        except OSError:
            continue
        if len(sha) >= 7 and all(c in '0123456789abcdef' for c in sha.lower()):
            return sha[:12]
    return None

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True, help='directory to write %s into' % HEADER)
    ap.add_argument('--root', default=None, help='tree to read the commit from (default: this script\'s tree)')
    ap.add_argument('--stamp', default=None,
                    help='touch this file only when the header actually changed, so a make rule can re-run the generator '
                         'without marking every dependent out of date')
    ap.add_argument('--print-out', action='store_true',
                    help='print the path this run writes and write nothing: the generator says what it generates, so '
                         'nothing else has to keep a second list of generated names')
    args = ap.parse_args()

    if args.print_out:
        # The generator answers for its own outputs: a checker that wants to know which names in the tree are generated
        # reads this rather than a hand-kept list beside the generator, which is the drift this tree keeps finding.
        print(os.path.join(os.path.abspath(args.out), HEADER))
        return

    root = args.root or os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
    commit = git(root, 'rev-parse', '--short=12', 'HEAD')
    dirty = 1 if git(root, 'status', '--porcelain') else 0
    if not commit:
        # An extracted source archive has no .git - which is exactly what a person flashing this repository starts
        # from, and what the audit measures. host/tests/snapshot.sh writes COMMIT at the tree root and inside the
        # prefix for this: the build names the commit it was made from instead of refusing to build at all. A tree
        # with neither git nor a COMMIT file is still an error, because a build that cannot name its commit is a
        # build nobody can trace.
        commit = commit_from_file(root)
        if not commit:
            raise SystemExit('gen_build: no git commit for %s and no COMMIT file beside it' % root)
        dirty = 0

    # The release this image belongs to, when the build knows it: both workflows export QAREEN_VER
    # before this runs. Empty means a build nobody tagged - a local one - and the device says that
    # rather than inventing a version, because a version is the one fact a person holding the board
    # reads first and the one thing this project cannot afford to have wrong on the glass.
    version = os.environ.get("QAREEN_VER", "").strip()
    if version and not all(c.isalnum() or c in "-._" for c in version):
        raise SystemExit("gen_build: QAREEN_VER is not a version string: %r" % version)
    body = (
        '/* Generated by host/tests/gen_build.py. Do not edit, do not commit. */\n'
        '#pragma once\n'
        '/* The commit this image was compiled from, whether that tree was clean, and the release it\n'
        ' * belongs to (empty for a build nobody tagged). */\n'
        '#define HB_BUILD_COMMIT "%s"\n'
        '#define HB_BUILD_DIRTY  %d\n'
        '#define HB_BUILD_VERSION "%s"\n'
    ) % (commit, dirty, version)

    os.makedirs(args.out, exist_ok=True)
    path = os.path.join(args.out, HEADER)
    old = None
    if os.path.exists(path):
        with open(path, encoding='utf-8') as fh:
            old = fh.read()
    if old != body:
        with open(path, 'w', encoding='utf-8') as fh:
            fh.write(body)
        # The stamp moves only when the header did. A make rule that re-runs the generator and touches its stamp on every
        # run would mark every dependent out of date forever, which is the FORCE defect wearing a different hat.
        if args.stamp:
            with open(args.stamp, 'w', encoding='utf-8') as fh:
                fh.write(commit + (' dirty' if dirty else '') + '\n')
    print('gen_build: %s %s%s' % (path, commit, ' dirty' if dirty else ''))


if __name__ == '__main__':
    main()
