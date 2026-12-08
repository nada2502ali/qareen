# Q401: the stop button, on the handle Q407 built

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

## What this does not prove

The lease has one releaser by construction, and no test walks that on a host: `app_wifi.c` needs
LVGL to link. It is compile-verified in the device build and frame-verified for the STOPPING state,
and the claim "the worker is the only releaser" is a reading of the file, not a measurement. That is
the honest limit of this batch.

The frame: `HB_WIFI_STOPPING=1 ./render app wifi`, showing STOPPING in the box and "stopping: radio
released when the scan ends" in the footer, rendered from the commit that ships it.
