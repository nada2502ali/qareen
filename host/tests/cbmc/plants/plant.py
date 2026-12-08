#!/usr/bin/env python3
"""Apply one plant to a copy of hb_scope.c, for fill_plants.sh.

Each plant weakens the refusal path in a way F1a must catch. The file given on the command line is a copy;
this script refuses any path under components/, so a mistyped argument cannot edit the real source.
"""
import sys

REFUSAL = """    if (st != HB_TOKEN_OK) {
        snprintf(s_last_refusal, sizeof s_last_refusal, "%.63s", hb_token_status_name(st));
        HB_LOGW("scope", "token refused: %s", s_last_refusal);
        hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 3, 0);
        return HB_ERR_ARG;
    }"""

ENTRY = "hb_result_t hb_scope_install_token(const uint8_t *blob, size_t len)\n{\n"

PLANTS = {
    "drop-refusal": (REFUSAL, "    (void)st;\n"),
    "write-in-refusal": (
        "        hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 3, 0);\n        return HB_ERR_ARG;",
        "        hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 3, 0);\n"
        "        s_scope.token_installed = true;\n        return HB_ERR_ARG;",
    ),
    "write-at-entry": (ENTRY, ENTRY + "    s_scope.token_installed = true;\n"),
}


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[2] not in PLANTS:
        print("usage: plant.py <copy of hb_scope.c> {%s}" % ",".join(PLANTS), file=sys.stderr)
        return 2
    path, name = sys.argv[1], sys.argv[2]
    if not path.endswith("hb_scope.c") or "/components/" in path:
        print("refusing to plant into %s: it must be a copy, not the source" % path, file=sys.stderr)
        return 2
    src = open(path, encoding="utf-8").read()
    old, new = PLANTS[name]
    if old not in src:
        print("plant %s: anchor not found in %s" % (name, path), file=sys.stderr)
        return 1
    open(path, "w", encoding="utf-8").write(src.replace(old, new, 1))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
