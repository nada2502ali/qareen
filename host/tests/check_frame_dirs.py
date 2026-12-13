#!/usr/bin/env python3
"""Item 46: a frame directory is handed to the run, and a delete names a directory the same run creates.

Two shapes, both measured in this tree, and both make a wrong reading look clean:

  a reader naming a fixed directory   check_repaint, check_hidden_content, check_input_model and check_back_path each
                                      fell back to /tmp/hb-render when the run handed them nothing, so a green read
                                      from it was a green for whatever run had written that directory last.
  a delete naming a directory the
  run did not write into             repaint_proof.sh deleted drivehash-*.layout from /tmp/hb-render while the probe
                                      wrote into the directory the runner handed it. Under the runner the delete
                                      succeeded on nothing, so the probe's frames stayed where check_ui_copy reads
                                      screens, and the wrapper printed no line that could say so.

The rules this check enforces, and what each one can see:

  readers      a file that imports framedir does not name a frames directory. It asks framedir.handed() for the one
               the run handed it, or it is NOT RUN. A literal /tmp/hb- path or a fixed default for HB_FRAMES /
               HB_OUT_DIR is red, named with the file and the line.
  deletes      in a gate command or a shell wrapper, every directory a delete names under /tmp is created by a mkdir
               in the same command or file. A delete aimed at a directory the run did not create is red.

What this check does not see: whether the directory a delete names is the one the writer used, when both are variables.
It sees literals, which is where both defects in this tree lived. The behavioural half - the probe writing where the
run points it and a reader refusing a directory with no head - is held by framedir.describe() and by the probe's own
run, not here.

    python3 check_frame_dirs.py [--root DIR] [--selftest]

--root scans another tree, which is how the red is proved: the pre-fix files from an earlier commit are copied into a
scratch tree and this check must name them. --selftest plants both shapes in memory and requires both to be reported.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))

FRAME_LITERAL = re.compile(r"""["'](/tmp/hb-[A-Za-z0-9_./*-]*)""")
FIXED_DEFAULT = re.compile(r"""os\.environ\.get\(\s*["'](HB_FRAMES|HB_OUT_DIR)["']\s*,\s*["'][^"']+["']""")
RM = re.compile(r"\brm\s+(?:-[a-zA-Z]+\s+)*([^;&|\n]*)")
MKDIR = re.compile(r"\bmkdir\s+(?:-p\s+)?([^;&|\n]*)")


def readers(root):
    """Files that read frames - the ones the readers rule is about.

    A reader is found by what it does, not by whether it already goes through framedir: the four files that named a
    fixed directory in this tree were exactly the ones that had not been wired to it, so selecting on the import would
    have made the rule unable to see the defect it exists for. A file that opens *.layout or frames.txt reads frames;
    one that also imports framedir is counted the same way.
    """
    out = []
    for d in ("host/tests", "host/render"):
        for p in sorted(glob.glob(os.path.join(root, d, "*.py"))):
            try:
                s = open(p, encoding="utf-8").read()
            except OSError:
                continue
            if re.search(r"\*\.layout|frames\.txt|drive\.txt", s) or re.search(r"^\s*import framedir\b", s, re.M):
                out.append((p, s))
    return out


def shell_files(root):
    return [(p, open(p, encoding="utf-8").read())
            for p in sorted(glob.glob(os.path.join(root, "host/render/*.sh")))]


def gate_commands(root):
    """The gate set, read from the Makefile by its one owner (split_gates)."""
    mk = os.path.join(root, "host", "render", "Makefile")
    lines = open(mk, encoding="utf-8").read().splitlines()
    try:
        i = next(k for k, l in enumerate(lines) if l.startswith("GATES :=")) + 1
    except StopIteration:
        return []
    out = []
    for l in lines[i:]:
        m = re.match(r'\s{2}([A-Za-z0-9_-]+)="(.*)"\s*(?:\\\s*)?$', l)
        if not m:
            break
        out.append((m.group(1), m.group(2)))
    return out


def dirs_named(text, pattern):
    """The /tmp directories a command line or file names as delete targets.

    `rm -rf DIR` names the directory itself; `rm -f DIR/*.layout` names files inside it, so the directory is what has
    to exist and be the run's. The flags decide which, and reading them wrong is how a check reports /tmp - a directory
    every run shares - as if it were the one under test.
    """
    out = []
    for m in pattern.finditer(text):
        whole = m.group(0)
        recursive = re.search(r"-[a-zA-Z]*r", whole) is not None
        for tok in m.group(1).split():
            tok = tok.strip("'\"")
            if not tok.startswith("/tmp/"):
                continue
            head = re.split(r"[*?\[]", tok)[0]
            if head.endswith("/"):
                d = head
            elif recursive:
                d = head
            else:
                d = os.path.dirname(head)
            out.append(d.rstrip("/"))
    return out


HANDED = re.compile(r"\b(?:HB_OUT_DIR|HB_SWEEP_OUT|HB_FRAMES)=([^\s;&|]+)")


