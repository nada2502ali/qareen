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
import re
import shutil
import signal
import subprocess
import sys
import tempfile

# ---------------------------------------------------------------- plants
# Each plant edits a copy of the tree. Every one asserts its anchor is present: a plant that cannot
# find the code it was written against must fail loudly, not pass by doing nothing.


class PlantIneffective(Exception):
    """A plant that could not be applied, or that stopped the harness compiling.

    Neither is a verdict about the checker: the first says the code the plant was written against has moved, the
    second says the plant tested the compiler. The run names it and carries on, because a control that ends the
    run has reported on itself instead of on its subject - which is what happened to negative-controls-a, where a
    plant broke obj/hb_input_indev.o and the whole gate stopped there."""


def _sub(root, rel, old, new, count=1):
    p = root / rel
    s = p.read_text(encoding="utf-8")
    if old not in s:
        raise PlantIneffective("plant anchor missing in %s: %r" % (rel, old[:70]))
    p.write_text(s.replace(old, new, count), encoding="utf-8")


def break_apps_fit(root):
    """A9: one page more than the table holds. The checker reads the registration list and HB_MAX_APPS, so the plant
    lowers the cap below the list - the same defect the tree had when the table was full at 24 and the twenty-fifth
    page was dropped with out of memory. A plant that edits the list instead would also work; this one keeps the list
    honest and moves the number it is measured against."""
    path = os.path.join(root, "components/qareen/src/core/hb_types.h")
    text = open(path, encoding="utf-8").read()
    m = re.search(r'^#define\s+HB_MAX_APPS\s+(\d+)', text, re.M)
    if not m:
        raise SystemExit("break_apps_fit: HB_MAX_APPS is not in hb_types.h - the plant has nothing to lower")
    text = text[:m.start()] + "#define HB_MAX_APPS      %d" % (int(m.group(1)) - 4) + text[m.end():]
    open(path, "w", encoding="utf-8").write(text)


def break_srcset(root):
    """A source in neither list, which is the shape the third list exists for.

    check_srcset compares the device set in CMakeLists.txt with what the host build prints, and a file in neither was
    invisible to that comparison: hb_baseline.c sat in neither while every suite and the device build were green
    (Q357). The plant writes such a file and the checker finds it by walking the tree, so nothing needs to build."""
    (root / "components/qareen/src/hb_plant_ghost.c").write_text(
        "/* planted: a source in neither the device list nor the host build */\n", encoding="utf-8")


def break_effects(root):
    """An effect the device can perform with no decision site, which is the shape rule 1 exists for.

    The enum says how many effects this device can perform; the checker asks, for each member, whether some place in
    the source asks the gate about it or the product refuses it by a recorded decision. The plant adds a member with
    neither, so the enum claims an effect and nothing authorises it (Q41's shape). It reads source text, so nothing
    needs to build."""
    _sub(root, "components/qareen/src/core/hb_effect_id.h",
         "    HB_EFFECT__COUNT\n} hb_effect_t;",
         "    HB_EFFECT_PLANT_SMOKE,\n    HB_EFFECT__COUNT\n} hb_effect_t;")


def break_string_fit(root):
    """A literal longer than the surface that draws it, which is the shape Q593 was written on.

    The card press wrote 136 bytes into a 128-byte note and only the device compiler said so. The plant puts a 250-byte
    literal into a snprintf whose destination is char[200] in the same file, which is the exact comparison the checker
    makes (literal length against the declared capacity). It reads source text, so nothing needs to build."""
    long_text = ("The deauth caveat a person reads here used to be one sentence and is now a paragraph, because "
                 "somebody added the reason beside the finding and the reason grew until the sentence could no "
                 "longer be drawn on the surface that carries it without being cut short in the middle. ")
    _sub(root, "components/qareen/src/apps/app_defense.c",
         '        snprintf(fp, sizeof fp, "Deauth: also %s.", hb_rule_false_positives(HB_RULE_DEAUTH));',
         '        snprintf(fp, sizeof fp, "Deauth: also %s. ' + long_text + '", hb_rule_false_positives(HB_RULE_DEAUTH));')


def break_deploy_map(root):
    """The flash-class comparison removed, which is the shape the checker's own docstring names.

    site/deploy_map.py decides which image a board receives and its whole value is the refusal: an image whose ESP
    header names another flash class is a partition table describing space the chip does not have. The plant deletes
    the comparison, so the wrong image is placed and the checker's bad-class case stops failing."""
    _sub(root, "site/deploy_map.py",
         "        if got != mb:",
         "        if False:  # planted: the flash-class comparison removed")


def break_terminal_cmds(root):
    """A command added to the table alone, which is the shape the allowlist exists for.

    The dispatcher checks a permission mask, so a command the operator may not run is refused - but a command that
    writes flash or reaches a key path can be added to the table and the mask says nothing about it. The plant adds
    one entry naming a function that is not on the read-only allowlist; the checker reads the source, so nothing
    needs to build."""
    _sub(root, "components/qareen/src/apps/app_terminal.c",
         '    { "logs",   HB_PERM_STORAGE_R,  cmd_logs },',
         '    { "logs",   HB_PERM_STORAGE_R,  cmd_logs },\n'
         '    { "wipe",   HB_PERM_STORAGE_W,  cmd_wipe },')


def break_board_fit_table(root):
    """A row in the machine table that the doc does not have, which is the drift the checker exists to catch.

    The doc (QAREEN-BOARD-FIT-01.md, in Arabic) and host/tests/board-fit-table.txt are two numbers with one name; the
    gate's fit figures come from the table and the reader reads the doc. The plant adds one board to the table only,
    which is a figure a person would read in the doc and never find in the gate's table."""
    t = root / "host/tests/board-fit-table.txt"
    t.write_text(t.read_text(encoding="utf-8").rstrip("\n")
                 + "\nesp32s3-planted | 8388608 | 5111808 | inferred | custom_8Mb.csv\n", encoding="utf-8")


def break_image_fit(root):
    """An app partition smaller than the app image, which is the silent failure the checker exists for.

    A device whose image is larger than its app partition does not warn, it does not boot - and it works on the
    developer's board because that board has the biggest flash. The plant shrinks ota_0 in partitions.csv below the
    size of the image the tree has built, so the image no longer fits the partition the table gives it."""
    _sub(root, "partitions.csv",
         "ota_0,      app,  ota_0,    0x20000,   0x600000,",
         "ota_0,      app,  ota_0,    0x20000,   0x100000,")


def break_record_width(root):
    """A second argument list, which is the shape the row was written on.

    The record used to be formatted twice - once to measure it with snprintf(NULL, 0, ...) and once to write it -
    and the two lists drifted, so the bound checked a string the card never received. The fix is one formatter, and
    the checker counts the calls whose format carries monotonic_ms. The plant puts a second one back in the same
    function, with the values that would have drifted: a zero clock against the real epoch. It does not need to
    build; the checker reads the text, and the suite that records through the real writer is the half that runs it."""
    rel = "components/qareen/src/core/hb_evidence.c"
    _sub(root, rel,
         "    return snprintf(out, cap,\n",
         "    if (cap > 64) (void)snprintf(out, cap,\n"
         "                \"{\\\"monotonic_ms\\\":%llu,\\\"time_unix\\\":%ld}\\n\", mono_ms, (long)0);\n"
         "    return snprintf(out, cap,\n")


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


def break_refusal_drawn(root):
    """The refusal is logged and nothing draws it (Q352). The fix has landed in the tree, so the tree is the
    green side and this plant removes the drawn string."""
    rel = "components/qareen/src/apps/app_mission.c"
    _sub(root, rel, '''        snprintf(s_install_refused, sizeof s_install_refused,
                 "Token refused: %s. Copy a fresh token to the card, then press Install again.",
                 hb_scope_last_refusal());
''', "")


def fix_scope_record(root):
    """Every scope-lifecycle site reaches a record path (Q480, as a frame)."""
    rel = "components/qareen/src/core/hb_scope.c"
    rec = '    hb_effect_record_ungated(HB_EFFECT_NONE, 0, "scope", HB_OK, NULL);\n'
    _sub(root, rel, "    s_scope.active = true;\n    s_scope.token_installed = false;",
         "    s_scope.active = true;\n" + rec + "    s_scope.token_installed = false;")
    _sub(root, rel, "    s_scope.token_installed = true;", rec + "    s_scope.token_installed = true;")
    _sub(root, rel, "        s_scope.active = false;\n        return false;",
         rec + "        s_scope.active = false;\n        return false;")


def break_scope_record(root):
    """A lifecycle site that reaches no record path: the scope opens and the trail never hears about it."""
    rel = "components/qareen/src/core/hb_scope.c"
    _sub(root, rel,
         '    scope_record("open", origin && origin[0] ? origin : "unspecified", "none", "requested");\n',
         "")


