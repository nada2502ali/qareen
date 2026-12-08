#!/usr/bin/env python3
"""negative_controls - every checker in the tree has a control, and the control both ways.

A checker nobody has watched fail is not evidence. The rule this enforces is that each check_*.py in
host/tests is registered here with a control that produces both answers:

  * a copy where the behaviour the checker is about is RIGHT, where the checker must exit 0; and
  * a copy where that behaviour is BROKEN, where it must exit non-zero.

Where the tree itself is one of those copies, the plant for that side is None and the tree is used -
which is the honest reading of "red at HEAD" (a row whose defect is open) and of a checker that is
green because the fix landed.

Three failures this harness treats as failures rather than as skips, because each one is a way a
control becomes a story:
  * a checker in host/tests that is registered nowhere (no control, no documented reason);
  * a plant whose anchor text is not in the tree - the code moved and the control silently stopped
    testing anything;
  * a control that gives the same answer in both directions, which is a checker measuring something
    other than what it claims.

Usage:
  negative_controls.py <tree>            run every control and report one line per checker
  negative_controls.py <tree> --list     print the checkers that have a control, one per line

Exit 0 only when every checker is registered and every registered control gives both answers.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

# ---------------------------------------------------------------- plants
# Each plant edits a copy of the tree. Every one asserts its anchor is present: a plant that cannot
# find the code it was written against must fail loudly, not pass by doing nothing.


def _sub(root, rel, old, new, count=1):
    p = root / rel
    s = p.read_text(encoding="utf-8")
    if old not in s:
        raise SystemExit("plant anchor missing in %s: %r" % (rel, old[:70]))
    p.write_text(s.replace(old, new, count), encoding="utf-8")


def fix_record_width(root):
    """The measurement names the same arguments the write does (Q370)."""
    rel = "components/qareen/src/core/hb_evidence.c"
    _sub(root, rel,
         '                filename, (unsigned)len, sha_placeholder, source_app ? source_app : "?",',
         '                fname, (unsigned)len, sha_placeholder, source_app ? source_app : "?",')
    _sub(root, rel,
         '                (long)0, hb_time_source_str(), 0ULL,',
         '                (long)t, hb_time_source_str(), (unsigned long long)(esp_timer_get_time() / 1000),')


def fix_log_window(root):
    """A loss-window sentence in the code and in a doc, and no persistence claim on the page (Q472)."""
    sent = ("Loss window: a power cut can lose the lines still in the buffer and the lines written since "
            "the last flush.")
    p = root / "components/qareen/src/core/hb_log.c"
    p.write_text("// " + sent + "\n" + p.read_text(encoding="utf-8"), encoding="utf-8")
    d = root / "docs/GATES.md"
    d.write_text(d.read_text(encoding="utf-8") + "\n" + sent + "\n", encoding="utf-8")
    _sub(root, "components/qareen/src/apps/app_logs.c",
         '"persist: %s   dropped: %lu"', '"log write path: %s   dropped: %lu"')


def fix_refusal_drawn(root):
    """The refusal reaches a note the render path draws (Q478)."""
    rel = "components/qareen/src/apps/app_mission.c"
    old = '    if (r != HB_OK) HB_LOGW("mission", "token refused: %s", hb_scope_last_refusal());'
    _sub(root, rel, old, old + '\n    if (r != HB_OK) hb_app_note(s_body, hb_scope_last_refusal(), HB_C_WARN);')


def fix_scope_record(root):
    """Every scope-lifecycle site reaches a record path (Q480, as a frame)."""
    rel = "components/qareen/src/core/hb_scope.c"
    rec = '    hb_effect_record_ungated(HB_EFFECT_NONE, 0, "scope", HB_OK, NULL);\n'
    _sub(root, rel, "    s_scope.active = true;\n    s_scope.token_installed = false;",
         "    s_scope.active = true;\n" + rec + "    s_scope.token_installed = false;")
    _sub(root, rel, "    s_scope.token_installed = true;", rec + "    s_scope.token_installed = true;")
    _sub(root, rel, "        s_scope.active = false;\n        return false;",
         rec + "        s_scope.active = false;\n        return false;")


def break_scope_id(root):
    """A second assignment of the assessment id, outside hb_scope_begin (Q218)."""
    rel = "components/qareen/src/core/hb_scope.c"
    old = "    s_scope.token_installed = true;"
    _sub(root, rel, old, '    snprintf(s_scope.id, sizeof(s_scope.id), "ASM-%04u", (unsigned)(++s_seq));\n' + old)


def break_web_tokens(root):
    """A handler that touches the request with no token check (Q156)."""
    rel = "components/qareen/src/net/hb_web.c"
    _sub(root, rel, '    if (!token_ok(r)) return deny(r, "token required");\n', "")


def break_dev_key_guard(root):
    """The development key defined outside the host-build guard (Q89)."""
    rel = "components/qareen/src/core/hb_keys.h"
    _sub(root, rel, "#ifdef HB_HOST_BUILD\n", "")


def break_silent_return(root):
    """A silent return that the baseline does not list (the check's own subject)."""
    rel = "components/qareen/src/core/hb_log.c"
    _sub(root, rel, "static bool s_persist;", "static bool s_persist;\nstatic void nc_probe(int x) { if (x != 0) return; }")


def fix_event_wiring(root):
    """One subscriber per published type, so no event goes to nobody (Q477)."""
    p = root / "components/qareen/src/core/hb_event_wiring_probe.c"
    p.write_text(
        '#include "hb_event.h"\n'
        "static void cb(const hb_event_t *e, void *ctx) { (void)e; (void)ctx; }\n"
        "void hb_event_wire_probe(void)\n{\n"
        "    hb_event_subscribe(HB_EV_APP_CRASHED, cb, 0);\n"
        "    hb_event_subscribe(HB_EV_PERM_CHANGED, cb, 0);\n"
        "    hb_event_subscribe(HB_EV_PERM_DENIED, cb, 0);\n"
        "    hb_event_subscribe(HB_EV_SCOPE_CHANGED, cb, 0);\n}\n",
        encoding="utf-8")


def break_citations(root):
    """A citation of a row that exists nowhere."""
    rel = "components/qareen/src/core/hb_log.c"
    _sub(root, rel, "static bool s_persist;", "static bool s_persist;  /* Q99999 */")


def fix_citations(root):
    """The two unresolved citations in the CI workflow removed, so every cited number resolves."""
    p = root / ".github/workflows/gates.yml"
    if not p.exists():
        raise SystemExit("plant anchor missing: .github/workflows/gates.yml")
    keep = [l for l in p.read_text(encoding="utf-8").splitlines(True) if "Q108" not in l and "Q109" not in l]
    p.write_text("".join(keep), encoding="utf-8")
    # Q477 is cited by the checker that reports it, in the tree's own host/tests copy: drop that citation too,
    # or the copy still has an unresolved number and the control measures the wrong thing.
    for q in (root / "host" / "tests").glob("check_event_wiring.py"):
        q.write_text(q.read_text(encoding="utf-8").replace("Q477", "the row this checker reports"), encoding="utf-8")


CONTROLS = {
    "check_silent_return.py": {"fix": None, "break": break_silent_return},
    "check_event_wiring.py": {"fix": fix_event_wiring, "break": None},
    "check_citations.py": {"fix": fix_citations, "break": break_citations},
    "check_record_width.py": {"fix": fix_record_width, "break": None},
    "check_log_window.py": {"fix": fix_log_window, "break": None},
    "check_refusal_drawn.py": {"fix": fix_refusal_drawn, "break": None},
    "check_scope_record.py": {"fix": fix_scope_record, "break": None},
    "check_scope_id.py": {"fix": None, "break": break_scope_id},
    "check_web_tokens.py": {"fix": None, "break": break_web_tokens},
    "check_dev_key_guard.py": {"fix": None, "break": break_dev_key_guard},
}

# Checkers in the tree that nobody has written a control for yet, each with the reason it is still
# here. The list may only shrink: a checker added to the tree must arrive with a control, and the
# cap is the count measured when the list was made, so growth fails the run.
UNCONTROLLED = {
    # The builder's own checkers: no control written, and the audit has not written one for a checker it
    # did not write. Each entry leaves this list with a control, not with a decision.
    "check_applayer.py": "builder's checker, no control",
    "check_callers.py": "builder's checker, no control",
    "check_caps.py": "builder's checker, no control",
    "check_cbmc.py": "builder's checker, no control",
    "check_codes.py": "builder's checker, no control",
    "check_console.py": "builder's checker, no control",
    "check_device_compile.py": "builder's checker, no control",
    "check_empty.py": "builder's checker, no control",
    "check_fonts.py": "builder's checker, no control",
    "check_frames.py": "builder's checker, no control",
    "check_hooks.py": "builder's checker, no control",
    "check_names.py": "builder's checker, no control",
    "check_prints.py": "builder's checker, no control",
    "check_protected.py": "builder's checker, no control",
    "check_queue.py": "builder's checker, no control",
    "check_reach.py": "builder's checker, no control",
    "check_release.py": "builder's checker, no control",
    "check_removed.py": "builder's checker, no control",
    "check_stubs.py": "builder's checker, no control",
    "check_tests.py": "builder's checker, no control",
    "check_ungated.py": "builder's checker, no control",
    # The audit's own, in cost order: each needs a plant on both sides.
    "check_absence_proof.py": "control owed: plant a function that reports absence with no positive test",
    "check_auth_record.py": "control owed: plant a discarded authorisation-record result",
    "check_chain_reload.py": "control owed: plant a reader that skips chain_load()",
    "check_count_raise.py": "control owed: plant the append before the raise",
    "check_records.py": "control owed: plant a state change with no record path",
    "check_register.py": "control owed: plant a row cited in the page but absent from the register",
    "check_result_codes.py": "control owed: plant two codes on one value",
    "check_rollback_boundary.py": "control owed: plant a softened rollback sentence",
    "check_token_display.py": "control owed: plant a screen that shows a raw token",
    "check_web_token_transport.py": "control owed: plant a query-string token read",
}
UNCONTROLLED_CAP = 31


def run_checker(tree, name):
    path = tree / "host" / "tests" / name
    if not path.exists():
        return 99, "no %s in this tree" % name
    env = dict(os.environ, QAREEN_ROOT=str(tree))
    p = subprocess.run([sys.executable, str(path), str(tree)], capture_output=True, text=True, env=env)
    last = (p.stdout.strip().splitlines() or [""])[-1]
    return p.returncode, last


def copy_tree(tree, dest):
    shutil.copytree(tree, dest, symlinks=True)


def main():
    if len(sys.argv) < 2 or not os.path.isdir(sys.argv[1]):
        sys.exit("usage: negative_controls.py <tree> [--list]")
    tree = pathlib.Path(sys.argv[1]).resolve()
    tests = tree / "host" / "tests"
    if not tests.is_dir():
        sys.exit("negative_controls: no host/tests under %s" % tree)
    present = sorted(p.name for p in tests.glob("check_*.py"))
    if len(sys.argv) > 2 and sys.argv[2] == "--list":
        for n in sorted(CONTROLS):
            print(n)
        return 0
    if len(sys.argv) > 2 and sys.argv[2] == "--report":
        # One line per registered checker: "holds <name>" or "fails <name>". The runner reads this so a
        # green in its total is a checker whose control holds, not merely a checker somebody registered.
        with tempfile.TemporaryDirectory(prefix="ncr-") as tmp:
            tmp = pathlib.Path(tmp)
            for name in sorted(CONTROLS):
                spec = CONTROLS[name]
                if name not in present:
                    print("fails %s" % name)
                    continue
                if spec.get("fix") is None:
                    g_rc, _ = run_checker(tree, name)
                else:
                    d = tmp / ("g-" + name)
                    copy_tree(tree, d)
                    spec["fix"](d)
                    g_rc, _ = run_checker(d, name)
                if spec.get("break") is None:
                    r_rc, _ = run_checker(tree, name)
                else:
                    d = tmp / ("r-" + name)
                    copy_tree(tree, d)
                    spec["break"](d)
                    r_rc, _ = run_checker(d, name)
                print("%s %s" % ("holds" if (g_rc == 0 and r_rc != 0) else "fails", name))
        return 0

    bad = 0
    for n in present:
        if n not in CONTROLS and n not in UNCONTROLLED:
            print("FAIL unproven   %-34s no control registered and no reason recorded" % n)
            bad = 1
        elif n in UNCONTROLLED:
            print("unproven        %-34s %s" % (n, UNCONTROLLED[n]))
    if len(UNCONTROLLED) > UNCONTROLLED_CAP:
        print("FAIL uncontrolled list holds %d entries, over its %d - it may not grow"
              % (len(UNCONTROLLED), UNCONTROLLED_CAP))
        bad = 1

    with tempfile.TemporaryDirectory(prefix="nc-") as tmp:
        tmp = pathlib.Path(tmp)
        for name in sorted(CONTROLS):
            if name not in present:
                print("FAIL missing     %-34s registered here but not in the tree" % name)
                bad = 1
                continue
            spec = CONTROLS[name]
            if spec.get("fix") is None and spec.get("break") is None:
                print("FAIL no-control  %-34s neither direction has a plant" % name)
                bad = 1
                continue
            # green direction
            if spec.get("fix") is None:
                g_rc, g_last = run_checker(tree, name)
                g_where = "tree"
            else:
                d = tmp / ("g-" + name)
                copy_tree(tree, d)
                spec["fix"](d)
                g_rc, g_last = run_checker(d, name)
                g_where = "plant"
            # red direction
            if spec.get("break") is None:
                r_rc, r_last = run_checker(tree, name)
                r_where = "tree"
            else:
                d = tmp / ("r-" + name)
                copy_tree(tree, d)
                spec["break"](d)
                r_rc, r_last = run_checker(d, name)
                r_where = "plant"
            if g_rc == 0 and r_rc != 0:
                print("control holds   %-34s green on %s, red on %s" % (name, g_where, r_where))
            else:
                print("CONTROL FAILS   %-34s green-on-%s rc=%d (%s); red-on-%s rc=%d (%s)"
                      % (name, g_where, g_rc, g_last[:60], r_where, r_rc, r_last[:60]))
                bad = 1
    print("negative_controls: %d registered, %d without a control, %s"
          % (len(CONTROLS), len(UNCONTROLLED), "all hold" if bad == 0 else "not all hold"))
    return bad


if __name__ == "__main__":
    sys.exit(main())
