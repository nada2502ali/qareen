# Q364 closed: every app start hook returns HB_OK, so the refusal path has never run

Status: plan, not implemented. Written from the tree at `e97ac37`.

## 1. What is there

- `hb_app_launch()` (`hb_app.c:170-177`) calls `s->app->start()` and, on a non-`HB_OK` result, logs and returns
  the result **without** setting `HB_APP_RUNNING`. The refusal machinery is written.
- No hook in the tree can produce a non-`HB_OK` result: `app_csi`, `app_defense` and `app_wifi` return `HB_OK`
  unconditionally, and the two hooks that can fail drop their own result inside their bodies.
- `hb_app.c` is in the host source set (`SRC_HB` in `host/render/Makefile`) and **no suite links it**. So the file
  is present and untested by a suite - the third polarity of today's defect: absent from the image, present but
  stubbed, present and never linked. All three look like a green build.
- It is not unexercised, and the audit's Q368 is the correction: `host/render/main_render.c` drives the lifecycle
  for every registered app (`hb_app_count()` at :838 and the launch/tick it walks) and asserts four properties
  through the rendered frames. What that harness cannot reach is the permission refusal, the six refusal codes,
  a start hook failing, and crash accounting in any form: `hb_app_note_crash` has no caller outside `hb_app.c` and
  `hb_app_crashes` has no reader. Q364 closed's suite is about those four, not about the lifecycle.
- Consequence in the product: with the radio held elsewhere, Defense sets `RUNNING`, logs "defense started",
  draws the page, and no frame is ever seen; the terminal's app list says running.

## 2. Order, and why

The refusal path has never executed, so the first change is not a return value - it is bringing a path into
existence. The test that walks it comes first, with a synthetic failing hook, so the first green is a green on a
path already known to fail correctly.

## 3. The suite: `host/tests/test_app_start.c`

`hb_app.h`'s `lv_obj_t` is a forward declaration in `hb_types.h:15`, so the suite includes `hb_app.h` without LVGL.
It links `hb_app.c` and `hb_log.c` and supplies twelve one-line fakes: `hb_boot_id`, `hb_cat_name`,
`hb_event_publish_simple`, `hb_evidence_write`, `hb_gate_check`, `hb_gate_decision_name`, `hb_perm_check`,
`hb_scope_confirmed`, `hb_scope_current`, `hb_time_source_str`, `hb_time_unix`, `esp_timer_get_time`. Every one of
them is a symbol the device build defines, so each gets a line in `stubs-allowed.txt` with its exit condition.

The synthetic app's `start` returns the new code. Four claims, and the file says in a comment that the first one
alone would have passed on today's code:

1. the state after the failure is `HB_APP_STOPPED`;
2. the refusal page is what the UI is asked to draw, not the app's own view;
3. the sentence names the resource that could not be acquired;
4. the failure is logged.

## 4. The code change

A new result code - not `HB_ERR_STATE`, which means "already running, show the page", so reusing it would draw the
app that failed to start instead of the refusal. A hook that could not acquire the radio returns it, and the app's
`start` propagates its body's result instead of dropping it. The three apps that can fail get their result
returned; the refusal text names the resource.

## 5. Order

Q364 closed, then Q367 (one suite linking the console with the real scope module, which is the pair that has never run
together), then the BLE row, then Q362 closed, then Q363.

## 6. Not in this item

The BLE row (`app_ble.c:19-22`, "No devices seen yet" after a refused acquire) is next and separate. Q362 closed's wrap
detect and Q363's scope counter follow it.

## 7. What was built, and what was red first

- The suite `host/tests/test_app_start.c`, 13 checks: the hook's own code comes back, the state is STOPPED, the
  hook ran once, the failure is read back out of the **real** log ring (not a fake that would prove only that a fake
  was called) naming the app, the refusal sentence names the resource and is not the app's name alone, a stopped app
  is not foreground, a working hook returns HB_OK and RUNNING, a second launch says HB_ERR_STATE, and a launch that
  works clears the refusal so the next refusal page cannot show a stale sentence.
- The fakes are five, not the twelve the plan listed: `hb_log_write`, `hb_cat_name`, `hb_time_unix` and
  `hb_time_source_str` are defined by `hb_log.c`, `hb_app.c` and `stub_hal.c`, which the suite links; and
  `hb_gate_decision_name` is a static inline in `hb_gate.h`. Linking the real ones is the stronger suite.
- The failing direction: on the tree before this item the suite does not compile at all - `HB_ERR_RESOURCE` and
  `hb_app_refusal()` do not exist - and with the code added but the hooks left alone, `app_defense` and `app_csi`
  still returned HB_OK over a refused radio. The manager path was proved by the synthetic hook; the two real hooks
  are changed to return their body's result and to name the resource, and they are **compile-verified only**: no
  suite links them, because both need LVGL. That limit is stated rather than papered over.
- `app_wifi`'s `start` is `s_dirty = true; return HB_OK;` and cannot fail; its radio refusal lives in the scan
  worker, which already reports "radio busy" on the page. The BLE row (Q352) is the same shape and is next.
