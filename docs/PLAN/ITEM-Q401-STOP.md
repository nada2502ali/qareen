# Q401 closed: the stop button, on the handle Q407 built

## The defect, read at `feb5bcd`

Three things in Wi-Fi Lab, one cause:

1. `work()` called `hb_hal_wifi_scan(DWELL_MS[s_dwell], &n)` once and then released the lease.
   `hb_task_cancel()` set `cancel`, and nothing read it until the work was already finished, so a
   press of Stop changed a flag and nothing else. `hb_task_should_stop()` had no caller anywhere in
   the tree.
2. `stop_cb()` released the lease from the UI thread while `work()` was inside the scan, and then
   cleared `s_busy`, which let a second scan start over the first. Two owners of one lease.
3. `stop_cb()` set the box to IDLE and said "scan stopped" before anything had stopped. That is a
   sentence the page could not support.

## The fix

- **The loop is core, not the app.** `hb_scanwin_run(total_ms, window_ms, stop, window, ctx, out)`
  runs the dwell in windows, asks `stop()` before each window, cuts the last window to the
  remainder, and reports how much ran. It has no radio, no LVGL and no RTOS in it, so the stop is
  testable with a callback that says yes at a chosen window.
- **The worker is the only releaser.** `stop_cb()` and the page teardown cancel and nothing else.
- **The screen follows the task.** `poll_cb()` draws SCANNING while the task runs, STOPPING once a
  stop has been asked for, and IDLE only after the worker has cleared `s_busy`.

## What proves it, in both directions

`test_scanwin.c`, 18 checks. The stop is asked before the window opens, a stop after two windows
runs two windows and reports `stopped`, a stop before the first window runs none, the last window is
the remainder, and a zero window is refused. Measured red first: with the stop check removed from
`hb_scanwin_run()`, six checks failed ("a stop after two windows runs two windows", "the stop is
reported", "a stop before the first window opens no window" and three more).

## What the gate asserts instead of a reading

"The worker is the only releaser" is now `host/tests/check_release.py`, wired into `make tests`:
for every app that starts a task, `hb_hal_radio_release()` appears once and that one site is inside
the function the task runs. Seen red first - `app_ble.c` released in two places, `work()` line 30
and `stop()` line 89 - and green after the teardown was cut back to a cancel.

The limit that remains: the check is about call sites, so it cannot see a release reached through a
second name (a wrapper function that releases on the app's behalf). If one appears, the check goes
green while the rule is broken; the narrowing is to teach the check the wrappers, or to keep the
release out of every other name.

The busy flag is not gated yet. `s_busy` is cleared in the worker and, on a refused start, in
`scan_cb()`; a check for it needs to know those two are the same decision, and that is the next
narrowing rather than a claim this batch makes.

The frame: `HB_WIFI_STOPPING=1 ./render app wifi`, showing STOPPING in the box and "stopping: radio
released when the scan ends" in the footer, rendered from the commit that ships it.