def created_dirs(text):
    """The /tmp directories this command or file creates: by mkdir, or by handing it to a writer.

    Two shapes create one. `mkdir -p /tmp/x/y` creates /tmp/x as well, so an ancestor counts. `HB_OUT_DIR=/tmp/x` hands
    the directory to the renderer or the sweep, which mkdir it themselves - the run creates it, just not in this
    process. Both are the run naming a directory for itself, which is what the rule asks for.
    """
    out = set()
    for m in MKDIR.finditer(text):
        for tok in m.group(1).split():
            tok = tok.strip("'\"")
            if tok.startswith("/tmp/"):
                tok = tok.rstrip("/")
                while tok.startswith("/tmp/") and tok != "/tmp":
                    out.add(tok)
                    tok = os.path.dirname(tok)
    for m in HANDED.finditer(text):
        tok = m.group(1).strip("'\"").rstrip("/")
        if tok.startswith("/tmp/"):
            out.add(tok)
    return out


def check(root):
    """Returns (lines, counts). An empty line list is the only pass."""
    bad, counts = [], {}

    rd = readers(root)
    counts["readers"] = len(rd)
    for p, s in rd:
        rel = os.path.relpath(p, root)
        for n, line in enumerate(s.splitlines(), 1):
            # A comment that names the directory to explain why the reader does not read it is not a read of it.
            code = line.split("#", 1)[0] if line.lstrip().startswith("#") else line
            for m in FRAME_LITERAL.finditer(code):
                bad.append("%s:%d names the frame directory %s; a reader asks framedir.handed() for the directory the "
                           "run wrote" % (rel, n, m.group(1)))
            if FIXED_DEFAULT.search(line):
                bad.append("%s:%d gives the frames directory a fixed default (%s); a run that hands none is NOT RUN, "
                           "not a read of somebody else's directory"
                           % (rel, n, FIXED_DEFAULT.search(line).group(0)))

    cmds = gate_commands(root)
    counts["gates"] = len(cmds)
    for name, cmd in cmds:
        made = created_dirs(cmd)
        for d in dirs_named(cmd, RM):
            if d not in made:
                bad.append("gate %s deletes inside %s and creates no such directory in the same command: the delete "
                           "runs on whatever another run left there and prints nothing either way" % (name, d))

    sh = shell_files(root)
    counts["shell"] = len(sh)
    for p, s in sh:
        made = created_dirs(s)
        rel = os.path.relpath(p, root)
        for n, line in enumerate(s.splitlines(), 1):
            if line.lstrip().startswith("#"):
                continue
            for d in dirs_named(line, RM):
                if d not in made:
                    bad.append("%s:%d deletes inside %s and this file creates no such directory: a cleanup that "
                               "succeeds on nothing looks like a cleanup that worked" % (rel, n, d))
    seen, uniq = set(), []
    for b in bad:
        if b not in seen:
            seen.add(b)
            uniq.append(b)
    return uniq, counts


def selftest():
    """Both rules, planted. Each plant must be reported; a rule that cannot fail is not an instrument."""
    import tempfile
    root = tempfile.mkdtemp(prefix="frame-dirs-selftest-")
    os.makedirs(os.path.join(root, "host", "tests"))
    os.makedirs(os.path.join(root, "host", "render"))
    planted = os.path.join("/tmp", "hb-render")   # built, not written as a literal: this file is scanned by its own rule
    open(os.path.join(root, "host", "tests", "check_planted_reader.py"), "w").write(
        "import framedir\nFRAMES = os.environ.get(\"HB_FRAMES\", \"%s\")\nprint(glob.glob('*.layout'))\n" % planted)
    open(os.path.join(root, "host", "render", "planted.sh"), "w").write(
        "#!/bin/bash\nrm -f /tmp/hb-render/planted-*.layout\n")
    open(os.path.join(root, "host", "render", "Makefile"), "w").write(
        'GATES := \\\n  planted="rm -rf /tmp/hb-planted && python3 planted.py" \\\n')
    bad, counts = check(root)
    want = ["check_planted_reader.py:2 gives the frames directory a fixed default",
            "planted.sh:2 deletes inside /tmp/hb-render",
            "gate planted deletes inside /tmp/hb-planted"]
    missing = [w for w in want if not any(w in b for b in bad)]
    if missing:
        print("check_frame_dirs selftest: FAIL - a planted defect was not reported: %s" % "; ".join(missing))
        print("  the check read %d reader(s), %d gate(s), %d shell file(s)" % (counts["readers"], counts["gates"], counts["shell"]))
        return 1
    print("check_frame_dirs selftest: 3 planted defects, 3 reported (%d reader(s), %d gate(s), %d shell file(s) read)"
          % (counts["readers"], counts["gates"], counts["shell"]))
    return 0


def main():
    args = sys.argv[1:]
    if "--selftest" in args:
        return selftest()
    root = DEFAULT_ROOT
    if "--root" in args:
        root = os.path.abspath(args[args.index("--root") + 1])
    bad, counts = check(root)
    if bad:
        print("check_frame_dirs: %d defect(s) in %d reader(s), %d gate(s), %d shell file(s) under %s:"
              % (len(bad), counts["readers"], counts["gates"], counts["shell"], root))
        for b in bad:
            print("  " + b)
        return 1
    print("check_frame_dirs: %d reader(s), %d gate(s), %d shell file(s) read; no reader names a frame directory and no "
          "delete names one the run did not create" % (counts["readers"], counts["gates"], counts["shell"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
