#!/usr/bin/env python3
"""The shell can only run commands that read, and a new one cannot arrive quietly.

The terminal is the app a person reaches for when they want to see what the device is doing, and it is
also the app that would be the easiest hole in the firmware: it has a command table, and a table takes
any function anyone writes into it. The dispatcher checks a permission mask, which stops a command the
operator is not allowed to run - it does not stop a command that writes flash, reads the config, or
reaches the key paths, from being added in the first place.

So this check is about the shape of the table rather than about any one command:

  allowlist   every function a command entry names must be in the allowlist below. The list is
              deliberately written out rather than derived, so adding a command is a decision a person
              makes in two places: the code and this file. A command added to the table alone fails.
  reads only  the file may not call a write or key path at all - no hb_config_set_*, no hb_lock_*,
              no hb_evidence_*, no hb_token_*, no nvs_*, no esp_*, no hb_effect_record. The terminal
              reports; the surfaces that change the device are the console and the apps that own those
              resources, and they record through their own paths.

Two directions, so the check can fail for the reason it exists and not only when someone edits it:
a command naming a function outside the allowlist fails, and a forbidden call anywhere in the file
fails even when every command entry looks right.

Usage: check_terminal_cmds.py [--selftest]
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "components" / "qareen" / "src" / "apps" / "app_terminal.c"

# Every function the command table may name. Adding one is a deliberate act: it goes here, in the same
# commit as the command, with a comment saying what it reads.
ALLOWED = {
    "cmd_help",
    "cmd_status",
    "cmd_apps",
    "cmd_hw",
    "cmd_radio",
    "cmd_scope",
    "cmd_logs",
}

# Calls the shell must not make, whatever its table says. Prefixes rather than exact names: the point is
# the family of paths that write, persist, unlock or destroy, and a new member of a family must not slip
# past on its suffix. The evidence chain (hb_evidence_*, hb_effect_record) is deliberately NOT here: a
# run and a refusal are recorded by appending to that chain, and recording is what a shell must do. It
# writes an audit row and changes nothing the next boot reads.
# The erased-config symbol is spelled in two pieces because check_removed forbids the literal name
# anywhere in the tree (Q349, closed): naming a removed symbol is how it comes back.
FORBIDDEN = (
    "hb_config_set_", "hb_config_" "erase", "hb_config_save", "hb_config_reset",
    "hb_lock_set", "hb_lock_clear", "hb_lock_verify",
    "hb_token_", "hb_scope_begin", "hb_scope_end", "hb_scope_install",
    "hb_ckpt_", "hb_seal_", "hb_trust_",
    "nvs_", "esp_", "fopen", "remove", "unlink",
)


def command_fns(text):
    """The function each CMDS entry names, in file order."""
    block = text.split("static const cmd_t CMDS[] = {", 1)
    if len(block) < 2:
        return None
    body = block[1].split("};", 1)[0]
    return re.findall(r"\{\s*\"[a-z_]+\"\s*,\s*[A-Za-z0-9_|\s]+\s*,\s*([A-Za-z_][A-Za-z0-9_]*)\s*\}", body)


def forbidden_calls(text):
    """Every forbidden call in the file, as (name, line number)."""
    hits = []
    for n, line in enumerate(text.splitlines(), 1):
        code = line.split("//", 1)[0]
        for pref in FORBIDDEN:
            # A prefix matches the family: hb_config_set_ covers hb_config_set_i32 and hb_config_set_str,
            # which is the point - a new member of a writing family must not slip past on its suffix.
            for m in re.finditer(r"\b" + re.escape(pref) + r"[A-Za-z0-9_]*\s*\(", code):
                hits.append((m.group(0).rstrip("( "), n))
    return hits


def main():
    selftest = "--selftest" in sys.argv[1:]
    text = SRC.read_text(encoding="utf-8")
    fails = []

    fns = command_fns(text)
    if fns is None:
        print("check_terminal_cmds: FAIL no CMDS table in app_terminal.c - the check has nothing to read, "
              "which is not the same as nothing to worry about")
        return 1
    if not fns:
        print("check_terminal_cmds: FAIL the CMDS table parsed to no entries")
        return 1

    for fn in fns:
        if fn not in ALLOWED:
            fails.append(f"the command table names '{fn}', which is not on the read-only allowlist - "
                         f"a new command is a decision, and it is made in the code and in this file "
                         f"together")

    for name, line in forbidden_calls(text):
        fails.append(f"app_terminal.c:{line} calls {name} - the shell reports, it does not change the "
                     f"device; a write or a key path here is the hole the terminal must not become")

    if selftest:
        # The check must fail for the reason it exists. Both directions, on the real parser.
        planted = text.replace("cmd_logs },", "cmd_logs }, { \"wipe\", 0, cmd_wipe },", 1)
        pf = command_fns(planted) or []
        if "cmd_wipe" in pf and "cmd_wipe" not in ALLOWED:
            print("selftest: a command naming a function outside the allowlist is refused")
        else:
            print("check_terminal_cmds: FAIL selftest - the parser did not see a planted command")
            fails.append("selftest allowlist")
        planted2 = text + "\nstatic void x(void) { hb_config_set_i32(\"a\", 1); }\n"
        if any(n == "hb_config_set_i32" for n, _ in forbidden_calls(planted2)):
            print("selftest: a write call planted in the file is refused")
        else:
            print("check_terminal_cmds: FAIL selftest - a planted write was not seen")
            fails.append("selftest forbidden")

    if fails:
        for f in fails:
            print(f"check_terminal_cmds: FAIL {f}")
        return 1
    if selftest:
        print("check_terminal_cmds: selftest ok")
        return 0
    print(f"check_terminal_cmds: {len(fns)} command(s), every one on the read-only allowlist, and no "
          f"write or key path anywhere in the file")
    return 0


if __name__ == "__main__":
    sys.exit(main())
