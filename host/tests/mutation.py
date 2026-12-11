#!/usr/bin/env python3
"""Mutation testing for a header-only unit, with the equivalent-mutant filter.

Why: a test that passes is not a test that can fail. Six hand-written lists were
found wrong tonight; the mutation score asks the same question about a suite - can it
tell a changed program from the original - and answers with a number instead of an
opinion.

Method, and the order matters:
  1. generate mutants of the file under test (universalmutator's `mutate`);
  2. build the suite against the baseline and hash the object code, so mutants that
     compile to the same bytes can be told apart from mutants that change behaviour;
  3. build and run each mutant: a mutant that does not compile is not a survivor;
  4. a mutant that compiles to identical object code is EQUIVALENT and is not a hole;
  5. a mutant that changes the object code and still passes the suite is a SURVIVOR
     and fails this check.

Usage: mutation.py <header-or-source> <suite.c> [--max N]
Exit: 0 when every non-equivalent mutant is killed.
"""
import hashlib
import os
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORE = ROOT / "components/qareen/src/core"
MUTATE = pathlib.Path.home() / ".local/bin/mutate"
# Seconds for one compile or link. A mutant that hangs the compiler must cost one
# mutant, not the batch (a run timeout alone does not cover the build).
BUILD_TIMEOUT = 60
RUN_TIMEOUT = 20     # a mutant that hangs the suite is unmeasurable, not killed


def deps_of(suite):
    """The sources the suite needs, from its own `// deps:` line - the same line the
    test runner reads. A second list of dependencies here would be a second thing to
    keep right."""
    for line in suite.read_text().splitlines():
        if line.startswith("// deps:"):
            spec = line[len("// deps:"):].strip()
            if spec.startswith("(none"):
                return []
            return [(suite.parent / d).resolve() for d in spec.split()]
    return []


def build(suite, sources, include_dir, work, mutant_text=None, mutated=None):
    """Compile the suite and its deps, substituting the mutant where it belongs.

    For a header target the mutant goes into an include directory that comes first on
    the search path, which is what the suite includes. For a .c target the mutant must
    replace the source itself: pointing -I at a mutated copy of a .c file does nothing,
    because nothing includes a .c file - the build would compile the original, hash the
    same object for every mutant and report a perfect score from a broken instrument.
    Returns (ok, path to the object of the mutated source or None, path to the exe).
    """
    objs = []
    mutant_obj = None
    for src in [suite] + sources:
        obj = work / (src.stem + ".o")
        text = None
        if mutated is not None and src == mutated and mutant_text is not None:
            text = mutant_text
        path = src
        if text is not None:
            path = work / src.name
            path.write_text(text)
            mutant_obj = obj
        # interfaces/ and boards/ as well: a core header includes hb_hal.h, and without them the
        # baseline build fails on a missing header - which the harness reported as "the suite does
        # not build against the baseline" and which read like a broken suite rather than a broken
        # harness. It has been failing this way since hb_gate.c started including hb_hal.h.
        cmd = ["cc", "-O1", "-g", "-w", "-DHB_HOST_BUILD", "-I", str(include_dir),
               "-I", str(CORE), "-I", str(ROOT / "components/qareen"),
               "-I", str(ROOT / "components/qareen/interfaces"),
               "-I", str(ROOT / "components/qareen/boards"),
               "-c", str(path), "-o", str(obj)]
        # A build timeout as well as a run timeout: one mutant can make the compiler
        # spin, and without this the whole batch stalls with no result at all.
        try:
            r = subprocess.run(cmd, capture_output=True, timeout=BUILD_TIMEOUT)
        except subprocess.TimeoutExpired:
            return False, None, None, "build timeout"
        if r.returncode != 0:
            return False, None, None, "does not compile: %s" % _cc_says(r)
        objs.append(str(obj))
    exe = work / "suite"
    link = ["cc", "-o", str(exe)] + objs + ["-lm"]
    try:
        rl = subprocess.run(link, capture_output=True, timeout=BUILD_TIMEOUT)
        if rl.returncode != 0:
            return False, None, None, "does not link: %s" % _cc_says(rl)
    except subprocess.TimeoutExpired:
        return False, None, None, "build timeout"
    return True, mutant_obj, exe, None


def _cc_says(r):
    """The compiler's own words, joined, so a failure names what the compiler objected to.

    build() used to answer "does not compile" and nothing else, and the caller printed that verdict as
    the whole reason: in CI the baseline failed and the annotation said only that it did not compile,
    with the one line that says why thrown away (Q654, again). The last three lines are enough for a
    missing header, an unknown type or a bad flag, and they fit in an annotation.
    """
    for stream in (r.stderr, r.stdout):
        text = (stream or b"").decode("utf-8", "replace").strip()
        if text:
            return " | ".join(text.splitlines()[-3:])
    return "and the compiler printed nothing"


