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

# A citation is a path inside backticks: prose mentions of a file name are not claims that it exists. The extension
# list is what makes it a path rather than a word, and a directory citation (`docs/AUDIT/`) is a place, not a file.
CITE = re.compile(r"`((?:docs|host|components|site)/[A-Za-z0-9._/-]+\.(?:md|py|sh|json|patch|tsv|txt|c|h))`")


def tracked(rel):
    """Is this path in git? A path that is not is one a reader of the repository cannot open."""
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "--error-unmatch", "--", rel],
                         capture_output=True, text=True)
    return out.returncode == 0


def main(argv):
    docs = argv[1:] or DOCS
    cited = {}
    for rel in docs:
        path = ROOT / rel
        if not path.exists():
            print(f"check_doc_paths: {rel} is not in the tree, so it cites nothing")
            return 1
        for m in CITE.finditer(path.read_text(encoding="utf-8")):
            cited.setdefault(m.group(1), set()).add(rel)

    unresolved = []
    for target, where in sorted(cited.items()):
        if not (ROOT / target).exists():
            unresolved.append((target, "not in the tree", sorted(where)))
        elif not tracked(target):
            unresolved.append((target, "in the tree but not in git", sorted(where)))

    for target, why, where in unresolved:
        print(f"check_doc_paths: {target} - {why}, cited by {', '.join(where)}")

    print(f"check_doc_paths: {len(cited)} path(s) cited across {len(docs)} document(s), "
          f"{len(unresolved)} unresolved")
    return 1 if unresolved else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