def break_scope_id(root):
    """A second assignment of the assessment id, outside hb_scope_begin (the count-before-append row18)."""
    rel = "components/qareen/src/core/hb_scope.c"
    old = "    s_scope.token_installed = true;"
    _sub(root, rel, old, '    snprintf(s_scope.id, sizeof(s_scope.id), "ASM-%04u", (unsigned)(++s_seq));\n' + old)


def break_web_tokens(root):
    """A handler that touches the request with no token check (the handler-token row, closed)."""
    rel = "components/qareen/src/net/hb_web.c"
    _sub(root, rel, '    if (!token_ok(r)) return deny_token(r, "token required");\n', "")


def break_dev_key_guard(root):
    """The development key defined outside the host-build guard (the development-key row, closed)."""
    rel = "components/qareen/src/core/hb_keys.h"
    _sub(root, rel, "#ifdef HB_HOST_BUILD\n", "")


def break_silent_return(root):
    """A silent return that the baseline does not list (the check's own subject)."""
    rel = "components/qareen/src/core/hb_log.c"
    _sub(root, rel, "static bool s_persist;", "static bool s_persist;\nstatic void nc_probe(int x) { if (x != 0) return; }")


def break_event_wiring(root):
    """A published type with no subscriber (Q477). The wiring has landed, so the tree is the green side and
    this plant drops the PERM_DENIED subscription."""
    _sub(root, "components/qareen/src/ui/hb_ui.c",
         "    hb_event_subscribe(HB_EV_PERM_DENIED, on_event, NULL);\n", "")


def break_citations(root):
    """A citation of a row that exists nowhere."""
    rel = "components/qareen/src/core/hb_log.c"
    _sub(root, rel, "static bool s_persist;", "static bool s_persist;  /* " + "Q" + "99999" + " */")


def break_citations_closed_cited_live(root):
    """A retired row cited as if it were live - the hazard the rule exists for, written plainly.

    The number comes from closes.tsv rather than a literal, so the plant follows the ledger as rows close; the first
    version read the file's first line and wrote its first field, which is a plain number with no Q, so it cited
    nothing and the checker stayed green."""
    rel = "components/qareen/src/core/hb_log.c"
    num = None
    for line in open(root / "docs/AUDIT/closes.tsv", encoding="utf-8"):
        field = line.split("\t")[0].strip()
        if field.isdigit():
            num = "Q" + field
            break
    if num is None:
        raise PlantIneffective("plant anchor missing: no closed row in closes.tsv")
    _sub(root, rel, "static bool s_persist;",
         "static bool s_persist;  /* " + num + " is why this file is opened late */")


def break_citations_live_marked_closed(root):
    """A row that is open, cited as closed: the word is a claim about closes.tsv and this one is false.

    Same lesson as the plant above: the first version took register-open.txt's first line, which is the file's title,
    so it wrote a sentence with no row number in it and the checker had nothing to judge."""
    rel = "components/qareen/src/core/hb_log.c"
    num = None
    for line in open(root / "docs/AUDIT/register-open.txt", encoding="utf-8"):
        m = re.match(r"(Q\d+)\s*\|", line)
        if m:
            num = m.group(1)
            break
    if num is None:
        raise PlantIneffective("plant anchor missing: no open row in register-open.txt")
    _sub(root, rel, "static bool s_persist;",
         "static bool s_persist;  /* " + num + " closed, the writer no longer holds the file */")


def fix_citations(root):
    """Every closed row cited as if it were live, scrubbed - and the baseline retired with it.

    The earlier version of this plant removed two numbers from the CI workflow, which was true when the tree had two
    hazards and is not true now: the tree cites 107 closed rows as live, 55 of them newer than the baseline. A fix
    direction has to be the tree with the behaviour right, so this one does what a person would do - replace every
    citation of a retired row with words, and empty the baseline, because an entry whose hazard is gone must be
    deleted or the list becomes a place the hazard retires into. It reads closes.tsv rather than a fixed list, so it
    stays right as rows close."""
    import re as _re
    audit = root / "docs" / "AUDIT"
    closed = set()
    for line in (audit / "closes.tsv").read_text(encoding="utf-8").splitlines():
        field = line.split("\t")[0].strip()
        m = _re.match(r"\s*Q?(\d+)\s*$", field)
        if m:
            closed.add(int(m.group(1)))
    skip = {".git", "vendor", "build", "node_modules", "__pycache__", "managed_components", "graphify-out"}
    exts = (".c", ".h", ".py", ".sh", ".md", ".txt", ".json", ".cmake", ".yml")
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.suffix not in exts:
            continue
        if any(part in skip for part in path.parts):
            continue
        rel = path.relative_to(root).as_posix()
        if rel.startswith("docs/AUDIT/"):
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        # One pass, not one pass per number: 107 numbers times every file in the tree is a scrub that takes longer
        # than the control it is meant to prove.
        out = _re.sub(r"\bQ(\d+)\b", lambda m: "the closed row" if int(m.group(1)) in closed else m.group(0), text)
        if out != text:
            path.write_text(out, encoding="utf-8")
    (audit / "closed-cited-baseline.txt").write_text("", encoding="utf-8")


def break_result_codes(root):
    """Two result codes on one value."""
    _sub(root, "components/qareen/src/core/hb_types.h", "    HB_ERR_NOMEM = -4,", "    HB_ERR_NOMEM = -3,")


def break_web_token_transport(root):
    """The token read out of the query string instead of a header (the token-transport row, closed)."""
    rel = "components/qareen/src/net/hb_web.c"
    old = '    if (!token_ok(r)) return deny_token(r, "token required");'
    _sub(root, rel, old, '    const char *nc_probe = hb_query_key_value(r->uri, "token");\n' + old)


def break_web_refusals(root):
    """Q220 put back: the permission refusal answers 401 again, so a correct token with the transfer switch off is
    told its credentials were wrong and lands in the attack count's status. One line in the wrapper."""
    _sub(root, "components/qareen/src/net/hb_web.c",
         'return refuse(r, "403 Forbidden", why, &s_refused_perm);',
         'return refuse(r, "401 Unauthorized", why, &s_refused_perm);')


def break_app_list(root):
    """Q303 put back: the terminal's `apps` command lists the registry without asking whether the board can back an
    app - the one question the launcher already asks."""
    _sub(root, "components/qareen/src/apps/app_terminal.c", "!hb_caps_app_available(a->id) ?", "0 ?")


def break_doc_counts(root):
    """Q312 put back: a design document quotes a suite's check count as if it were current."""
    p = root / "docs/AUTH/scope-token.md"
    p.write_text(p.read_text(encoding="utf-8") + "\nThe suite runs 107 checks today.\n", encoding="utf-8")


def break_boot_literal(root):
    """Q396 put back, the invented figure: a probe writes a millisecond count nothing measured."""
    _sub(root, "components/qareen/src/ui/screen_boot.c", "case 4: *ms = 0;  return STEP_SKIP;",
         "case 4: *ms = 31; return STEP_SKIP;")


def break_boot_print(root):
    """Q396 put back, the gate on printing: a duration prints for any OK step, measured or not."""
    _sub(root, "components/qareen/src/ui/screen_boot.c", "st == STEP_OK && ms > 0", "st == STEP_OK")


def break_scratch(root):
    """Q623 put back: the harness makes its scratch volume and never removes it. The check runs the copy's render,
    so the copy is rebuilt."""
    _sub(root, "host/render/main_render.c", "    atexit(remove_card_root);\n", "")


def break_app_scope(root):
    """Q629 put back: the Wi-Fi lab fills the scope slot with its mode, so 'RX ONLY' is drawn in two slots and the
    scope slot says a word the tree's scope vocabulary does not produce."""
    _sub(root, "components/qareen/src/apps/app_wifi.c", '"QAREEN > RADIO > WI-FI", "WI-FI", state_word())',
         '"QAREEN > RADIO > WI-FI", mode_option(), state_word())')


def break_repaint(root):
    """Q635 put back: the encoder reader reports no detents to LVGL, so a turn reaches the input device (it counts as
    delivered) and the page never moves."""
    _sub(root, "components/qareen/src/ui/hb_input_indev.c", "    data->enc_diff = o->ticks;", "    data->enc_diff = 0;")


def break_proofs_can_fail(root):
    """A closed row whose proof command names a script that cannot come back red: a script with no exit path but
    zero, and a close that cites it."""
    (root / "host/tests/plant_always_zero.py").write_text('print("ok")\n', encoding="utf-8")
    c = root / "docs/AUDIT/closes.tsv"
    c.write_text(c.read_text(encoding="utf-8") + "9999\tabc1234\ta planted row\tfixed\tpython3 host/tests/plant_always_zero.py\thost only\t-\trule\n",
                 encoding="utf-8")


def break_terminal_filed_name(root):
    """The terminal's records filed under another name than 'terminal'."""
    _sub(root, "components/qareen/src/apps/app_terminal.c", 'hb_evidence_write("terminal", rec', 'hb_evidence_write("termx", rec')


def break_terminal_no_boot(root):
    """The boot id dropped from the record, so two boots' first runs are the same bytes."""
    _sub(root, "components/qareen/src/apps/app_terminal.c", "(boot %08lx, uptime", "(bt %08lx, uptime")