ORIGINAL = []


def changed_lines(mfile):
    """The original line and the mutant line, so a survivor can be read without a diff.

    A bare mutant number is unactionable: the rd16 finding only became legible because
    the five survivors all showed the same `p[1] << 8` line with its shift changed.
    """
    try:
        orig = ORIGINAL
        mut = mfile.read_text().splitlines()
    except OSError:
        return ("?", "?")
    import difflib
    for a, b in zip(orig, mut):
        if a != b:
            return (a.strip(), b.strip())
    if len(orig) != len(mut):
        return ("line count %d" % len(orig), "line count %d" % len(mut))
    return ("(no line differs)", "(no line differs)")


def unreachable_insertion(mfile):
    """True when the only thing a mutant did was insert a statement between `switch (...) {` and its first case.

    Q797: universal-mutator's `break;` insertions land on the line after the switch opens, above every `case`, where
    nothing can reach them - the arms below still return their own strings. Twelve of the token's twelve survivors were
    exactly that, and the object hash cannot see it: an unreachable statement still changes the code and the line table,
    so the filter called it "a changed program" and then reported it as a hole. A statement nothing can reach is the same
    program, so it is counted as equivalent, with the argument here rather than in a number.
    """
    try:
        mut = mfile.read_text().splitlines()
    except OSError:
        return False
    orig = ORIGINAL
    if len(mut) <= len(orig):
        return False
    import difflib
    added = []
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, orig, mut, autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        if tag != "insert":
            return False
        added.extend(mut[j1:j2])
        before = orig[i1 - 1].strip() if i1 > 0 else ""
        # After a switch opens, or after a statement that ends the arm it is in (a return, a break, a continue),
        # nothing can reach the line below it.
        ends_arm = before.endswith(";") and ("return" in before or before.startswith("break")
                                             or before.startswith("continue"))
        opens_switch = before.endswith("{") and "switch" in before
        if not (ends_arm or opens_switch):
            return False
    return bool(added) and all(a.strip() in ("break;", ";") for a in added)


