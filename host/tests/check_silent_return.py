#!/usr/bin/env python3
"""Q352: an abandoned action must leave a trace.

`app_csi.c:46` returned on a refused radio acquire with no log, no UI call and no state change. It was found
by reading, which is not a gate. This is the gate, and it is a triage instrument, not a proof.

**What it cannot see, and this belongs in the header so nobody later mistakes a green run for the stronger
claim.** `app_ble.c:19-22` is the worst instance in Q352 and this check passes it: a refused acquire sets
`s_dirty`, and `s_dirty` is a state change, so a rule that asks "did anything move" is satisfied. What the
page then says is "No devices seen yet.", which is false. The rule that would catch that is about what the
page says, not about whether something changed, and no scan can state it. Q352's closure is a case per
instance that asserts the sentence on the glass; this check only keeps the shape from spreading silently.

**The rule.** A line that tests a call result or a condition, where a `return` appears within the next four
lines, and where none of these appears in the same window:

    HB_LOG*  say(  say2(  lv_label*  lv_obj_set_style*  _set_state  hb_status_bar*  fit_note
    hb_event_publish  printf  out(

**The baseline is the point.** Seventeen sites match today. Sixteen are benign and are listed below with the
reason; the seventeenth was real. A check tuned down to one hit would be a check nobody can predict; a check
with a named, stable list of false hits is one whose red light means something. When this goes red, the first
question is whether the new line is the eighteenth benign site or the second real one, and the answer belongs
in this list with its reason, or in the register.
"""
import os
import re
import sys