def break_seal_key(root):
    """D134 put back: a device build input defines the sealing test key, so the key that must never ship is compiled
    into the device image. One line in the component's CMakeLists."""
    c = root / "components/qareen/CMakeLists.txt"
    c.write_text(c.read_text(encoding="utf-8") + "\ntarget_compile_definitions(${COMPONENT_LIB} PRIVATE HB_SEAL_TEST_KEY)\n",
                 encoding="utf-8")


def break_timefmt(root):
    """Q268 put back: a source outside the clock's own module reads the clock for itself."""
    (root / "components/qareen/src/core/plant_time.c").write_text(
        "#include <time.h>\nlong plant_now(void) { return (long)time(NULL); }\n", encoding="utf-8")


def break_short_field(root):
    """Q284 put back: the frame record stops carrying the shortfall, so a field a checker may skip is skipped."""
    _sub(root, "host/render/main_render.c", '\\"short\\":%d,', '\\"shrt\\":%d,')


def break_rows_field(root):
    """Item 8 put back: the record's rows capacity field loses its max, so a reader re-derives it by hand."""
    _sub(root, "host/render/main_render.c", '\\"rows\\":{\\"max\\":%d,', '\\"rows\\":{\\"mx\\":%d,')


def break_bar_field(root):
    """Item 10 put back: the action bar's cells leave the frame record."""
    _sub(root, "host/render/main_render.c", '],\\"bar\\":[', '],\\"br\\":[')


def break_input_model(root):
    """The settings page draws one model on every board: every branch of input_model_name() answers "encoder" whatever
    the manifest says. A constant is the plant that matters, because the page's mapping and the checker's table are two
    copies of the same fact - a plant that changed both would prove nothing, and this one leaves the two encoder boards
    right and fails on the three that declare something else."""
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'case HB_INPUT_TRACKBALL:       return "trackball";',
         'case HB_INPUT_TRACKBALL:       return "encoder";')
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'case HB_INPUT_KEYBOARD_I2C:    return "keyboard (i2c)";',
         'case HB_INPUT_KEYBOARD_I2C:    return "encoder";')
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'case HB_INPUT_KEYBOARD_MATRIX: return "keyboard (matrix)";',
         'case HB_INPUT_KEYBOARD_MATRIX: return "encoder";')
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'case HB_INPUT_SERIAL:          return "serial console";',
         'case HB_INPUT_SERIAL:          return "encoder";')
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'default:                       return "none";',
         'default:                       return "encoder";')


def break_ui_copy(root):
    """A settings row draws a source file name: the label "Firmware" becomes "screen_settings.c".

    The name carries no hb_ prefix, no call shape and no register number, so the only rule that can match it is the
    file-name one - the rule this plant exists to keep alive after it was narrowed to leave the files app alone. A
    plant that also matched another rule would go red on the wrong rule and prove nothing about this one."""
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         'hb_kv_row(scol, "Firmware", HB_FW_VERSION, HB_C_TXT2);',
         'hb_kv_row(scol, "screen_settings.c", HB_FW_VERSION, HB_C_TXT2);')


def break_scrollbar(root):
    """Containers with content below their box draw no bar: every scrollbar style in the UI goes transparent.
    Two earlier plants were not enough and both read green on a checker they had not tested: turning the AUTO mode off
    removed only the bars no label's container claims, and making the shell's one style transparent left the
    settings, capabilities and defence pages' own scrollbar styles drawing - the seven overflowing containers kept
    their bars. The plant is every style, so nothing is left drawing."""
    n = 0
    for sub in ("components/qareen/src/ui", "components/qareen/src/apps"):
        for f in sorted((root / sub).glob("*.c")):
            t = f.read_text(encoding="utf-8")
            u = re.sub(r"(lv_obj_set_style_bg_opa\([^,]+,\s*)LV_OPA_\d+(,\s*LV_PART_SCROLLBAR\))", r"\1LV_OPA_TRANSP\2", t)
            if u != t:
                f.write_text(u, encoding="utf-8")
                n += 1
    if n == 0:
        raise PlantIneffective("no scrollbar style found to make transparent")


def break_auth_record(root):
    """The authorisation record's write result discarded (the count-before-append row2)."""
    _sub(root, "components/qareen/src/core/hb_app.c",
         'const hb_result_t wr = hb_evidence_write("authorisation.log"',
         '(void)hb_evidence_write("authorisation.log"')


def break_chain_reload(root):
    """A reader of the chain that does not reload it first (the chain-reload row, closed).

    The plant has to land in a READER. The first chain_load() in the file sits in an owner function the
    check excludes by name, so deleting that one changes nothing and the control measures nothing - which
    is what the first version of this plant did.
    """
    rel = "components/qareen/src/core/hb_evidence.c"
    lines = (root / rel).read_text(encoding="utf-8").splitlines(True)
    start = next(i for i, l in enumerate(lines) if l.startswith("hb_result_t hb_evidence_verify(char *why"))
    for i in range(start, min(start + 40, len(lines))):
        if lines[i].strip() == "chain_load();":
            del lines[i]
            (root / rel).write_text("".join(lines), encoding="utf-8")
            return
    raise PlantIneffective("plant anchor missing: no chain_load() inside hb_evidence_verify")


def break_count_raise(root):
    """The append before the count is raised (the count-before-append row, closed)."""
    rel = "components/qareen/src/core/hb_evidence.c"
    _sub(root, rel, "        const hb_result_t hr = case_hw_raise(s_chain.count + 1);",
         "    hb_chain_append(&s_chain, meta, (size_t)mlen);\n        const hb_result_t hr = case_hw_raise(s_chain.count + 1);")


def break_records(root):
    """A state change that reaches no record path."""
    rel = "components/qareen/src/core/hb_scope.c"
    _sub(root, rel, "bool hb_scope_active(void)\n{", "bool hb_scope_active(void)\n{\n    hb_perm_grant(0);")


