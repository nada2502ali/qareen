"""Render a verification report: one for a person, one for a machine."""
from .checks import SKIP, VERDICT_FAIL, VERDICT_PASS


def _row(c, verbose):
    line = "  %-4s %-58s %-6s %s" % (c.id, c.title, c.status.upper(), c.detail)
    if verbose and c.proves:
        line += "\n       proves: " + c.proves
    return line


def render_text(rep, strict=False, verbose=False):
    out = []
    out.append("Qareen evidence case: %s" % (rep.case_id or "(unknown)"))
    out.append("input    %s" % rep.input)
    out.append("device   %s" % (rep.device or "not stated in the case"))
    out.append("records  %d in the index" % rep.records)
    out.append("")

    ran = [c for c in rep.checks if c.status != SKIP]
    skipped = [c for c in rep.checks if c.status == SKIP]

    out.append("checks that ran")
    if ran:
        out.extend(_row(c, verbose) for c in ran)
    else:
        out.append("  none")
    out.append("")
    out.append("checks that did not run, and why")
    if skipped:
        out.extend(_row(c, verbose) for c in skipped)
    else:
        out.append("  none: every check had the material it needs")
    out.append("")

    failed = len(rep.failed)
    verdict = rep.verdict(strict)
    if verdict == VERDICT_FAIL and failed:
        head = "%d check(s) failed" % failed
    elif verdict == VERDICT_FAIL:
        head = "strict: %d check(s) did not run" % len(skipped)
    else:
        head = "no check failed"
    out.append("verdict: %s - %s, %d ran, %d not run" % (verdict, head, len(ran), len(skipped)))
    if verdict == VERDICT_PASS and skipped:
        out.append("this is not a clean pass: %d check(s) had nothing to run against, listed above."
                   % len(skipped))
    return "\n".join(out)


def render_json(rep, strict=False):
    return {
        "case": rep.case_id,
        "device": rep.device or None,
        "input": rep.input,
        "records": rep.records,
        "verdict": rep.verdict(strict),
        "strict": bool(strict),
        "ran": len([c for c in rep.checks if c.status != SKIP]),
        "not_run": len(rep.not_run),
        "failed": [c.id for c in rep.failed],
        "checks": [
            {"id": c.id, "title": c.title, "status": c.status,
             "detail": c.detail, "proves": c.proves}
            for c in rep.checks
        ],
    }
