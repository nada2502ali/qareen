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
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORE = ROOT / "components/qareen/src/core"
MUTATE = pathlib.Path.home() / ".local/bin/mutate"


def build(suite, include_dir, out):
    cmd = ["cc", "-O1", "-g", "-w", "-DHB_HOST_BUILD", "-I", str(include_dir),
           "-I", str(CORE), "-I", str(ROOT / "components/qareen"),
           str(suite), "-o", str(out)]
    return subprocess.run(cmd, capture_output=True)


def objhash(exe):
    # The executable carries the compiled logic; hashing it is the cheapest stable
    # stand-in for "does this mutant change the program".
    return hashlib.sha256(pathlib.Path(exe).read_bytes()).hexdigest()


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    target = pathlib.Path(sys.argv[1]).resolve()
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
    hdr.write_text(target.read_text())
    base_exe = work / "base.exe"
    r = build(suite, inc, base_exe)
    if r.returncode != 0:
        print("mutation: the suite does not build against the baseline")
        return 1
    base_hash = objhash(base_exe)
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
    survivors, equivalent, killed, broken = [], 0, 0, 0
    for i, mfile in enumerate(blocks):
        hdr.write_text(mfile.read_text())
        exe = work / f"m{i}.exe"
        if build(suite, inc, exe).returncode != 0:
            broken += 1
            continue
        if objhash(exe) == base_hash:
            equivalent += 1
            continue
        if subprocess.run([str(exe)], capture_output=True).returncode == 0:
            survivors.append(mnum(mfile))
        else:
            killed += 1

    print(f"mutation: {len(blocks)} mutants, {killed} killed, {equivalent} equivalent, "
          f"{broken} did not compile, {len(survivors)} survived")
    if survivors:
        print("mutation: survivors (a changed program the suite still accepts):",
              survivors[:20])
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
