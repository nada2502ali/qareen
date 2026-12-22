#!/usr/bin/env python3
"""Does every path these documents cite resolve, and is it in git?

Two documents point at other documents as evidence: the queue, where an item says its study or review is somewhere, and
this gate document, where a row says where the rule comes from. A citation that resolves to nothing reads as evidence
and is not evidence, which is the same defect as a queue row that claims a consumer the tree does not have.

It happened here. 6a37803f removed his working notes from the repository and added the docs/PLAN/* ignore rule; twelve
of the queue's 81 items and its header line went on citing documents that were no longer anywhere - not in the working
tree, not in git - and nothing noticed for weeks, because a path inside backticks looks exactly like a path that works.

So the rule has two halves, and the second is the one that makes this more than a file-existence test:

  1. the path exists, and
  2. git tracks it.

A file that exists in one working tree and not in git is a citation a reader of the repository cannot follow. That is
the exact shape of what went wrong: the files were present in the author's checkout, ignored by git, and cited as if
they were in the repository.

    python3 host/tests/check_doc_paths.py              # the documents this check owns
    python3 host/tests/check_doc_paths.py FILE...      # what it would say about other copies, for the red proof

Exit 1 and a line per unresolved path, naming it and saying which half failed.
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]

# The documents that cite other documents as evidence. A document added here is one that can rot in a way this sees.
DOCS = ["docs/PLAN/QUEUE.md", "docs/GATES.md"]

# D22: the population that carried the defect was never the documents. Five comments in the tree cited four documents
# .gitignore keeps out of the repository, and this check read two .md files - so the fix for D8 landed in the checker
# and not over the sources it was written for. Every C and C++ source outside the vendored tree is read now, and a
# citation there is a `docs/...` path in the file: a comment cannot put it in backticks and mean something else.
SRC_ROOTS = ["components", "host", "main"]
SRC_SKIP = ("host/vendor/", "components/lvgl/")   # vendored trees cite their own upstream docs
SRC_EXT = (".c", ".h", ".cc", ".cpp", ".hpp")
# Longest alternative first: with `c` before `css`, "style.css" matched as "style.c" and the check reported a
# citation nobody wrote.
CITE_SRC = re.compile(r"(docs/[A-Za-z0-9._/-]+\.(?:css|tsx|png|patch|json|md|py|sh|tsv|txt|cpp|cc|c|h))")

# A citation is a path inside backticks: prose mentions of a file name are not claims that it exists. The extension
# list is what makes it a path rather than a word, and a directory citation (`docs/AUDIT/`) is a place, not a file.
CITE = re.compile(r"`((?:docs|host|components|site)/[A-Za-z0-9._/-]+\.(?:md|py|sh|json|patch|tsv|txt|c|h))`")

# D8: a bare file name in backticks is a citation too, and the regex above could not see one - so a row citing
# `ITEM-Q400-CRASH.md` survived a gate written to catch exactly that. A bare name resolves against the citing
# document's own directory first, then the tree root, because that is how a reader follows it.
CITE_BARE = re.compile(r"`([A-Za-z0-9._-]+\.(?:md|py|sh|json|patch|tsv|txt|c|h))`")

# Names that are prose rather than citations: a file the document is talking about by name, where the file is
# somewhere this check does not resolve (another project's file, a name in an example, a file the device writes).
BARE_ALLOW = {
    "system.log",           # the log the device writes, not a file in this tree
    "manifest.bin",         # a file on the card
    "manifest.sig",
    "sdkconfig.defaults",
    "frames.txt",           # written by the renderer beside its frames
    "note-0001.txt",        # a file a case capture writes
    "hb_probe_uncalled.c",  # a name planted for a red proof, never a file in the tree
    "stubs.c",              # a per-file coverage table names it by basename; two exist, and the row is not a citation
}


def tracked(rel):
    """Is this path in git? A path that is not is one a reader of the repository cannot open."""
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "--error-unmatch", "--", rel],
                         capture_output=True, text=True)
    return out.returncode == 0


def index_by_basename():
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files"], capture_output=True, text=True)
    idx = {}
    for line in out.stdout.splitlines():
        idx.setdefault(pathlib.Path(line).name, []).append(line)
    return idx


BY_BASENAME = {}


def main(argv):
    global BY_BASENAME
    BY_BASENAME = index_by_basename()
    docs = argv[1:] or DOCS
    cited = {}
    for rel in docs:
        path = ROOT / rel
        if not path.exists():
            print(f"check_doc_paths: {rel} is not in the tree, so it cites nothing")
            return 1
        text = path.read_text(encoding="utf-8")
        for m in CITE.finditer(text):
            cited.setdefault(m.group(1), set()).add(rel)
        for m in CITE_BARE.finditer(text):
            name = m.group(1)
            if name in BARE_ALLOW:
                continue
            here = (pathlib.Path(rel).parent / name).as_posix()
            if (ROOT / here).exists():
                cited.setdefault(here, set()).add(rel)
                continue
            if (ROOT / name).exists():
                cited.setdefault(name, set()).add(rel)
                continue
            # A bare name a reader follows by searching the tree: unique by basename is a citation, several is an
            # ambiguity the document has to resolve, and none is the defect this check is for.
            hits = BY_BASENAME.get(name, [])
            if len(hits) == 1:
                cited.setdefault(hits[0], set()).add(rel)
            elif len(hits) > 1:
                cited.setdefault(name + " (ambiguous: %d in the tree)" % len(hits), set()).add(rel)
            else:
                cited.setdefault(name, set()).add(rel)

    # D22: the sources, in the default run only - the red proof passes files explicitly and is about those files.
    src_read = 0
    if not argv[1:]:
        for root in SRC_ROOTS:
            base = ROOT / root
            if not base.exists():
                continue
            for path in sorted(base.rglob("*")):
                if path.suffix not in SRC_EXT:
                    continue
                rel = path.relative_to(ROOT).as_posix()
                if any(rel.startswith(skip) for skip in SRC_SKIP):
                    continue
                src_read += 1
                text = path.read_text(encoding="utf-8", errors="replace")
                for i, line in enumerate(text.splitlines(), 1):
                    for m in CITE_SRC.finditer(line):
                        cited.setdefault(m.group(1), set()).add(f"{rel}:{i}")

    unresolved = []
    for target, where in sorted(cited.items()):
        if not (ROOT / target).exists():
            unresolved.append((target, "not in the tree", sorted(where)))
        elif not tracked(target):
            unresolved.append((target, "in the tree but not in git", sorted(where)))

    for target, why, where in unresolved:
        print(f"check_doc_paths: {target} - {why}, cited by {', '.join(where)}")

    print(f"check_doc_paths: {len(cited)} path(s) cited across {len(docs)} document(s) and {src_read} source(s), "
          f"{len(unresolved)} unresolved")
    return 1 if unresolved else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
