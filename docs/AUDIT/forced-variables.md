# Forced variables: which ones name a target, which ones replace a decision

Written 2026-12-10 after Q620. The question this document answers is not "which variables exist" but "what does a row
resting on one of them actually prove". Rule 33 states the test: delete the variable and see whether the frame survives.

## What the number was taken over

Two greps, run on the tree at 10e7cde, and both are recorded here so the next reader can repeat them:

```
grep -rho 'getenv("HB_[A-Z_]*")' --include=*.c --include=*.h . | sed 's/getenv("//;s/")//' | sort -u   -> 64
grep -rn 'getenv("HB_' --include=*.c components/ | wc -l                                            -> 33 sites in product code
```

An earlier count of "twenty variables" came from grepping only `host/render` and `components/qareen/interfaces`. It was a
grep of two directories presented as the tree, which is the same mistake as a row entered from a recollection. The count is
64, and the second generation of fixtures (HB_FIRST_USE, HB_FIRST_USE_ERR, HB_CONFIRM_END, HB_SETTINGS_FORGED,
HB_WIFI_CRASHED, HB_FAKE_BLE, HB_MISSION_PAGE, HB_HOME_PAGE, HB_GPIO_READ_*, HB_FORCE_REFUSAL, HB_FIT_FORCE and the rest)
is where most of them live.

## Three columns, not one

For every variable:

1. **Which rows rest on it.** A row that cannot say this is a row whose proof is unlocated.
2. **Gap or fixture.** A gap exists because the harness could not reach the state, and closes when the state becomes
   reachable. A fixture exists because the state cannot be produced any other way, and stays, labelled.
3. **Forced copy or forced behaviour.** Copy and layout may be forced: the sentence is the thing under test. Behaviour may
   not: a decision replaced by a constant proves the sentence renders and nothing about the decision.

## The nine sites in product code with no build guard

33 of the 64 are read inside `components/`, that is inside product code. Nine of those 33 have no `HB_HOST_BUILD` guard open
at the site, so the branch is in the image:

| site | variable | what it does | gap or fixture | fix |
|---|---|---|---|---|
| `src/ui/hb_ui.c:204` | HB_UI_KEEP_EDITING | turns off the group's edit-mode reset so `editing_proof.sh` can show its second direction | neither: a proof hook, not a state | guard |
| `src/ui/screen_settings.c:128` | HB_SETTINGS_KEEP_REVEAL | makes the token reset do nothing so `token_proof.sh` can fail | neither: a proof hook | guard |
| `src/ui/screen_settings.c:352` | HB_SETTINGS_FORGED | sets the forged-capture count the HAL reports | fixture: the host HAL has no capture to forge | guard |
| `src/apps/app_wifi.c:418` | HB_WIFI_CRASHED | draws "FAILED x2" | fixture: needs two real crashes | guard |
| `src/apps/app_wifi.c:419,428` | HB_WIFI_STOPPING | draws "STOPPING" and its footer | unestablished: a scan in flight may be reachable through the fake AP list, not proved | guard, then prove or keep as fixture |
| `src/apps/app_mission.c:578` | HB_FIRST_USE | first-use state with a fixed fingerprint and key id 7 | unestablished: may be reachable by installing a token and a `trust.pem` into a seeded storage root | guard, then prove or keep as fixture |
| `src/apps/app_mission.c:587` | HB_FIRST_USE_ERR | the refused-token sentence | unestablished: may be reachable by installing a token that names a missing key | guard, then prove or keep as fixture |
| `src/apps/app_mission.c:602` | HB_CONFIRM_END | the confirmation state after the end press | unestablished: the drive probe sends presses, so the state may be reachable by pressing | guard, then prove or keep as fixture |

Two of the nine exist so that a proof can show its second direction. That need is legitimate and belongs behind the guard
like the other seven. A proof that needs its hook compiled into the shipped image is relying on the hook being in the image,
which is worse than the row.

The property that makes the nine safe today is that `getenv` returns NULL on the device. That is a property of the platform,
not of the code: a branch that stays inert only because the environment happens to be empty is the same shape as a check
that is green because it never asked the question. The fix is a build-time guard at each site, or one helper that returns
NULL in a device build, so the branch is absent from the image rather than merely unreached. Either is provable: the device
build should show no reference to the variable, and the harness should still take both directions.

## The instruments, for contrast

The variables that name a target or drive the real code are not forced state and no row resting on them is weakened by them:
HB_BOARD (which profile to draw), HB_GEOM (dumps the geometry tree), HB_SIZE (frame size), HB_ROW (a row for a probe),
HB_TYPE, HB_DRIVE, HB_DRIVE_KEY, HB_HOLD_RADIO (key sequences and presses into the real input path), HB_OUT_DIR,
HB_ALLOW_DIRTY (rule 23), HB_STRIP_ORDER_CHECK (walks the bar and asserts), HB_STRIP_SQUEEZE (drives the real refit).

HB_STORAGE_ROOT and HB_TRUST_SEED are the model the rest should follow: they do not replace a decision, they put a real
store at a path the harness can write and let the product decide. Q620 was closed on frames drawn that way.