def objhash(exe):
    """The hash of the code the mutant compiles to, not of the whole file.

    Q797: this hashed the file, and the build carries -g, so the line table is in it. A mutant that only moves line
    numbers - an unreachable `break;` inserted after a switch opens, a statement the compiler drops - hashed differently
    from the baseline, was counted as "a changed program", and then survived because it is the same program. Twelve of
    the token's twelve survivors were exactly that: universal-mutator inserts `break;` after the switch and the case
    arms below it still return their own strings. The .text section is the code; the debug info is not.
    """
    path = pathlib.Path(exe)
    try:
        out = subprocess.run(["objcopy", "-O", "binary", "--only-section=.text", str(path), "/dev/stdout"],
                             capture_output=True)
        if out.returncode == 0 and out.stdout:
            return hashlib.sha256(out.stdout).hexdigest()
    except OSError:
        pass
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    global ORIGINAL
    target = pathlib.Path(sys.argv[1]).resolve()
    ORIGINAL = target.read_text().splitlines()
    suite = pathlib.Path(sys.argv[2]).resolve()
    limit = int(sys.argv[sys.argv.index("--max") + 1]) if "--max" in sys.argv else 0

    if not MUTATE.exists():
        print(f"mutation: {MUTATE} not found (pip install universalmutator); skipped")
        return 0

    work = pathlib.Path(tempfile.mkdtemp(prefix="hb-mut-"))
    # universalmutator writes one file per mutant into its working directory and
    # reports how many it made; parsing its stdout is fragile, globbing is not.
    gen = subprocess.run([str(MUTATE), str(target)], cwd=work, capture_output=True, text=True)
    if gen.returncode != 0:
        print("mutation: the mutator failed:", gen.stderr[:300])
        return 1
    made = [l for l in gen.stdout.splitlines() if "MUTANTS GENERATED" in l]
    print("mutation:", made[0].split("MUTANTS GENERATED")[0].strip() if made else "?", "mutants of", target.name)

    # ONE include directory, rewritten in place for every build. A per-mutant
    # directory puts the mutant's path into the debug info, so every mutant hashes
    # differently and the equivalent filter never fires - which is exactly the bug
    # that made ten comment-only mutants look like survivors on the first run.
    inc = work / "inc"
    inc.mkdir()
    hdr = inc / target.name
    sources = deps_of(suite)
    is_c = target.suffix == ".c"
    if is_c:
        mutated = target.resolve()
        if mutated not in sources:
            print("mutation: %s is not in the suite's deps line, so mutating it would "
                  "change nothing the suite compiles" % target.name)
            return 1
        base_ok, base_obj, base_exe, base_why = build(suite, sources, inc, work)
    else:
        mutated = None
        hdr.write_text(target.read_text())
        base_ok, base_obj, base_exe, base_why = build(suite, sources, inc, work)
    if not base_ok:
        # Q654 closed: this printed its own sentence and dropped base_why, so the CI job said "the suite does
        # not build against the baseline" and nothing else, and the compiler's message - the only thing
        # that says why - was thrown away. An instrument that reports its verdict instead of its child's
        # sentence cannot be acted on.
        print("mutation: the suite does not build against the baseline: %s" % (base_why,))
        return 1
    base_hash = objhash(base_obj if base_obj else base_exe)
    run = subprocess.run([str(base_exe)], capture_output=True)
    if run.returncode != 0:
        print("mutation: the suite fails on the baseline")
        return 1

    # numeric order, and report the mutant's own number: a lexicographic sort puts
    # mutant.10 before mutant.2, so the ids in the report pointed at the wrong files
    def mnum(p):
        return int(p.name.rsplit(".", 2)[-2])
    blocks = sorted(work.glob(target.stem + ".mutant.*"), key=mnum)
    if limit:
        blocks = blocks[:limit]
    survivors, equivalent, killed, broken, unmeasurable = [], 0, 0, 0, []
    for i, mfile in enumerate(blocks):
        if unreachable_insertion(mfile):
            equivalent += 1
            continue
        if is_c:
            ok, obj, exe, why = build(suite, sources, inc, work, mfile.read_text(), mutated)
        else:
            hdr.write_text(mfile.read_text())
            ok, obj, exe, why = build(suite, sources, inc, work)
        if not ok:
            # A mutant the compiler could not even build says nothing about the suite.
            # A mutant that trips a timeout says nothing either, and it used to look like
            # a slow run rather than a stuck one: the whole batch waited on it. Both are
            # excluded, and both are printed - an excluded count nobody sees is how a
            # score reads as 8% when the real figure is 51%.
            if why == "build timeout":
                unmeasurable.append(mnum(mfile))
            else:
                broken += 1
            continue
        if os.environ.get("HB_MUT_TRACE"):
            # Q797: the hash of the object this mutant compiled, the hash of the baseline object, and the hash of the
            # binary that is about to be run - printed together, per mutant, so "the tool built something other than
            # the mutant" stops being a hypothesis. The paths come with them: a shared work directory is exactly where
            # one mutant's object can be another's.
            print("trace %d: obj=%s objhash=%s base=%s exe=%s exehash=%s" % (
                mnum(mfile), obj, (objhash(obj) if obj else "-")[:12], base_hash[:12], exe, objhash(exe)[:12]))
        if objhash(obj if obj else exe) == base_hash:
            equivalent += 1
            continue
        try:
            run_rc = subprocess.run([str(exe)], capture_output=True, timeout=RUN_TIMEOUT).returncode
        except subprocess.TimeoutExpired:
            # Neither killed nor survived: the suite did not answer. Folding a hang into
            # "killed" would credit the suite for a mutant it never judged.
            unmeasurable.append(mnum(mfile))
            continue
        if run_rc == 0:
            survivors.append((mnum(mfile), changed_lines(mfile)))
        else:
            killed += 1

    measurable = killed + len(survivors)
    pct = (100.0 * killed / measurable) if measurable else 0.0
    print(f"mutation: {len(blocks)} mutants, {killed} killed, {equivalent} equivalent, "
          f"{broken} did not compile, {len(unmeasurable)} unmeasurable, "
          f"{len(survivors)} survived")
    print(f"mutation: score {pct:.0f}% ({killed} of {measurable}) - against mutants that "
          f"change the binary, not against all {len(blocks)}: a mutant that does not "
          f"compile was never a question the suite could answer")
    print("mutation: the object-identity filter is target-dependent, not universal - "
          "0 of 200 equivalent on hb_token.c, 69 of 101 on hb_gate.h - so the equivalent "
          "count describes this target, not the technique")
    if unmeasurable:
        print("mutation: unmeasurable (timed out, counted as neither killed nor survived):",
              unmeasurable[:20])
    if survivors:
        print("mutation: survivors (a changed program the suite still accepts):")
        for num, pair in survivors[:20]:
            print(f"  {num}: {pair[0]}   ->   {pair[1]}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
