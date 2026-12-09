# Q400: hb_app_note_crash() has no caller, so the restart-once policy is prose

Status: plan, not implemented. Written from the tree at `75b16c3`.

## 1. What is there

- `hb_app_note_crash()` (`hb_app.c:235`) counts a crash, restarts the app once, leaves it FAILED on the second,
  and publishes `HB_EV_APP_CRASHED`. Nothing calls it, so `s_crashes` is always 0 and `hb_app_crashes()` has no
  number to give any row.
- `hb_task_t` (`hb_task.h`) has name, handle, cancel, running and progress, and no way to report that the work
  ended. `task_entry()` (`hb_task.c:9`) sets `running = false` and deletes itself; a task that died of a fault, a
  task that returned normally and a task that was cancelled are the same three lines.
- `hb_app_t` has start/stop/tick/view and no task handle, so the manager cannot see a task at all.

## 2. The change, in the order it has to happen

1. `hb_task_t` gains `void (*on_exit)(hb_task_t *self, void *ctx); void *exit_ctx;` and a setter
   `hb_task_set_exit(t, cb, ctx)`. `task_entry()` calls it after `fn` returns, before `vTaskDelete`. The task's
   own result is not available - `fn` is `void (*)(void *)` - so the callback reads the flags: `cancel` set means
   somebody asked it to stop, which is not a crash.
2. Each app that starts a task registers an exit callback naming its own id:
   `hb_task_set_exit(&s_task, app_task_exited, "wifi-lab")`. The callback calls `hb_app_note_crash(id)` only when
   `!self->cancel`. That is the whole distinction, and it is why the cancel flag (Q401 closed) has to be read before this
   row can be true.
3. The row that shows the number: the app page's state line reads `hb_app_crashes_for(id)` - a new accessor beside
   `hb_app_crashes()` - so an app that failed twice says so on its own page rather than only in the log.

## 3. The failing direction

`hb_task.c` and `hb_app.c` both build on the host, so this can be measured rather than argued: a suite that starts
a task whose body returns without being cancelled, waits for the exit callback, and asserts `hb_app_crashes()`
went up and the app was restarted once; then a second one and assert it is FAILED and not restarted. On the tree
before the change the callback does not exist, so the suite does not compile - which is the honest form of "red"
for a row that adds an API, and it is to be said in the commit rather than dressed up.

## 4. Not in this item

Q407 (the double radio release) is a separate commit with Q401 closed: the stop path has to consult `hb_task_should_stop`
and let the worker be the only releaser before a crash callback can tell a stop from a fault.

## An idea this item does not build: a body that never returns

The host pump takes a bound, and the bound is on dispatches, not on time. `hb_rtos_pump(n)` runs up to `n`
recorded bodies and then reports `not_done` as a measured failure. That catches a body that returns wrong and a
queue that never drains. It cannot catch a body that hangs: the pump is the caller's own thread, so a body that
never returns never gives the pump back, and there is nothing to time out.

A real timeout needs the body to run somewhere the test can abandon - a forked process, or a thread with a
watchdog that can kill it. Both are outside what this suite does today, and both are a bigger change than the
item that needed them: the crash counter only had to learn the difference between a return and a cancel, and it
does that without a runner.

So it waits here, written down and not built. It is not a defect in Q400 and not a row: it is the next thing a
suite would need if a body's own liveness ever becomes the property under test.