def fix_register(root):
    """The cited row exists: Q477 gets a row, and the page is regenerated from it.

    This is the drop's own effect reduced to one row. Without it the control's green side is the tree as it
    stands, where the checker is red for the citation the parent ruled not to chase - and a control that
    cannot reach green on either side measures nothing.
    """
    aud = root / "docs" / "AUDIT"
    rows = (aud / "register-open.txt").read_text(encoding="utf-8").splitlines()
    if not any(l.startswith("Q477 |") for l in rows):
        rows.append("Q477 | open | measured@control | read | control row: the event bus publishes to no "
                    "subscriber, so every published event reaches nobody")
        (aud / "register-open.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
        vs = (aud / "verdicts.txt").read_text(encoding="utf-8").splitlines()
        if not any(l.startswith("Q477 |") for l in vs):
            vs.append("Q477 | defect | medium | control row")
            (aud / "verdicts.txt").write_text("\n".join(vs) + "\n", encoding="utf-8")
    for tool in ("gen_verdicts.py", "gen_register.py", "gen_manifest.py"):
        subprocess.run([sys.executable, str(aud / tool)], cwd=str(aud), capture_output=True, text=True)


def break_register(root):
    """A number cited in the tree with no ledger row (the register page's own subject). The scan reads one to
    three digits, so the plant cites a three-digit number the ledger lacks: the old plant cited a five-digit number the scan never matched,
    and the control read red nowhere."""
    rel = "components/qareen/src/core/hb_log.c"
    _sub(root, rel, "static bool s_persist;", "static bool s_persist;  /* " + "Q" + "998" + " */")


def break_register_header(root):
    """The open register's header count typed rather than written from the rows: one more than the rows number it sits
    above. The checker must refuse it AND must not repair it - a check that rewrites the count it is checking answers
    its own question, which is what it did until this control existed: it wrote the three headers it was comparing and
    then reported a file that already agreed with its rows, so the drift it exists for was invisible."""
    p = root / "docs/AUDIT/register-open.txt"
    lines = p.read_text(encoding="utf-8").splitlines(True)
    if len(lines) < 2 or "open, counted from the rows below" not in lines[1]:
        raise PlantIneffective("the register header line moved: %r" % (lines[1][:80] if len(lines) > 1 else ""))
    m = re.search(r": (\d+) open,", lines[1])
    if not m:
        raise PlantIneffective("no count in the register header: %r" % lines[1][:80])
    n = int(m.group(1))
    lines[1] = lines[1].replace("%d open," % n, "%d open," % (n + 1), 1)
    p.write_text("".join(lines), encoding="utf-8")


def break_rollback_boundary(root):
    """The sentence beside the count comparison softened, so a reader meets a claim the device cannot keep."""
    _sub(root, "components/qareen/src/core/hb_evidence.c",
         "card-only-rollback detector", "rollback check")


def break_token_display(root):
    """The syntax is kept and the behaviour is not: the reveal flag defaults to true, so the token is drawn on
    first entry while the word 'masked' still sits on the line in the branch that is not taken."""
    rel = "components/qareen/src/ui/screen_settings.c"
    _sub(root, rel, "static bool s_token_shown;", "static bool s_token_shown = true;")


def break_debris(root):
    """A patch backup committed beside the file it backs up (Q505). The check reads git's own list, so the
    plant is tracked in the copy."""
    f = root / "components/qareen/src/core/hb_log.c.orig"
    f.write_text("x\n", encoding="utf-8")
    subprocess.run(["git", "-C", str(root), "add", "-f", str(f.relative_to(root))],
                   capture_output=True, text=True, check=True)


def break_fields(root):
    """A key the device writes that the inventory has never heard of."""
    _sub(root, "components/qareen/src/core/hb_log.c", "static bool s_persist;",
         'static bool s_persist;\nstatic const char *s_plant_field = "{\\"zz_plant_field\\":1}";')


def break_board_manifest(root):
    """A board the firmware can be built for that no other list names: the Kconfig loses the Cardputer."""
    _sub(root, "main/Kconfig.projbuild",
         '    config HB_BOARD_CARDPUTER\n        bool "M5Stack Cardputer (ST7789V2 240x135, 56-key matrix keyboard)"\n', "")


def break_build_gen(root):
    """The generator names the commit as 'unknown' when it cannot find one, instead of failing the build.

    Two earlier versions of this plant did not move the checker, and both were the harness being wrong rather than
    the check: the first anchored on an eight-space prefix that also matched the twelve-space raise inside the guard,
    so it pushed the raise out of the guard and made a non-fatal call fatal; the second replaced the `if fatal:`
    raise, which is on a path nothing reaches - `git()` is called with fatal=False everywhere, so the refusal that
    actually happens with no git on the path is the no-commit one below. This plant breaks that guard, which is the
    code the checker's second direction really reads."""
    _sub(root, "host/tests/gen_build.py",
         "            raise SystemExit('gen_build: no git commit for %s and no COMMIT file beside it' % root)",
         "            commit = 'unknown'")


def break_no_erase(root):
    """A call to the one function that loses the whole settings partition at once.

    The rule this checker holds is "not having the call", not "removing it", so the plant is a call on a fresh line
    in a file the checker reads - not a comment, which the checker says is fine."""
    p = root / "components/qareen/src/core/hb_config.c"
    p.write_text(p.read_text(encoding="utf-8") +
                 "\nvoid hb_plant_no_erase(void)\n{\n    nvs_flash_erase();\n}\n", encoding="utf-8")


def break_boot_evidence(root):
    """The evidence store is never started at boot: the call is gone, which is the row this check holds."""
    _sub(root, "components/qareen/src/qareen.c",
         "    const hb_result_t ev = hb_evidence_init();",
         "    const hb_result_t ev = HB_OK;")


def break_gate_coverage(root):
    """A checker that runs in no gate and is in no baseline - a new unwatched checker."""
    p = root / "host/tests/check_plant_unwired.py"
    p.write_text('#!/usr/bin/env python3\n"""A plant: a checker nothing runs."""\nimport sys\nsys.exit(0)\n',
                 encoding="utf-8")


def break_start_hooks(root):
    """A start hook that swallows the failure of the call it makes.

    The honest shape in this tree is `return start_monitor();` - the hook can tell the framework its work failed.
    The plant keeps the call and returns HB_OK anyway, which is the defect the row is about."""
    _sub(root, "components/qareen/src/apps/app_defense.c",
         "static hb_result_t start(void) { return start_monitor(); }",
         "static hb_result_t start(void) { start_monitor(); return HB_OK; }")


def break_user_key_bound(root):
    """Something reads the user button, which the decision has not bound to an action yet.

    The reader has to land under components/qareen/src: that is the tree the checker walks, and the first version of
    this plant put it in interfaces/ - a file the scan never opens, so the plant proved nothing and the control read
    green."""
    p = root / "components/qareen/src/core/hb_config.c"
    p.write_text(p.read_text(encoding="utf-8") +
                 "\nint hb_plant_user_key(void)\n{\n    return hb_board_profile()->user_key;\n}\n", encoding="utf-8")


def break_user_key_undeclared(root):
    """The board's button is not declared, which is the state the row was filed against."""
    rel = "components/qareen/boards/manifests/t-embed-cc1101.json"
    p = root / rel
    if not p.exists():
        raise PlantIneffective("plant anchor missing: %s" % rel)
    text = p.read_text(encoding="utf-8")
    out = re.sub(r'"user_key":\s*"-?\d+",?', "", text, count=1)
    if out == text:
        raise PlantIneffective("plant anchor missing: no user_key in %s" % rel)
    p.write_text(out, encoding="utf-8")


def break_wifi_mode(root):
    """The Wi-Fi page says it is only listening whatever the radio is doing: the sentence the row was filed for."""
    _sub(root, "components/qareen/src/apps/app_wifi.c",
         'static const char *mode_chip(void) { return hb_netmgr_joined() ? "STA" : "RX ONLY"; }',
         'static const char *mode_chip(void) { return "RX ONLY"; }')
    _sub(root, "components/qareen/src/apps/app_wifi.c",
         'static const char *mode_detail(void) { return hb_netmgr_joined() ? "STA: associated" : "nothing sent"; }',
         'static const char *mode_detail(void) { return "nothing sent"; }')


def break_perm_scope(root):
    """The permissions card stops saying the mask is device-wide, so the screen reads as if the grant were the app's."""
    _sub(root, "components/qareen/src/ui/screen_settings.c",
         '"One mask for the whole device: a grant here applies to every application that asks for it."',
         '"Permissions for this application."')


def break_home_pages(root):
    """The launcher truncates instead of paging: one page whatever the menu holds, which is the pre-fix behaviour."""
    _sub(root, "components/qareen/src/ui/screen_home.c",
         "    s_pages = capacity ? (uint16_t)((total + capacity - 1u) / capacity) : 1u;",
         "    s_pages = 1u;")


def break_mission_note_conduct(root):
    """The NOTE press claims the device observed no active testing, which the device cannot know.

    The sentence is two adjacent C literals, so the span is found by its opening quote and the quote that closes the
    second one, rather than by matching the escapes inside them: an escape written through this file's own quoting
    arrived as a real newline inside the literal, and a copy that does not compile is not a control."""
    rel = "components/qareen/src/apps/app_mission.c"
    p = root / rel
    t = p.read_text(encoding="utf-8")
    a = t.index('"conduct: not stated')
    b = t.index('",', a) + 1
    p.write_text(t[:a] + '"operator note: passive survey, no active testing performed"' + t[b:], encoding="utf-8")


def break_mission_note_records(root):
    """The NOTE press stops saying how many records the chain holds: the body loses a fact it used to carry."""
    _sub(root, "components/qareen/src/apps/app_mission.c",
         '"records in the chain: %u', '"records: %u')


def break_page_state_back(root):
    """Leaving an app by Home leaves its page in the encoder's cycle, hidden - the state the row was filed against."""
    _sub(root, "components/qareen/src/ui/hb_ui.c",
         "    if (s_app) group_drop_below(s_app);", "    /* plant: the page that was left stays in the cycle */")


def break_guard_order(root):
    """A size bound checked after the function's first write: the order Q370 closed was filed for."""
    rel = "components/qareen/src/core/hb_log.c"
    p = root / rel
    p.write_text(p.read_text(encoding="utf-8") + (
        "\nint hb_plant_guard_order(FILE *f, int n)\n{\n    fwrite(\"x\", 1, 1, f);\n"
        "    if (n > HB_PLANT_MAX) return -1;\n    return 0;\n}\n"), encoding="utf-8")


def break_lock_back(root):
    """The back guard asks whether a PIN exists instead of whether the lock page is up - the Q668 defect, put
    back in one line. The checker reads the frame the harness draws, so the copy rebuilds its harness."""
    _sub(root, "components/qareen/src/ui/hb_ui.c",
         "    if (hb_ui_lock_is_up()) return;", "    if (hb_lock_is_set()) return;")
    build_harness(root)


def break_rostate(root):
    """The unhealthy case no longer shows its state row. The check reads a drawn frame, so the plant rebuilds
    the harness in the copy."""
    _sub(root, "components/qareen/src/apps/app_mission.c", '"Case state", "read-only"', '"Case note", "read-only"')
    env = dict(os.environ, HB_ALLOW_DIRTY="1")
    r = subprocess.run(["make", "-s", "render"], cwd=str(root / "host/render"), env=env,
                       capture_output=True, text=True)
    if not (root / "host/render/render").exists() or r.returncode != 0:
        raise PlantIneffective("plant could not rebuild the harness: %s" % r.stderr[-200:])


def break_typed_gate(root):
    """The reader's cache keyed on the millisecond tick again (the N9 defect): the second indev lands on a later
    tick than the first, polls again and gets nothing. The gate is a render run, so the copy is rebuilt.

    Only poll_once itself is replaced. The first version sliced from poll_once to encoder_read_cb, which is 150 lines
    and holds scroll_focused, ring_at_edge and the HOLD arc as well - the plant deleted functions the rest of the file
    calls, so the copy could not compile and the control raised instead of going red (Q679, Q681)."""
    rel = "components/qareen/src/ui/hb_input_indev.c"
    p = root / rel
    s = p.read_text(encoding="utf-8")
    a = s.index("static const hb_reader_out_t *poll_once(int who)")
    b = s.index("\n}\n", a) + 3
    s = s[:a] + (
        "static const hb_reader_out_t *poll_once(int who)\n"
        "{\n    (void)who;\n    static uint32_t s_last_tick;\n"
        "    const uint32_t now = lv_tick_get();\n"
        "    if (!s_last_valid || now != s_last_tick) {\n"
        "        hb_input_state_t st;\n        hb_hal_input_poll(&st);\n        hb_reader_map(&st, &s_last);\n"
        "#ifdef HB_HOST_BUILD\n"
        "        if (s_last.key != HB_RK_NONE || s_last.ticks != 0) s_delivered++;\n"
        "#endif\n"
        "        s_last_tick = now;\n        s_last_valid = true;\n    }\n"
        "    s_seen[who] = true;\n    return &s_last;\n}\n") + s[b:]
    p.write_text(s, encoding="utf-8")
    _rebuild_render(root)


def _rebuild_render(root):
    env = dict(os.environ, HB_ALLOW_DIRTY="1")
    r = subprocess.run(["make", "-s", "render"], cwd=str(root / "host/render"), env=env,
                       capture_output=True, text=True)
    if r.returncode != 0 or not (root / "host/render/render").exists():
        raise PlantIneffective("plant could not rebuild the harness: %s" % r.stderr[-200:])


def break_absence_proof(root):
    """A function that reports absence without having tested for it."""
    rel = "components/qareen/src/core/hb_scope.c"
    _sub(root, rel, "bool hb_scope_active(void)\n{",
         "static hb_result_t nc_probe_absent(void)\n{\n    return HB_ERR_NO_RECORDS;\n}\n\nbool hb_scope_active(void)\n{")


def break_build_flags(root):
    """The render build loses the vendored include the suites compile against (the include-set row, closed)."""
    rel = "host/render/Makefile"
    _sub(root, rel, " -I$(MBED_SRC)/include", "")


def break_status_buffer(root):
    """The boot status buffer back at 16 bytes, whose widest format writes 18 (the status-buffer row, closed)."""
    rel = "components/qareen/src/ui/screen_boot.c"
    lines = (root / rel).read_text(encoding="utf-8").splitlines(True)
    for i, l in enumerate(lines):
        if "char status[" in l:
            lines[i] = l.replace("status[24]", "status[16]").replace("status[32]", "status[16]")
            (root / rel).write_text("".join(lines), encoding="utf-8")
            return
    raise PlantIneffective("plant anchor missing: no char status[ in screen_boot.c")


def fix_state_sentences(root):
    """A sentence for the code that had none, in the console's mapping function (Q479)."""
    _sub(root, "components/qareen/src/core/hb_console.c",
         "vr == HB_ERR_NO_RECORDS ?",
         'vr == HB_ERR_CAP ? "the card has no room for that" : vr == HB_ERR_NO_RECORDS ?')


def break_state_sentences(root):
    """A result code that no surface can explain."""
    rel = "components/qareen/src/core/hb_types.h"
    _sub(root, rel, "    HB_ERR_ARG = -8,", "    HB_ERR_ARG = -8,\n    HB_ERR_CONTROL_PROBE = -91,")


def break_gate_log(root):
    """The bare else logs the case-mismatch cause it has not established (the row's own regression)."""
    _sub(root, "components/qareen/src/core/hb_gate.c", "cause not identified by this build",
         "the token's case does not match the evidence case")


def break_readback_proof(root):
    """A config write inside an effect that proves itself, with no read-back of that key in the function - the one
    shape this checker fails on. The Q373 shape (the proof reads the RAM switch the setter just wrote) is NOT what it
    fails on: it prints that as a hit and exits 0, which is Q684, and a plant for it would read green."""
    _sub(root, "components/qareen/src/net/hb_netmgr.c",
         "    (void)ctx;\n    const hb_result_t r = hb_netmgr_set_xfer(true);\n",
         '    (void)ctx;\n    hb_config_set_bool("xfer_plant", true);\n    const hb_result_t r = hb_netmgr_set_xfer(true);\n')


# Gate scripts that are not check_*.py: a command run in a directory of the tree, with a plant that must turn it
# red. The tree is the green side. Same rule as the checkers: a control that gives one answer proves nothing.
GATE_CONTROLS = {
    "typed (host/render/typed_proof.sh)": {"cwd": "host/render", "cmd": ["sh", "typed_proof.sh"],
                                           "break": break_typed_gate},
}

CONTROLS = {
    # check_guard_order has no control yet: its rule flags any bound after a function's first effect, which
    # also flags a correct function that bounds the same quantity before the effect, so a green plant cannot
    # be written until the rule is narrowed to "no bound before the effect" (Q489 carries it). Unproven until then.
    "check_gate_log.py": {"fix": None, "break": break_gate_log},
    "check_readback_proof.py": {"fix": None, "break": break_readback_proof},
    "check_build_flags.py": {"fix": None, "break": break_build_flags},
    "check_status_buffer.py": {"fix": None, "break": break_status_buffer},
    "check_state_sentences.py": {"fix": None, "break": break_state_sentences},
    "check_absence_proof.py": {"fix": None, "break": break_absence_proof},
    "check_no_erase.py": {"fix": None, "break": break_no_erase},
    "check_boot_evidence.py": {"fix": None, "break": break_boot_evidence},
    "check_gate_coverage.py": {"fix": None, "break": break_gate_coverage},
    "check_start_hooks.py": {"fix": None, "break": break_start_hooks},
    "check_user_key.py": {"fix": None, "break": [break_user_key_bound, break_user_key_undeclared]},
    "check_wifi_mode.py": {"fix": None, "break": break_wifi_mode, "build": True},
    "check_perm_scope.py": {"fix": None, "break": break_perm_scope, "build": True},
    "check_home_pages.py": {"fix": None, "break": break_home_pages, "build": True},
    "check_page_state.py": {"fix": None, "break": break_page_state_back, "build": True},
    "check_mission_note.py": {"fix": None, "build": True,
                              "break": [break_mission_note_conduct, break_mission_note_records]},
    "check_register.py": {"fix": None, "break": [break_register, break_register_header]},
    "check_rollback_boundary.py": {"fix": None, "break": break_rollback_boundary},
    "check_debris.py": {"fix": None, "break": break_debris},
    "check_fields.py": {"fix": None, "break": break_fields},
    "check_board_manifest.py": {"fix": None, "break": break_board_manifest},
    "check_build_gen.py": {"fix": None, "break": break_build_gen},
    "check_guard_order.py": {"fix": None, "break": break_guard_order},
    "check_rostate.py": {"fix": None, "break": break_rostate},
    "check_lock_back.py": {"fix": None, "break": break_lock_back},
    "check_web_refusals.py": {"fix": None, "break": break_web_refusals},
    "check_input_model.py": {"fix": None, "break": break_input_model, "build": True},
    "check_scrollbar.py": {"fix": None, "break": break_scrollbar, "build": True,
                           "frames": {"boards": ["t-embed"], "args": ["{out}"]}},
    "check_rows.py": {"fix": None, "break": break_rows_field, "build": True,
                      "frames": {"boards": ["t-embed"], "args": ["{board}", "{out}"]}},
    "check_bar.py": {"fix": None, "break": break_bar_field, "build": True,
                     "frames": {"boards": ["t-embed"], "args": ["{board}", "{out}"]}},
    "check_short.py": {"fix": None, "break": break_short_field, "build": True,
                       "frames": {"boards": ["t-embed"], "args": ["{board}", "{out}"]}},
    "check_timefmt.py": {"fix": None, "break": break_timefmt},
    "check_apps_fit.py": {"fix": None, "break": break_apps_fit},
    "check_srcset.py": {"fix": None, "break": break_srcset},
    "check_effects.py": {"fix": None, "break": break_effects},
    "check_string_fit.py": {"fix": None, "break": break_string_fit},
    "check_deploy_map.py": {"fix": None, "break": break_deploy_map},
    "check_terminal_cmds.py": {"fix": None, "break": break_terminal_cmds},
    "check_board_fit_table.py": {"fix": None, "break": break_board_fit_table},
    "check_image_fit.py": {"fix": None, "break": break_image_fit},
    "check_seal_key.py": {"fix": None, "break": break_seal_key},
    "check_proofs_can_fail.py": {"fix": None, "break": break_proofs_can_fail},
    "check_terminal_record.py": {"fix": None, "break": [break_terminal_filed_name, break_terminal_no_boot], "build": True},
    "check_app_list.py": {"fix": None, "break": break_app_list},
    "check_doc_counts.py": {"fix": None, "break": break_doc_counts},
    "check_boot_steps.py": {"fix": None, "break": [break_boot_literal, break_boot_print]},
    "check_scratch.py": {"fix": None, "break": break_scratch, "build": True},
    "check_app_scope.py": {"fix": None, "break": break_app_scope, "build": True},
    "check_repaint.py": {"fix": None, "break": break_repaint, "build": True},
    "check_token_display.py": {"fix": None, "break": break_token_display},
    "check_auth_record.py": {"fix": None, "break": break_auth_record},
    "check_chain_reload.py": {"fix": None, "break": break_chain_reload},
    "check_count_raise.py": {"fix": None, "break": break_count_raise},
    "check_records.py": {"fix": None, "break": break_records},
    "check_result_codes.py": {"fix": None, "break": break_result_codes},
    "check_web_token_transport.py": {"fix": None, "break": break_web_token_transport},
    "check_silent_return.py": {"fix": None, "break": break_silent_return},
    "check_event_wiring.py": {"fix": None, "break": break_event_wiring},
    "check_citations.py": {"fix": fix_citations,
                          "break": [break_citations, break_citations_closed_cited_live,
                                    break_citations_live_marked_closed]},
    "check_record_width.py": {"fix": None, "break": break_record_width},
    "check_log_window.py": {"fix": fix_log_window, "break": None},
    "check_refusal_drawn.py": {"fix": None, "break": break_refusal_drawn},
    "check_scope_record.py": {"fix": None, "break": break_scope_record},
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
}
UNCONTROLLED_CAP = 21

# A checker the audit wrote, with a reason and no control, and what it would take to make it provable. Separate from
# UNCONTROLLED on purpose: that list is the builder's own checkers and is capped at 21, so charging a justified absence
# to the same budget meant an audit reason could only be recorded by closing somebody else's control. A reason with no
# path is a shrug and does not count, so every entry here says what would make it runnable.
REASONED = {
    # The rule was narrowed (Q702) and the plant that proves it is written - break_ui_copy puts screen_settings.c in a
    # settings row, a name with no hb_ prefix and no call shape, and the gate line fails on it as "a file name". What
    # is missing is the green side, not the plant: check_ui_copy's debt file is a whole-population contract ("a text
    # that is not on it" fails as well as a line that no longer matches), so a control's green side has to be the
    # tree's own set, and the tree's own set is red on eight launcher and lock frames whose UNPROV the debt does not
    # name (Q701, five boards, ten frames). Recording those eight in the debt file would make this control hold and
    # would turn the gate green over a defect that is still there, which is the trade this entry refuses. Register it
    # the day hb_toolkit.c draws the full word: the debt file then empties, the same plant still fails, and the entry
    # moves out of this list into CONTROLS with frames {"boards": ["t-embed-cc1101"], "all": True}.
    "check_ui_copy.py": "the plant is written and fires: break_ui_copy puts screen_settings.c in a settings row and "
                        "the gate line fails on it as a file name. What is missing is the green side. The debt file "
                        "fails a text that is not on it as well as a line that no longer matches, so a control's "
                        "green side must be the tree's own set, and the tree's own set is red on eight UNPROV frames "
                        "Q701 owns. Register it with frames {boards: [t-embed-cc1101], all: True} the day "
                        "hb_toolkit.c draws the full word and the debt file empties.",
}
# A control that exists, on a branch that has not merged. Not a "no control written" reason, so it does not spend
# the UNCONTROLLED budget, which may not grow; and not a pass, because nothing on this tree has shown the checker
# can fail. The entry names where the control is and which head carries it, and it is deleted at the merge, when the
# checker and its control arrive together (Q689).
CONTROLLED_ELSEWHERE = {
    "check_back.py": "control lands from branch ui/sheet-launcher at 90a0f8b4 (its plant holds there); main does "
                     "not get a second control. Resolves at merge.",
}


HERE = pathlib.Path(__file__).resolve().parent


TAKES_NO_TREE_ARG = {"check_fields.py", "check_timefmt.py"}


def run_checker(tree, name):
    # A checker can live in the tree or in the drop the audit carries; either way the control runs it against
    # the copy under test. build_flags, status_buffer and state_sentences are drop-only, and their controls are
    # as real as the tree's.
    path = tree / "host" / "tests" / name
    cwd = str(tree)
    if not path.exists():
        render = tree / "host" / "render" / name
        if render.exists():
            # A render-side checker runs from host/render: check_lock_back.py runs ./render, and the binary is there.
            path, cwd = render, str(tree / "host" / "render")
        else:
            path = HERE / ("qareen-" + name)
    if not path.exists():
        return 99, "no %s in the tree or the drop" % name
    env = dict(os.environ, QAREEN_ROOT=str(tree))
    # check_fields takes --list/--src flags and reads its own location; a positional tree is an argparse error.
    args = [] if name in TAKES_NO_TREE_ARG else [str(tree)]
    frames = (CONTROLS.get(name) or {}).get("frames")
    out = None
    if frames:
        # A checker that reads frame records read /tmp/hb-render, which is whatever the last render of ANY tree
        # left there: the green side and the red side shared it, so a plant that changed the drawing was read
        # through frames drawn by the unplanted binary, and a control could report red or green about a render it
        # had not made. The copy now draws into a directory of its own, and the checker is pointed at it.
        out = tempfile.mkdtemp(prefix="ncf-")
        MADE.append(out)
        rendered_all = False
        if frames.get("all"):
            # Every scene and every app for each board, from the renderer's own tables: the frame set a checker whose
            # debt file names several boards has to read. sweep.sh writes one shared directory and clears it per
            # board, so a checker run after the sweep sees only the last board's frames. This writes one directory per
            # board and prints what it rendered, so a set that shrinks under the checker is visible.
            rendered = []
            for board in frames["boards"]:
                bout = pathlib.Path(out) / board
                bout.mkdir(parents=True, exist_ok=True)
                benv = dict(os.environ, HB_BOARD=board, HB_FAKE_APS="1", HB_ALLOW_DIRTY="1", HB_OUT_DIR=str(bout))
                apps = subprocess.run(["./render", "apps"], capture_output=True, text=True, env=benv,
                                      cwd=str(tree / "host" / "render"))
                scenes = subprocess.run(["./render", "scenes"], capture_output=True, text=True, env=benv,
                                        cwd=str(tree / "host" / "render"))
                if apps.returncode != 0 or scenes.returncode != 0:
                    shutil.rmtree(out, ignore_errors=True)
                    return 98, "the renderer could not answer its own tables for %s" % board
                runs = ([["./render"]] + [["./render", "app", a] for a in apps.stdout.split()]
                        + [["./render", sc] for sc in scenes.stdout.split()])
                for cmd in runs:
                    r = subprocess.run(cmd, capture_output=True, text=True, env=benv,
                                       cwd=str(tree / "host" / "render"))
                    if r.returncode != 0:
                        shutil.rmtree(out, ignore_errors=True)
                        return 98, "the render for %s exited %d, so there are no frames to read" % (board, r.returncode)
                rendered.append("%s: %d render(s)" % (board, len(runs)))
            print("negative_controls: frames rendered into %s (%s)" % (out, ", ".join(rendered)))
            rendered_all = True
        for board in ([] if rendered_all else frames["boards"]):
            # One directory per board. A shared one let the second board's render overwrite the first's records under
            # the same scene names, so a checker whose debt file names two boards saw one board's frames and failed on
            # the other's lines - the copy was measuring a directory, not a board.
            bout = pathlib.Path(out) / board
            bout.mkdir(parents=True, exist_ok=True)
            renv = dict(os.environ, HB_BOARD=board, HB_FAKE_APS="1", HB_ALLOW_DIRTY="1", HB_OUT_DIR=str(bout))
            r = subprocess.run(["./render"] + frames.get("render", []), capture_output=True, text=True, env=renv,
                               cwd=str(tree / "host" / "render"), timeout=300)
            if r.returncode != 0:
                shutil.rmtree(out, ignore_errors=True)
                return 98, "the render for %s exited %d, so there are no frames to read" % (board, r.returncode)
        board = frames["boards"][0]
        args = [a.format(tree=str(tree), out=out, board=board) for a in frames["args"]]
        env["HB_OUT_DIR"] = out
    try:
        p = subprocess.run([sys.executable, str(path)] + args, capture_output=True, text=True, env=env, cwd=cwd)
    finally:
        if out:
            shutil.rmtree(out, ignore_errors=True)
    last = (p.stdout.strip().splitlines() or [""])[-1]
    return p.returncode, last


def copy_tree(tree, dest):
    # The device build tree (hundreds of MB) and generated notes are not what any checker reads; copying them per
    # plant made one run write over 13 GB and time out.
    # dirs_exist_ok: make_work hands this a directory mkdtemp has already made, and the first version of the shared
    # copy raised FileExistsError there every time - so the shared shape never ran, every plant still got its own
    # copy, and the run that "measured" it was measuring the shape it was meant to replace.
    shutil.copytree(tree, dest, symlinks=True, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("build", "graphify-out", "__pycache__"))
    # build/ is 378 MB of device build output and is not copied, but the one file in it the harness needs is the
    # generated header the render is compiled against. Without it every plant that rebuilds the harness failed with
    # an undeclared identifier in the middle of hb_input_indev.c, which is a copy that cannot build rather than a
    # checker that cannot fail - the red direction of that control had never run.
    gen = pathlib.Path(tree) / "build/esp-idf/qareen/gen"
    if gen.is_dir():
        shutil.copytree(gen, dest / "build/esp-idf/qareen/gen")
    else:
        # Silent when it was missing: the copy then failed deep inside a checker's compile with an undeclared
        # identifier, which reads as "the checker is broken" when the truth is "the tree has no generated header".
        # The header is a build artefact that a clean tree or a moved build/ does not have, so say which path.
        raise SystemExit("tree has no generated harness header at %s: run `make -s render` in the tree first, "
                         "the copies cannot build without it" % gen)
    # Two build outputs a checker measures rather than draws: check_image_fit reads the app image and the bootloader
    # against the partition table. They are 1.7 MB together, against 378 MB for build/, and without them that
    # checker fails on every copy with "there is no build/qareen.bin to measure" - a copy that cannot be measured
    # rather than a checker that cannot fail.
    for rel in ("build/qareen.bin", "build/bootloader/bootloader.bin"):
        src = pathlib.Path(tree) / rel
        if src.is_file():
            (dest / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dest / rel)


def build_harness(dest):
    """Rebuild the render harness inside a copy of the tree.

    The checkers that read a frame read what ./render draws, and a copy carries the binary built from the unplanted
    source - so a plant that edits a page changes nothing until the copy's harness is rebuilt, and the control
    reports green while measuring the old binary. A copy that cannot build is not a control either: that raises.
    """
    r = subprocess.run(["make", "-s", "render"], cwd=str(dest / "host" / "render"),
                       env=dict(os.environ, HB_ALLOW_DIRTY="1"), capture_output=True, text=True)
    if r.returncode != 0:
        # A plant that stops the harness compiling is not a control: the checker never ran, so the control did not
        # run. The runner names the plant and carries on; it must not read as the checker failing to catch it.
        raise PlantIneffective("plant copy cannot build its harness: %s" % (r.stderr or r.stdout)[-400:])


# Directories this run made, so a run that is killed still takes them with it: timeout sends SIGTERM, and a killed
# run that leaves 20 GB of copies behind is the thing this shape exists to stop.
MADE = []


def _take_it_down(signum, frame):
    for d in MADE:
        shutil.rmtree(d, ignore_errors=True)
    sys.exit(1)


signal.signal(signal.SIGTERM, _take_it_down)


def tree_bytes(tree):
    """Roughly what a copy costs: the tree without the build output, which copy_tree does not take."""
    total = 0
    for base, dirs, files in os.walk(tree):
        dirs[:] = [d for d in dirs if d not in ("build", "graphify-out", "__pycache__", ".git")]
        for f in files:
            try:
                total += os.path.getsize(os.path.join(base, f))
            except OSError:
                pass
    return total


def make_work(tree):
    """The one copy of the tree a run uses, made once and reset between plants.

    A copy per plant was 0.6 GB each and about fifty of them: a full run wrote roughly 20 GB to /tmp and took longer
    than a gate may, and a run that was killed left all of it behind. One copy, reset with git between plants, is the
    same measurement at a fiftieth of the disk.
    """
    need = tree_bytes(tree)
    free = shutil.disk_usage(tempfile.gettempdir()).free
    if free < need * 2:
        raise SystemExit("negative_controls: %d MB free in %s and a copy of the tree is %d MB; refusing to start, "
                         "because a run that fills the disk leaves the next one nothing to work in"
                         % (free // (1 << 20), tempfile.gettempdir(), need // (1 << 20)))
    work = pathlib.Path(tempfile.mkdtemp(prefix="nc-work-"))
    MADE.append(work)
    copy_tree(tree, work)
    return work


def reset_work(work):
    """Put the copy back to the tree it was made from, keeping what git ignores.

    Ignored files are kept on purpose: the built harness and the generated header are what the frame checkers read,
    and removing them would make every one of those plants fail to build for a reason that is not the plant.
    """
    # build/ and host/render are kept out of the clean: the generated header and the built harness live there, git
    # does not track them, and the first version of this reset removed them - so every plant that rebuilds failed
    # with an undeclared identifier in the middle of hb_input_indev.c, which is a copy that cannot build rather than
    # a plant that does not plant.
    for cmd in (["reset", "--hard", "-q"], ["clean", "-qfd", "-e", "build", "-e", "host/render"]):
        r = subprocess.run(["git", "-C", str(work)] + cmd, capture_output=True, text=True)
        if r.returncode != 0:
            raise SystemExit("cannot reset the work copy: %s" % (r.stderr or r.stdout)[-300:])


def tree_is_clean(tree):
    r = subprocess.run(["git", "-C", str(tree), "status", "--porcelain"], capture_output=True, text=True)
    return r.returncode == 0 and not r.stdout.strip()


def tree_dirt(tree):
    """Q720: a refusal has to say what it refused on. "DIRTY, no control ran" named a state and not a cause, and the
    cause was one line of porcelain away - a file a killed run had left behind reads exactly like a tree somebody was
    editing, and the next run then refuses on damage the previous one did."""
    r = subprocess.run(["git", "-C", str(tree), "status", "--porcelain"], capture_output=True, text=True)
    lines = [l for l in (r.stdout or "").splitlines() if l.strip()]
    if not lines:
        return "(git said the tree is dirty and listed nothing)"
    shown = "; ".join(l.strip() for l in lines[:6])
    return shown + (" ... and %d more" % (len(lines) - 6) if len(lines) > 6 else "")


def main():
    # Q716, one layer down: this checker prints a line per control as it holds, and piped to a file those lines sat in
    # a buffer - a run that exited 2 saying the tree was dirty reached its reader as an exit code with no sentence at
    # all. Every line is out as it happens, so a cut-short or refusing run leaves the reading it made.
    sys.stdout.reconfigure(line_buffering=True)
    if len(sys.argv) < 2 or not os.path.isdir(sys.argv[1]):
        sys.exit("usage: negative_controls.py <tree> [--list]")
    tree = pathlib.Path(sys.argv[1]).resolve()
    tests = tree / "host" / "tests"
    if not tests.is_dir():
        sys.exit("negative_controls: no host/tests under %s" % tree)
    # Decided 2026-12-10, before anything is measured: a plant test on an uncommitted tree measures something
    # other than what is committed, and the mode changes the experiment - the same gate took four minutes on a
    # dirty tree where it takes two on a clean one. It does not run there at all, and it says so with an exit code
    # of its own so a runner can report UNRUN rather than green. Nothing below this line runs on a dirty tree,
    # including the registry count, so a DIRTY run cannot be read as a statement about the controls.
    if not tree_is_clean(tree):
        print("negative_controls: DIRTY - %s. No control ran. A plant test on an" % tree_dirt(tree))
        print("negative_controls: the tree has uncommitted changes, so no control ran. A plant test on an "
              "uncommitted tree measures something other than what is committed, and this gate is the one thing "
              "that says whether a green number is worth anything. Commit first; exit 2 means UNRUN, not passed "
              "and not failed.")
        return 2
    # Q678: the registry read only host/tests, so every checker under host/render - the ones the newest work
    # rests on, check_lock_back.py among them - was outside its subject altogether. It covers both now, and the
    # "control or a reason" rule applies to what it gained.
    present = sorted(p.name for p in tests.glob("check_*.py"))
    render_dir = tree / "host" / "render"
    present += sorted(p.name for p in render_dir.glob("check_*.py"))
    present = sorted(set(present))
    # --only a,b runs a subset: a full run is longer than one tool call, and a harness that can only run whole is a
    # harness nobody can check in halves.
    only = None
    for i, a in enumerate(sys.argv):
        if a == "--only" and i + 1 < len(sys.argv):
            only = {n.strip() for n in sys.argv[i + 1].split(",") if n.strip()}
    # --part i/n: the i-th of n strided slices of the registry, cut from the registry itself. The gate lines used to
    # carry two typed lists of 41 names, so a control registered after they were typed was in the registry and in
    # neither half - sixteen of them, every one of this session's, never ran in the gate (Q685). A list in a
    # Makefile is a second owner of the registry; a slice of it is not.
    part_i = part_n = None
    for i, a in enumerate(sys.argv):
        if a == "--part" and i + 1 < len(sys.argv):
            try:
                part_i, part_n = (int(x) for x in sys.argv[i + 1].split("/"))
            except ValueError:
                sys.exit("negative_controls: --part takes i/n, e.g. 1/2")
            if not (1 <= part_i <= part_n):
                sys.exit("negative_controls: --part i/n needs 1 <= i <= n")
            only = set(sorted(CONTROLS)[part_i - 1::part_n])
            print("negative_controls: part %d/%d holds %d of %d registered controls" % (part_i, part_n, len(only), len(CONTROLS)))
    # A name that is not registered runs nothing and reports nothing: --only with a typo would print "all hold"
    # over an empty set, which is the green number that is not true. Unknown names are an error, not a filter.
    if only is not None:
        unknown = sorted(n for n in only if n not in CONTROLS)
        if unknown:
            sys.exit("negative_controls: --only names no registered control: %s (registered: %s)"
                     % (", ".join(unknown), " ".join(sorted(CONTROLS))))
    if len(sys.argv) > 2 and sys.argv[2] == "--list":
        for n in sorted(CONTROLS):
            print(n)
        return 0
    if len(sys.argv) > 2 and sys.argv[2] == "--report":
        # One line per registered checker: "holds <name>" or "fails <name>". The runner reads this so a
        # green in its total is a checker whose control holds, not merely a checker somebody registered.
        work = make_work(tree)
        try:
            for name in sorted(CONTROLS):
                spec = CONTROLS[name]
                if name not in present:
                    print("fails %s" % name)
                    continue
                if spec.get("fix") is None:
                    g_rc, _ = run_checker(tree, name)
                else:
                    reset_work(work)
                    spec["fix"](work)
                    g_rc, _ = run_checker(work, name)
                if spec.get("break") is None:
                    r_rc, _ = run_checker(tree, name)
                else:
                    r_rc = 1
                    for br in (spec["break"] if isinstance(spec["break"], list) else [spec["break"]]):
                        reset_work(work)
                        br(work)
                        if spec.get("build"):
                            build_harness(work)
                        rc, _ = run_checker(work, name)
                        if rc == 0:
                            r_rc = 0
                print("%s %s" % ("holds" if (g_rc == 0 and r_rc != 0) else "fails", name))
        finally:
            shutil.rmtree(work, ignore_errors=True)
        return 0

    bad = 0
    for n in present:
        if n not in CONTROLS and n not in UNCONTROLLED and n not in CONTROLLED_ELSEWHERE:
            # The old line read "no control registered and no reason recorded", which sounds like a statement
            # about this checker's registry entry and is really a statement about the tree having more checkers
            # than the registry covers. It says which one now, with both counts, because a sentence about the
            # reporter was being read as a sentence about the subject.
            print("FAIL unproven   %-34s not in the control registry: it holds %d checkers, the tree has %d, and "
                  "nothing has shown this one can fail" % (n, len(CONTROLS), len(present)))
            bad = 1
        elif n in UNCONTROLLED:
            print("unproven        %-34s %s" % (n, UNCONTROLLED[n]))
        elif n in CONTROLLED_ELSEWHERE:
            print("control elsewhere %-32s %s" % (n, CONTROLLED_ELSEWHERE[n]))
        elif n in REASONED:
            print("reasoned        %-34s %s" % (n, REASONED[n]))
    for n, why in REASONED.items():
        # A reason is only a reason if it says what would make the checker provable. "Not worth it" is a shrug.
        if "would take" not in why:
            print("FAIL reasoned   %-34s has no path: say what it would take to make it provable" % n)
            bad = 1
    # The ceiling decides what blocks the run. It must not decide what gets counted: a list printed as "cap 21" while
    # it holds twenty-five reads as a list of twenty-one, and the reader never learns the difference. So the overage is
    # its own number, said out loud, whether or not the run is blocked by it.
    over = max(0, len(UNCONTROLLED) - UNCONTROLLED_CAP)
    if over:
        print("FAIL uncontrolled list holds %d entries, %d over its ceiling of %d - it may not grow"
              % (len(UNCONTROLLED), over, UNCONTROLLED_CAP))
        bad = 1

    # One copy for the whole run, reset between plants. A tree with uncommitted changes cannot be reset to the state
    # it was copied in, so it keeps the old shape - a copy per plant - and says so, because a shared copy that
    # silently measured HEAD instead of the tree would be the worst of both.
    shared = True
    tmpdir = tempfile.mkdtemp(prefix="nc-")
    MADE.append(tmpdir)
    tmp = pathlib.Path(tmpdir)
    work = None
    try:
        if shared:
            work = make_work(tree)
        for name in sorted(CONTROLS):
            if only is not None and name not in only:
                continue
            if name not in present and not (HERE / ("qareen-" + name)).exists():
                print("FAIL missing     %-34s registered here but neither in the tree nor in the drop" % name)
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
                if work is not None:
                    reset_work(work)
                    d = work
                else:
                    d = tmp / ("g-" + name)
                    copy_tree(tree, d)
                try:
                    spec["fix"](d)
                except PlantIneffective as e:
                    print("plant ineffective, control did not run: %-30s %s" % (name, e))
                    bad = 1
                    continue
                g_rc, g_last = run_checker(d, name)
                g_where = "plant"
            # red direction
            if spec.get("break") is None:
                r_rc, r_last = run_checker(tree, name)
                r_where = "tree"
            else:
                r_rc, r_last, r_where = 1, "", "plant"
                ineffective = False
                for k, br in enumerate(spec["break"] if isinstance(spec["break"], list) else [spec["break"]]):
                    if work is not None:
                        reset_work(work)
                        d = work
                    else:
                        d = tmp / ("r-%s-%d" % (name, k))
                        copy_tree(tree, d)
                    try:
                        br(d)
                        if spec.get("build"):
                            build_harness(d)
                    except PlantIneffective as e:
                        print("plant ineffective, control did not run: %-30s %s" % (name, e))
                        bad = 1
                        ineffective = True
                        continue
                    rc, last = run_checker(d, name)
                    if rc == 0:
                        r_rc, r_last = 0, last
            if spec.get("break") is not None and ineffective:
                # Already printed as "plant ineffective". It used to fall through to the line below with r_rc left at
                # 1, and print "control holds ... red on no plant" for a control that had not run - a verdict from
                # an instrument that never looked (Q683).
                pass
            elif g_rc == 0 and r_rc != 0:
                print("control holds   %-34s green on %s, red on %s" % (name, g_where, r_where))
            else:
                print("CONTROL FAILS   %-34s green-on-%s rc=%d (%s); red-on-%s rc=%d (%s)"
                      % (name, g_where, g_rc, g_last[:60], r_where, r_rc, r_last[:60]))
                bad = 1
    finally:
        # The work copy is its own mkdtemp, not inside tmpdir, so removing tmpdir left it behind: a clean run left
        # 684 MB in /tmp and the next run had to be cleared by hand. Both go.
        if work is not None:
            shutil.rmtree(work, ignore_errors=True)
        shutil.rmtree(tmpdir, ignore_errors=True)
    with tempfile.TemporaryDirectory(prefix="ncg-") as tmp:
        tmp = pathlib.Path(tmp)
        for name, spec in sorted(GATE_CONTROLS.items()):
            if part_i is not None and part_i != 1:
                break   # the gate controls run in part 1 only, not once per part
            env = dict(os.environ, HB_ALLOW_DIRTY="1")
            g = subprocess.run(spec["cmd"], cwd=str(tree / spec["cwd"]), env=env, capture_output=True, text=True)
            d = tmp / "gate"
            copy_tree(tree, d)
            try:
                spec["break"](d)
            except PlantIneffective as e:
                # The checker loop below learned this and this loop did not: a plant that cannot rebuild the copy
                # stopped the whole run with a traceback, so the controls after it never ran and the gate read as a
                # crash rather than as a plant that did not land. Name it, record it as not run, carry on.
                print("plant ineffective, control did not run: %-30s %s" % (name, e))
                bad = 1
                shutil.rmtree(d, ignore_errors=True)
                continue
            r = subprocess.run(spec["cmd"], cwd=str(d / spec["cwd"]), env=env, capture_output=True, text=True)
            if g.returncode == 0 and r.returncode != 0:
                print("control holds   %-34s green on tree, red on plant" % name)
            else:
                print("CONTROL FAILS   %-34s green-on-tree rc=%d; red-on-plant rc=%d" % (name, g.returncode, r.returncode))
                bad = 1
            shutil.rmtree(d, ignore_errors=True)
    # What the headroom is, said as it is. The first version of this line read "not at it" at 21 of a permitted 21,
    # because the comparison is > and the ceiling is the first number that breaks. That was the code telling the truth
    # and the sentence lying: there is no headroom at the ceiling, and a reader who takes "not at it" away from this
    # line believes in room that the next naked control spends. Same defect as the cap hiding the count, one layer up.
    if len(UNCONTROLLED) > UNCONTROLLED_CAP:
        head = "%d over the ceiling, and counted" % over
    elif len(UNCONTROLLED) == UNCONTROLLED_CAP:
        head = "at the ceiling, no headroom"
    else:
        head = "%d below the ceiling" % (UNCONTROLLED_CAP - len(UNCONTROLLED))
    print("negative_controls: %d registered, %d without a control (naked, cap %d - %s), %d reasoned, %s"
          % (len(CONTROLS), len(UNCONTROLLED), UNCONTROLLED_CAP, head,
             len(REASONED), "all hold" if bad == 0 else "not all hold"))
    return bad


if __name__ == "__main__":
    sys.exit(main())