# The tree under test, from the runner's two conventions before this file's own location: a checker that derives
# its root from where it is installed scans nothing when it is run from the drop directory, and "0 sites" then reads
# as a green.
ROOT = (os.environ.get("QAREEN_ROOT")
        or (sys.argv[1] if len(sys.argv) > 1 else "")
        or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SCAN = ["components/qareen/src", "components/qareen/main"]

TRACE = re.compile(r"HB_LOG|say\(|say2\(|lv_label|lv_obj_set_style|_set_state|hb_status_bar|fit_note|"
                   r"hb_event_publish|hb_app_note|hb_app_row|printf|\bout\(")
TEST = re.compile(r"if\s*\(.*(HB_OK|HB_ERR|!=|==\s*false|!hb_|!lv_|pdTRUE|pdPASS)")
RETURN = re.compile(r"\breturn\s*;")

# file, the stripped source line, why it is allowed to be silent. A site whose line is gone must be removed
# from this list: a baseline that keeps entries nobody can find is a place findings retire into.
BENIGN = [
    # A6: the frame seed. Only the harness reaches it (hb_hal_simulated() is false on every board), nothing has
    # happened when it returns, and a log line here would be the frame reporting on its own fixture.
    ("components/qareen/src/apps/app_tracker.c",
     "if (!hb_hal_simulated()) return;",
     "the harness-only seed: a device never takes this path, and a return with nothing done has nothing to say"),
    # The seven the scan found on 2026-12-23, decided one at a time. Five are event filters on the object that owns the
    # press, one is a pointer to an object the redraw deleted, one is a redraw whose rebuild is the work, and one is a
    # refusal that draws its own sentence.
    ("components/qareen/src/ui/hb_ui.c",
     "if (s_back_obj && !lv_obj_is_valid(s_back_obj)) s_back_obj = NULL;",
     "a pointer to an object a redraw deleted is cleared before it is used, and the function goes on to give the group "
     "the new object: the state change is the line itself, so nothing a person pressed was abandoned"),
    ("components/qareen/src/ui/hb_ui.c",
     "if (lv_event_get_target(e) != s_notice) return;",
     "a notice event from another object is not this handler's: the notice was not dismissed and no request to dismiss "
     "it was dropped, the press belongs to the object that sent it"),
    ("components/qareen/src/apps/app_csi.c",
     "if (!s_shown || strcmp(s_shown, state) != 0) {",
     "the word the head and the row show has changed, so the page is rebuilt and the rebuild is the whole of the work; "
     "returning here is what redrawing on a change means, and the unchanged case falls through to writing the numbers"),
    ("components/qareen/src/apps/app_nfc.c",
     "if (hb_hal_radio_acquire(\"nfc-lab\", HB_RADIO_NFC, HB_EFFECT_RADIO_RX, 0, &lease) != HB_OK) {",
     "the refusal is not silent: radio_not_taken() draws who holds the radio and why the poll could not run, and this "
     "return is the sentence being shown rather than swallowed"),
    ("components/qareen/src/apps/app_subghz.c",
     "if (lv_event_get_target(e) != s_band) return;",
     "an event from anything but the band selector is not a band change; the press belongs to the object that owns it "
     "and its own handler runs"),
    ("components/qareen/src/apps/app_subghz.c",
     "if (lv_event_get_target(e) != s_gauge) return;",
     "the same filter on the gauge: a press on the band selector must not be read as a gauge press, and the gauge's own "
     "handler is the one that acts on it"),
    ("components/qareen/src/apps/app_wifi.c",
     "if (lv_event_get_target(e) != s_page) return;",
     "a press on a row of the page is not a press on the page: the row's handler runs, and returning here keeps the "
     "page's own press from firing twice"),
    ("components/qareen/src/ui/screen_home.c",
     "if (c != LV_EVENT_FOCUSED && c != LV_EVENT_DEFOCUSED) return;",
     "an event filter on the sheet page's row: it runs on the two focus events and returns on every other one, which is "
     "what a filter is for - nothing a person asked for was abandoned, the event was not this handler's"),
    ("components/qareen/src/apps/app_terminal.c",
     "if (in && lv_indev_get_type(in) != LV_INDEV_TYPE_POINTER) return;",
     "the console's key filter: a key from anything other than a pointer is not the press this handler acts on, and the "
     "release-as-click case is handled by the handler that owns it, so returning here abandons no request"),
    ("components/qareen/src/apps/hb_apps_ui.c",
     "if (!lv_obj_has_flag(body, LV_OBJ_FLAG_SCROLLABLE)) return;",
     "a body that cannot scroll has nothing to make reachable: the claim is about a scrollable page, and a page that "
     "does not scroll has no content behind a fold to reach"),
    ("components/qareen/src/apps/hb_apps_ui.c",
     "if (!g || !s_body || !lv_obj_is_valid(s_body)) return;",
     "a page with no group, no body or a body already destroyed has nothing to give the focus to: the page is either "
     "not built yet or already gone, and a focus given to nothing is the defect this claim exists to prevent"),
    ("components/qareen/src/ui/hb_input_indev.c",
     "if (!hb_hal_input_present()) return;",
     "an init on a board with no input device creates no input device; nothing a person asked for was abandoned"),
    # The launcher's tile-open line went in 3b058448 ("the launcher drawn to the approved sheet"); its baseline entry was
    # left behind and this checker has been reporting it as stale since. Retired here rather than deleted quietly.
    ("components/qareen/src/ui/hb_ui.c",
     "if (hc && hc != own) lv_obj_add_flag(hc, LV_OBJ_FLAG_HIDDEN);",
     "the return four lines below it comes after back_in_group_set(own): the other header's chevron is hidden and this "
     "page's chevron is the one the group holds, so nothing was abandoned - the two calls are the whole of the work"),
    ("components/qareen/src/ui/hb_ui.c",
     "if (!b || !lv_obj_is_visible(b)) b = s_bar ? tagged_back(s_bar) : NULL;",
     "a page with no visible back gives the group NULL before it returns, so the state says there is no back to press "
     "rather than leaving the group pointing at one nobody can see"),
    ("components/qareen/src/ui/hb_ui.c",
     "if (s_cur_page != s_home || !s_home) return;",
     "a page turn on a launcher that is not the page showing rebuilds nothing: the press can only come from a MORE "
     "cell the launcher itself drew, so the page it names is the page showing"),
    ("components/qareen/src/core/hb_log.c",
     "if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return;",
     "set_persist: the setting does not take and the page re-reads it, so the display stays true"),
    ("components/qareen/src/core/hb_log.c",
     "if (!s_lock || xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return;",
     "clear: the page re-reads the file's size afterwards, so the display stays true"),
    ("components/qareen/src/core/hb_log.c",
     "if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) { s_dropped++; return; }",
     "the writer: a line lost to a 20 ms mutex timeout is counted in s_dropped, which the Logs page shows, and the "
     "alternative is a log line about the log inside the lock that just timed out"),
    ("components/qareen/src/apps/app_defense.c",
     "if (type != 0) return;",
     "a frame the sniffer does not count is not an action a person took; the counter's own definition is what the "
     "page states, and it states management and data frames"),
    ("components/qareen/src/apps/app_defense.c",
     "if (sub != 8) return;",
     "the frame was already counted and already fed to the rule engine above; only beacon SSID parsing needs sub 8"),
    ("components/qareen/src/ui/hb_widgets.c",
     "if (!b || !lv_obj_is_valid(b)) { s_click_dropped++; return; }",
     "the object the click belonged to is already gone: there is nothing left to act on, and the drop is counted in "
     "s_click_dropped - the counter is the state change, and it is what a later probe reads"),
    ("components/qareen/src/ui/hb_widgets.c",
     "if (lv_event_get_key(e) != LV_KEY_ENTER) return;",
     "a key handler that acts on ENTER alone is not refusing the other keys: they belong to the group and to the focus, "
     "and returning is how they reach it - the handler has no opinion about them to report"),
    ("components/qareen/src/apps/hb_apps_ui.c",
     "if (!lv_obj_is_valid(bar)) return;",
     "a page that built no bar has no actions to join, and a bar freed with its page has nothing to join either: the "
     "join is about a bar that exists, and there is no page left to complain to"),
    ("components/qareen/src/apps/hb_apps_ui.c",
     "if (lv_event_get_key(e) != LV_KEY_ENTER) return;",
     "Q704's body handler acts on ENTER and nothing else, and the same is true of Q705's caller: every other key is the "
     "group's, and returning leaves it there rather than swallowing it"),

]


def norm(line):
    return " ".join(line.strip().split())


def scan():
    hits = []
    for rel in SCAN:
        base = os.path.join(ROOT, rel)
        for dirpath, _dirnames, files in os.walk(base):
            for fn in sorted(files):
                if not fn.endswith(".c"):
                    continue
                path = os.path.join(dirpath, fn)
                relpath = os.path.relpath(path, ROOT)
                with open(path, encoding="utf-8", errors="replace") as fh:
                    lines = fh.read().split("\n")
                for i, line in enumerate(lines):
                    s = line.strip()
                    if not TEST.search(s):
                        continue
                    window = " ".join(lines[i:i + 4])
                    if not RETURN.search(window):
                        continue
                    if TRACE.search(window):
                        continue
                    hits.append((relpath, i + 1, norm(s)))
    return hits


def main():
    if not os.path.isdir(ROOT):
        print("NOT RUN: no tree at %s" % ROOT)
        return 2
    hits = scan()
    known = {(f, norm(t)) for f, t, _why in BENIGN}
    seen = set()
    new = []
    for f, ln, s in hits:
        key = (f, s)
        seen.add(key)
        if key not in known:
            new.append((f, ln, s))
    stale = [k for k in known if k not in seen]
    for f, ln, s in new:
        print("NEW  %s:%d  %s" % (f, ln, s))
        print("     a refusal or abandonment with no log, no UI call and no state change.")
        print("     If it is benign, add it to BENIGN with its reason; if it is real, it is a row.")
    for f, s in stale:
        print("GONE %s  %s" % (f, s))
        print("     the line is gone: remove the baseline entry, or the list becomes a place findings retire into.")
    print("silent-return scan: %d sites, %d known-benign, %d new, %d stale" %
          (len(hits), len(known), len(new), len(stale)))
    return 1 if (new or stale) else 0


if __name__ == "__main__":
    sys.exit(main())
