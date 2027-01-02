#!/bin/sh
# Every scene and every app, on every panel we claim, through the same rules.
#
# Two defects are why this file looks the way it does (audit Q42, Q43):
#  - it named four boards, so t-display-s3 and t-embed-cc1101 - both in the
#    profile list - were never rendered, and it named t-watch-s3, which has no
#    manifest and is not a supported board (D97). It now sweeps the five profiles
#    we claim plus the 240x240 size t-watch-s3 would have.
#  - it counted frames with a glob and printed "0 frames, 0 failed" when the
#    renderer had written nothing at all, which is a clean report for a run that
#    checked nothing. It now fails on zero frames, and it compares what the
#    renderer says it wrote against what this script expected, so a scene that
#    silently stops rendering is a failure rather than a smaller number.
#
# recovery and lock were outside the sweep entirely: two full-screen pages a
# booting device shows, rendered by hand and asserted by nothing.
# Both lists are derived. A hand-written board list drifted from the manifests (it
# carried t-watch-s3, which has no manifest, and missed safe-s3), and a hand-written
# app list is one registration away from skipping an app that nobody renders.
# A sweep reports on the binary in this directory, whatever its age. Run directly after a source
# change it read stale frames: a page whose row had moved was reported as 222 frames, 0 failed, and
# the pass was about code that was not in the tree. The make target depends on render; this script
# cannot assume it was called through make, so it refuses rather than reports on an old binary.
# The matcher is an instrument too: a rule that cannot tell a shortened label from a missing row turns
# every short panel into a false finding, so its own cases run before any frame is checked.
python3 check_layout.py --selftest || exit 1
# An empty file under our own component is a named error rather than a mystery: see check_empty.py. It runs before
# any frame is checked, because a shadowed header changes what the binary is.
python3 ../tests/check_empty.py || exit 1
# The fuel gauge's decode, before any frame: a board's I2C read cannot run here, but the bounds that stop a stub from
# closing the battery row can, and a row closed by a plausible number is the defect this check exists for.
python3 ../tests/check_gauge.py || exit 1

# a closed finding: the staleness test asks the build, not the clock. `make -q render` answers 0 only when the binary is
# newer than every source and header it is built from - headers included, which the old test never looked at.
# The old test compared every .c in the tree, so a correct change to a device-only file the host never compiles
# refused a sweep of frames it could not have changed, and the honest response to that refusal was to touch the
# binary. This one fails when it should: change a source the binary is built from and `make -q` answers 1.
# Q833: the guard asks about the binary this script RUNS, not about `render`. The sweep drives ./render-crypto when it
# exists, so `make -q render` could be satisfied while the binary that writes the frames was built before the change -
# 350 frames written by a binary with no HEAD code in it, and the sweep reported them as current. Fourth instance of the
# same shape tonight: something exists and is not looked for where it lives.
GUARD=render
[ -x ./render-crypto ] && GUARD=render-crypto
if ! make -q "$GUARD" 2>/dev/null; then
  # Q831: this sentence used to print an empty string where the binary belongs, so an operator was told that a file
  # with no name was out of date. Make already knows which prerequisite is newer than which target; ask it, and print
  # the pair with both times. When it cannot name one, refuse to print the sentence at all rather than print it with a
  # hole in it and a guess in place of the reason.
  pairs=$(make -d -q "$GUARD" 2>&1 | sed -n "s/.*rerequisite [\`']\([^']*\)' is newer than target [\`']\([^']*\)'.*/\1|\2/p")
  # A source or a header is the change an operator can act on, so that pair is preferred over an object make is only
  # rebuilding because something above it moved.
  pair=$(printf '%s\n' "$pairs" | grep -E '^[^|]*\.(c|h)\|' | head -1)
  [ -n "$pair" ] || pair=$(printf '%s\n' "$pairs" | head -1)
  newer=${pair%%|*}
  target=${pair#*|}
  if [ -n "$newer" ] && [ -n "$target" ] && [ "$newer" != "$target" ]; then
    echo "sweep: $GUARD ($(stat -c %y "$GUARD" 2>/dev/null | cut -d. -f1)) is out of date: $target ($(stat -c %y "$target" 2>/dev/null | cut -d. -f1)) is older than $newer ($(stat -c %y "$newer" 2>/dev/null | cut -d. -f1)) - run 'make $GUARD' first"
  else
    echo "sweep: make -q $GUARD says this tree is out of date and make -d named no pair; run 'make -d -q $GUARD' for the reason, then 'make $GUARD'"
  fi
  exit 1
fi

BOARDS=$(cd ../../components/qareen/boards/manifests && ls *.json 2>/dev/null | sed 's/\.json$//' | sort | tr '\n' ' ')
# Q473: ask whether the renderer answered at all before anything compares a scene. A renderer that could
# not start used to be reported as a renderer that lost its scenes - every required scene failed as "not in
# the renderer's table" and the real condition arrived 22 lines later, after the operator had been told the
# wrong cause. The exit status is the fact that separates "the table is missing a scene" from "there is no
# table", and it is the only place the two can be told apart.
# Q777: the sweep drives the binary that can verify, so the radio pages it measures are allowed rather than refused.
RENDER=./render
[ -x ./render-crypto ] && RENDER=./render-crypto
APPS_RAW=$("$RENDER" apps 2>/tmp/hb-sweep-apps.err); APPS_RC=$?
SCENES_RAW=$("$RENDER" scenes 2>/tmp/hb-sweep-scenes.err); SCENES_RC=$?
if [ "$APPS_RC" -ne 0 ] || [ "$SCENES_RC" -ne 0 ] || [ -z "$APPS_RAW" ] || [ -z "$SCENES_RAW" ]; then
  echo "FAIL: the renderer could not answer its own tables - "$RENDER" apps exited $APPS_RC, "$RENDER" scenes exited $SCENES_RC, so no scene can be compared"
  exit 1
fi
# Q300: the frames a board is expected to write come from the renderer's own tables, not from a constant in this
# script. A scene deleted from the table used to take its frame with it and leave "220 frames, 0 failed".
APPS=$(printf '%s ' $APPS_RAW)
MYNET_TOK=""   # A5: minted once per sweep, used by the populated mynet frame on every board
SCENES=$(printf '%s ' $SCENES_RAW)
# Q300: the table is what renders; this is what the product must render. The two are compared, so a scene cannot
# leave the tree by being deleted from the table - that is a deliberate act, and it shows up here in the same diff.
# A pinned count would be a number to bump to go green; a pinned list of names is a statement about the product.
REQUIRED_SCENES="00-intro-1 00-intro-2 00-intro-3 00-intro-4 00-intro-fail 01-launcher 07-settings-nostorage 02-wifi-lab 06-terminal-typed
03-defense-center 04-mission-center 04-mission-state 04-mission-counts 04-mission-record 04-mission-owner 04-mission-caveat 05-scope-denied 06-terminal 07-settings 08-capabilities
08-capabilities-absent 08-capabilities-gated 10-csi-motion 05-refuse-register 05-refuse-image
05-refuse-unverified 05-refuse-scope
state-13-ble-scan-stopping state-14-page-after-hidden-chrome state-16-crash-restarted state-16-crash-spent"
# Q780: the mission screen's first page draws one sentence in each trust state. These are the scenes that carry it,
# rendered twice below - once on the provisioned board and once with no key at all.
MISSION_SCENES="04-mission-center 04-mission-state 04-mission-counts 04-mission-record 04-mission-owner 04-mission-caveat"
for want in $REQUIRED_SCENES; do
  case " $SCENES " in
    *" $want "*) ;;
    *) echo "FAIL: scene $want is not in the renderer's table"; fail=$((fail+1)) ;;
  esac
done
[ -n "$BOARDS" ] || { echo "sweep: no board manifests found"; exit 1; }
EXTRA="recovery lock"

fail=0; n=0; utf8_skipped=0; short_total=0; rows_total=0; bar_total=0; nonapp_total=0
# Q828: the sweep writes where the run's gates read. HB_OUT_DIR is the directory the runner hands every gate, keyed by
# the tree; the sweep had its own variable and its own default, so a set could read an empty directory while the
# sweep wrote a full one somewhere else.
OUT=${HB_SWEEP_OUT:-${HB_OUT_DIR:-/tmp/hb-render}}
ROOT=$OUT   # the output root, kept before the board loop reassigns OUT: the frames live under ROOT
mkdir -p "$OUT"
FRAME_LIST="$ROOT/.checked-frames"
: > "$FRAME_LIST" || exit 1
rm -rf "$ROOT/probes"

# Q777/Q780: a page that takes the radio is allowed only on a device that checked its own image, so a check that renders
# such a page provisions the board it is measuring - that board's own manifest, through the binary that can verify. One
# place, because a check that provisions one board and renders another measures a mismatch: the Q266 and fitnote checks
# below inherited the last board's store and were refused on every board for that reason.
provision_board() { # provision_board <board> <root>; exports the fixture for the renders that follow
  rm -rf "$2"
  prov_env=$(python3 ../tools/manifest_fixture.py --root "$2" --target "$1" 2>/dev/null) || return 1
  export HB_STORAGE_ROOT="$2"
  export HB_IMAGE_BIN="$2/fixture-image.bin"
  export HB_FIXTURE_TRUST_PEM=$(printf '%s\n' "$prov_env" | sed -n 's/^HB_FIXTURE_TRUST_PEM=//p')
  export HB_FIXTURE_TRUST_FP=$(printf '%s\n' "$prov_env" | sed -n 's/^HB_FIXTURE_TRUST_FP=//p')
  export HB_FIXTURE_TRUST_ID=$(printf '%s\n' "$prov_env" | sed -n 's/^HB_FIXTURE_TRUST_ID=//p')
  return 0
}

frame() { # record the image counted by a standard or special-case check
  n=$((n+1))
  printf "%s\n" "${1#"$ROOT/"}" >> "$FRAME_LIST"
}

check() { # check <label> <layout> <ppm>
  frame "$3"
  if ! python3 check_layout.py --board "$BOARD_ID" "$2" "$3" > /tmp/chk.out 2>&1; then
    fail=$((fail+1)); echo "FAIL $1"; sed -n '1,4p' /tmp/chk.out
  fi
  # Q851: the containment rule's three numbers, summed across the frames rather than printed 350 times. A rule that
  # reports what it found without what it looked at is the number-with-no-denominator this tree keeps finding, and
  # a run that checked zero objects has to read as that rather than as a clean frame.
  c_o=$(sed -n 's/^C: \([0-9]*\) objects,.*/\1/p' /tmp/chk.out | tail -1)
  c_v=$(sed -n 's/^C: [0-9]* objects, \([0-9]*\) violations,.*/\1/p' /tmp/chk.out | tail -1)
  # The line grew a fourth number (the objects carrying a declared role), and this pattern was anchored to the end of
  # it - so the exceptions read 0 while the checker was applying 905. A parse that cannot see its number reports zero,
  # which is the number that looks like nothing to do.
  c_e=$(sed -n 's/^C: [0-9]* objects, [0-9]* violations, \([0-9]*\) exceptions.*/\1/p' /tmp/chk.out | tail -1)
  c_r=$(sed -n 's/^C: .*, \([0-9]*\) with a role.*/\1/p' /tmp/chk.out | tail -1)
  c_roles=$((c_roles + ${c_r:-0}))
  c_objects=$((c_objects + ${c_o:-0}))
  c_violations=$((c_violations + ${c_v:-0}))
  c_exceptions=$((c_exceptions + ${c_e:-0}))
}

# Q232: a manifest with no panel size cannot be rendered, and the harness used to answer such a board
# with a t-deck frame under its name. safe-s3 is that manifest today - width 0, height 0, no devices.
# It is skipped out loud, counted, and named in the pass line, because a board nobody rendered must not
# look like a board that passed.
skipped=""
c_objects=0; c_violations=0; c_exceptions=0; c_roles=0
for b in $BOARDS; do
  # One directory per board, kept after the loop ends: every checker that reads frames reads the set of
  # them, so a checker run after the sweep can no longer see only the board that happened to be last.
  BO=$OUT/$b
  mkdir -p "$BO"
  # Q777: the radio pages take the radio, and a radio effect on a device that cannot check its image is refused by design
  # (Q732) - so the sweep was reporting the refusal as "a strip check refused this board's bar" on every board. The board
  # is provisioned with its own manifest through the binary that can verify, the same way the bars gate and the owner gate
  # provision theirs, so what the sweep measures is a device that has checked itself.
  if [ -x ./render-crypto ] && ! provision_board "$b" "/tmp/hb-sweep-provisioned-$b"; then
    echo "FAIL $b: the fixture could not be planted, so no provisioned frame can be measured"; fail=$((fail+1)); continue
  fi
  man=../../components/qareen/boards/manifests/$b.json
  BOARD_ID=$b
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    echo "sweep: SKIP $b - its manifest declares no panel size, so there is no frame to render"
    skipped="$skipped $b"
    continue
  fi
  # The sweep drives render-crypto (Q777) and render-crypto verifies the image it booted, so it needs an image and a
  # manifest this device accepts. Nothing provisioned one, so every gated scene answered "refused: this device could
  # not check the image it booted" and 11 of 30 frames failed locally on a tree CI calls green. The fixture is the one
  # the applayer case uses (host/tools/manifest_fixture.py), minted per board because a manifest names one board and the
  # eval refuses one issued for another - the mistake that cost an hour on the app layer. The unprovisioned pass below
  # unsets these again, so the two states stay two states.
  if [ "$RENDER" = ./render-crypto ]; then
    FX=/tmp/hb-sweep-fixture-$b
    rm -rf "$FX"
    if ! python3 ../../host/tools/manifest_fixture.py --root "$FX" --target "$b" >"$FX.plan" 2>&1; then
      echo "FAIL $b: the image fixture could not be minted"; head -3 "$FX.plan" | sed 's/^/  /'
      fail=$((fail+1)); continue
    fi
    eval "$(sed -n 's/^\(HB_[A-Z_]*\)=\(.*\)$/export \1="\2"/p' "$FX.plan")"
  fi
  # Q265 closed: the shed order is a policy, and no frame reaches its last steps - every board's bar is wide enough
  # to stop at the storage tag. So it is asserted where it can be reached: the bar walked narrower than any
  # board makes it, with the one property the order exists to keep - the bluetooth glyph never survives while
  # the wifi glyph is gone. This runs before the frames are cleaned, so it cannot disturb the count below.
  # Q291: the shed order has to be measured on a page that carries a note, or the note's effect on it is only
  # exercised when someone sets a variable by hand. The note is a fixture here for the same reason it is a
  # fixture below: with the body condition narrowed (Q286 closed) no page in the tree loses anything, so the only honest
  # way to put a note in front of the shed loop is to ask for one.
  strip_out=/tmp/hb-strip-$b.out
  if ! HB_BOARD=$b HB_FAKE_APS=1 HB_STRIP_ORDER_CHECK=1 HB_FIT_FORCE="BAR 12PX" HB_OUT_DIR="$BO" "$RENDER" 03-defense-center >"$strip_out" 2>/tmp/hb-strip-$b.err; then
    head -2 /tmp/hb-strip-$b.err | sed 's/^/  /'
    echo "FAIL $b: a strip check refused this board's bar"
    fail=$((fail+1))
  fi
  # a closed finding: the owner mark's state is reported by the same run, and a line that is absent is a check that did not
  # run. The sweep used to discard this run's stdout, so a check that never executed would have counted as a pass.
  if ! grep -q "^strip owner: " "$strip_out"; then
    echo "FAIL $b: the strip owner check said nothing - it did not run"
    fail=$((fail+1))
  fi
  rm -f "$BO"/*.layout "$BO"/*.ppm "$BO"/frames.txt
  before=$n
  # One scene's failure is one row, not the end of the board. This aborted the whole board on the renderer's non-zero
  # exit, so a single scene that failed its own rule took every other frame's readings with it - the same shape as a
  # check that hides the checks after it. The renderer's own line names which scene failed; the frames that were
  # written are still checked below, and the scene that wrote none is caught by the loop under this.
  HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR="$BO" "$RENDER" >"$BO/render.out" 2>&1
  render_rc=$?
  if [ "$render_rc" -ne 0 ]; then
    # The failing case's own words belong in the report. This was >/dev/null, so a scene that failed said so only as an
    # exit code and the next reader had to guess between the candidates - the same defect as a gate that passes on a
    # stale build, one layer down.
    echo "FAIL $b: render exited $render_rc; the renderer's own lines for it:"
    grep -E "^(render:|scene |FAIL )" "$BO/render.out" | sed 's/^/    /' | head -12
    echo "FAIL $b: the scenes that wrote a frame are still read"
    fail=$((fail+1))
  fi
  for s in $SCENES; do
    if [ ! -e ""$BO"/$s.layout" ]; then
      echo "FAIL $b: scene $s wrote no frame"; fail=$((fail+1))
    fi
  done
  # Q852: the notice state. `settingscall ap` presses the settings page's access-point switch through the page's own
  # callback; on a device that has not checked its image the gate refuses, and the page draws its notice band. That
  # frame is written as 07-settings-refused and it was in NO sweep: the notice has been unchecked on every board since
  # the band landed, and when C1 first read it the band was 2 px outside the space it belongs to. It is rendered and
  # checked here like any other frame, in a store of its own with no fixture, because a provisioned device would allow
  # the press and draw no notice at all.
  NB="$BO/notice"
  rm -rf "$NB"; mkdir -p "$NB/store"
  if ! env -u HB_IMAGE_BIN -u HB_FIXTURE_TRUST_PEM -u HB_FIXTURE_TRUST_FP -u HB_FIXTURE_TRUST_ID -u HB_TRUST_STATE \
       HB_BOARD=$b HB_FAKE_APS=1 HB_STORAGE_ROOT="$NB/store" HB_OUT_DIR="$BO" \
       "$RENDER" settingscall ap >"$BO/07-settings-refused.render.out" 2>&1; then
    echo "FAIL $b: settingscall ap exited non-zero - the notice state was not rendered"; fail=$((fail+1))
  fi
  if [ ! -e "$BO/07-settings-refused.layout" ]; then
    echo "FAIL $b: the notice state wrote no frame"; fail=$((fail+1))
  else
    # The frame is in this board's directory, so the loop below checks it with every other frame - and it belongs in
    # the list of frames the renderer wrote, because that list is what the board's count is compared against. Adding it
    # there and checking it here too would count one frame twice, which is how this line first read 59 against 58.
    grep -qx "07-settings-refused" "$BO"/frames.txt 2>/dev/null || echo "07-settings-refused" >> "$BO"/frames.txt
  fi
  # Q780: the mission first page is the page a person opens to see whether their device checked itself, and it draws one
  # sentence in each trust state - the unprovisioned one, or the key the device trusts. The board above was provisioned,
  # so these scenes are rendered a second time with no key at all, into a store of their own, and each frame asserts the
  # row its own state draws and that the other state's row is not on it. Neither state stands in for the other, and the
  # sweep no longer measures a provisioned device against an unprovisioned expectation.
  UB="$OUT/$b-unprovisioned"
  rm -rf "$UB"; mkdir -p "$UB/store"
  n_before_ub=$n
  for s in $MISSION_SCENES; do
    if ! HB_STORAGE_ROOT="$UB/store" HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR="$UB" \
         env -u HB_IMAGE_BIN -u HB_FIXTURE_TRUST_PEM -u HB_FIXTURE_TRUST_FP -u HB_FIXTURE_TRUST_ID -u HB_TRUST_STATE \
         "$RENDER" "$s" >"$UB/$s.render.out" 2>&1; then
      echo "FAIL $b $s (no key): render exited non-zero; its own lines:"
      grep -E "^(render:|scene |FAIL )" "$UB/$s.render.out" | sed 's/^/    /' | head -8
      fail=$((fail+1)); continue
    fi
    if [ ! -e "$UB/$s.layout" ]; then
      echo "FAIL $b $s (no key): wrote no frame"; fail=$((fail+1)); continue
    fi
    check "$b $s (no key)" "$UB/$s.layout" "$UB/$s.ppm"
  done
  # The no-key frames are checked here but they are not the frames the renderer listed in this board's frames.txt, which
  # counts one render pass. The comparison below subtracts them so the two populations stay separate rather than the
  # sweep reporting a board that wrote 56 frames and "checked 62".
  ub_checked=$((n - n_before_ub))
  # This regression needs the framebuffer, not the renderer's description of its widgets.
  if ! python3 check_strip.py "$BO"/01-launcher.ppm; then
    echo "FAIL $b: launcher status strip pixels"
    fail=$((fail+1))
  fi
  # Legibility is read from the glass: face size, ink against its own background, and cut strings.
  for t in 01-launcher; do
    [ -e "$BO/$t.layout" ] || continue
    if ! python3 check_text.py --board "$b" "$BO/$t.layout"; then
      echo "FAIL $b: $t text legibility"
      fail=$((fail+1))
    fi
  done
  if ! python3 check_cards.py "$BO"/01-launcher.layout; then
    echo "FAIL $b: launcher card boxes overlap"
    fail=$((fail+1))
  fi
  for f in "$BO"/*.layout; do
    [ -e "$f" ] || continue
    check "$b $(basename "$f" .layout)" "$f" "${f%.layout}.ppm"
  done
  for a in $APPS; do
    # A refused frame writes nothing, and this loop counted the frames that exist: four frames refused by
    # the status bar's overlap check left the sweep reporting "211 frames, 0 failed", because the expected
    # count is the frames on disk and a frame that was never written is not on disk. The renderer's exit
    # status is the only thing that says a frame was refused, so it is checked.
    HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR="$BO" "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: render exited non-zero"; fail=$((fail+1)); }
    # Q300: the exit status covers a frame that was refused; it cannot see one that was never asked for.
    if [ ! -e ""$BO"/app-$a.layout" ]; then
      echo "FAIL $b app $a: wrote no frame"; fail=$((fail+1))
    fi
    # Q881: the four defence pages also get a frame with something in it. HB_CAPTURE makes the host HAL deliver a
    # synthetic capture through the app's own callback, so the page draws the detector's inventory and its rules; the
    # empty frames above stay, because an empty airspace is a state the page must also get right. A populated frame
    # that comes back empty is a failure, not a picture: the words below are the page's own, read from the frame.
    case "$a" in
      mynet)
        # A5: the joined state, with a fixture answering every address on one port, so the page draws its device rows
        # and the count that says how many answered. The DEGRADED frame above stays: not being joined is a state the
        # page must also get right, and it is the one the launcher reaches on a device that has never joined.
        #
        # The gate is not weakened for this frame. A probe is an effect that acts on a host, so it needs a scope that
        # covers the target, and the harness mints one the device's own verifier accepts: hb-token-mint writes a token
        # whose CIDR is 192.0.2.0/24, minted as a session cap because the harness has no trusted clock and an expiry
        # cannot be checked without one, so the fixture joins that network and the address the page sweeps is inside the
        # authority it was given. A fixture that joined any other network would draw a refused page - correctly.
        if [ -z "$MYNET_TOK" ]; then
          MYNET_TOK=$(mktemp)
          ../tests/hb-token-mint ../tests/fixtures/test-only-manifest-signing.key.pem "$MYNET_TOK" 40000 60 3600 >/dev/null 2>&1 \
            || { echo "FAIL: cannot mint the probe token, so the populated mynet frame would draw a refusal"; fail=$((fail+1)); MYNET_TOK=/nonexistent; }
        fi
        HB_BOARD=$b HB_FAKE_APS=1 HB_FAKE_JOINED=192.0.2.37 HB_FAKE_NET=open HB_CAPTURE=mynet \
          HB_SCOPE_TOKEN="$MYNET_TOK" HB_OUT_DIR="$BO" ./render-crypto app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the populated frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-full.layout" ]; then
          echo "FAIL $b app $a: the populated frame was not written"
          fail=$((fail+1))
        elif ! python3 check_populated.py "$a" "$BO/app-$a-full.layout"; then
          echo "FAIL $b app $a: the populated frame is not populated"
          fail=$((fail+1))
        fi
        ;;
      tracker)
        # A6: the alerting state, from the fixture's own advertisements. The harness has no clock that runs for thirty
        # minutes, so the app seeds the history the heuristic would have received under hb_hal_simulated() and the
        # frame carries the SIM tag like every other fixture frame. The empty frame above stays: "nothing broadcasting
        # a tracker signature" is a state the page must also get right.
        HB_BOARD=$b HB_FAKE_BLE=tracker HB_FAKE_TRACKER=alert HB_CAPTURE=tracker HB_OUT_DIR="$BO" "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the populated frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-full.layout" ]; then
          echo "FAIL $b app $a: the populated frame was not written"
          fail=$((fail+1))
        elif ! python3 check_populated.py "$a" "$BO/app-$a-full.layout"; then
          echo "FAIL $b app $a: the populated frame is not populated"
          fail=$((fail+1))
        fi
        # A6: the other two states the page can reach. Once: a signature heard a single time, which must draw a row
        # and no alert. Refused: the scan that could not run, which must say so rather than draw an empty airspace.
        for st in once refused; do
          HB_BOARD=$b HB_FAKE_BLE=$st HB_FAKE_TRACKER=$st HB_FRAME_SUFFIX=$st HB_OUT_DIR="$BO" "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the $st frame exited non-zero"; fail=$((fail+1)); }
          if [ ! -e "$BO/app-$a-$st.layout" ]; then
            echo "FAIL $b app $a: the $st frame was not written"
            fail=$((fail+1))
          elif ! python3 check_populated.py "$a-$st" "$BO/app-$a-$st.layout"; then
            echo "FAIL $b app $a: the $st frame does not say what that state must say"
            fail=$((fail+1))
          fi
        done
        ;;
      surv)
        # A7: the camera signatures, through the app's own callback. The empty frame above stays: a room with no
        # camera signature in range is a state the page must also get right.
        HB_BOARD=$b HB_FAKE_APS=1 HB_CAPTURE=surv HB_OUT_DIR="$BO" "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the populated frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-full.layout" ]; then
          echo "FAIL $b app $a: the populated frame was not written"
          fail=$((fail+1))
        elif ! python3 check_populated.py "$a" "$BO/app-$a-full.layout"; then
          echo "FAIL $b app $a: the populated frame is not populated"
          fail=$((fail+1))
        fi
        # A7: the refused state. The same shape as the BLE pair: an unprovisioned store, so the radio acquire is
        # refused because the image cannot be checked, and the page draws the refusal rather than an empty room.
        denied="$ROOT/probes/$b/surv-refused"
        mkdir -p "$denied/store" || exit 1
        env -u HB_TRUST_STATE -u HB_TRUST_SEED HB_STORAGE_ROOT="$denied/store" HB_BOARD=$b HB_FAKE_APS=1 \
            HB_OUT_DIR="$BO" HB_FRAME_SUFFIX=refused "$RENDER" app "$a" >"$denied/renderer.log" 2>&1 \
            || { echo "FAIL $b app $a: the refused frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-refused.layout" ]; then
          echo "FAIL $b app $a: the refused frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a-refused" "$BO/app-$a-refused.layout"; then
          echo "FAIL $b app $a: the refused frame does not say what that state must say"; fail=$((fail+1))
        fi
        # A7: the watching state, which is the page's third reading of a sweep it did make: frames heard and none of
        # them a camera signature. The empty frame above heard nothing at all, and the populated one heard signatures,
        # so this is the state between them and the only one with no frame until now.
        HB_BOARD=$b HB_FAKE_APS=1 HB_CAPTURE=surv-plain HB_FRAME_SUFFIX=watching HB_OUT_DIR="$BO" \
            "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the watching frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-watching.layout" ]; then
          echo "FAIL $b app $a: the watching frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a-watching" "$BO/app-$a-watching.layout"; then
          echo "FAIL $b app $a: the watching frame does not say what that state must say"; fail=$((fail+1))
        fi
        ;;
      drone)
        # A8: a drone that named itself, and the same drone with its pack cut off inside a message. Both are states the
        # page must draw: a decoded row with the ID, the operator flag and a distance marked as an estimate, and a row
        # that says the advert was seen and what it said did not arrive - the survey's broken case, drawn rather than
        # dropped. The empty frame above stays: a sweep that heard no Remote ID is a state too, and it is the one that
        # must not read as "no drone".
        HB_BOARD=$b HB_FAKE_APS=1 HB_CAPTURE=drone HB_FRAME_SUFFIX=full HB_OUT_DIR="$BO" \
            "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the populated frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-full.layout" ]; then
          echo "FAIL $b app $a: the populated frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a" "$BO/app-$a-full.layout"; then
          echo "FAIL $b app $a: the populated frame is not populated"; fail=$((fail+1))
        fi
        HB_BOARD=$b HB_FAKE_APS=1 HB_CAPTURE=drone-partial HB_FRAME_SUFFIX=incomplete HB_OUT_DIR="$BO" \
            "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the incomplete frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-incomplete.layout" ]; then
          echo "FAIL $b app $a: the incomplete frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a-incomplete" "$BO/app-$a-incomplete.layout"; then
          echo "FAIL $b app $a: the incomplete frame does not say what that state must say"; fail=$((fail+1))
        fi
        ;;
      spam)
        # A9: the flood, and the same flood through a radio that was shared and listened for 8 of the 20 s. The second is
        # the case the page exists for: the same 12 a second, seen through a window that makes it look like 4.8, and a
        # page that divided by the window instead of the time it listened would draw a quiet room through a flood.
        HB_BOARD=$b HB_FAKE_BLE=spam HB_OUT_DIR="$BO" HB_FRAME_SUFFIX=flood \
            "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the flood frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-flood.layout" ]; then
          echo "FAIL $b app $a: the flood frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a-flood" "$BO/app-$a-flood.layout"; then
          echo "FAIL $b app $a: the flood frame does not say what that state must say"; fail=$((fail+1))
        fi
        HB_BOARD=$b HB_FAKE_BLE=spam-degraded HB_OUT_DIR="$BO" HB_FRAME_SUFFIX=degraded \
            "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the degraded frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-degraded.layout" ]; then
          echo "FAIL $b app $a: the degraded frame was not written"; fail=$((fail+1))
        elif ! python3 check_populated.py "$a-degraded" "$BO/app-$a-degraded.layout"; then
          echo "FAIL $b app $a: the degraded frame does not say what that state must say"; fail=$((fail+1))
        fi
        ;;
      neighbour|deauth|rogueap|storm)
        HB_BOARD=$b HB_FAKE_APS=1 HB_CAPTURE="$a" HB_OUT_DIR="$BO" "$RENDER" app "$a" >/dev/null 2>&1 || { echo "FAIL $b app $a: the populated frame exited non-zero"; fail=$((fail+1)); }
        if [ ! -e "$BO/app-$a-full.layout" ]; then
          echo "FAIL $b app $a: the populated frame was not written"
          fail=$((fail+1))
        elif ! python3 check_populated.py "$a" "$BO/app-$a-full.layout"; then
          echo "FAIL $b app $a: the populated frame is not populated"
          fail=$((fail+1))
        fi
        ;;
    esac
    # An app may render more than its opening surface - the Wi-Fi list lives behind the Results row - so
    # every frame the app wrote is checked, not only the one named after it.
    for f in "$BO"/app-$a*.layout; do
      [ -e "$f" ] || continue
      check "$b $(basename "$f" .layout)" "$f" "${f%.layout}.ppm"
    done
    if [ "$a" = wifi ] && ! python3 check_text.py --board "$b" "$BO"/app-wifi-results.layout; then
      echo "FAIL $b: app-wifi-results text legibility"; fail=$((fail+1))
    fi
  done
  for x in $EXTRA; do
    HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR="$BO" "$RENDER" "$x" >/dev/null 2>&1 || { echo "FAIL $b $x: render exited non-zero"; fail=$((fail+1)); }
    for f in "$BO"/$x*.layout; do
      [ -e "$f" ] || continue
      check "$b $(basename "$f" .layout)" "$f" "${f%.layout}.ppm"
    done
  done
  # The bar itself, on every frame this board just wrote. A container with more than two rows below its box must
  # draw one, and a container that fits must not: nothing else in this sweep looks at the scrollbar, so eleven
  # frames across five panels scrolled with no sign that they did and every check here passed them. It is a
  # separate pass because it reads pixels and LVGL's own extents together, and the frames are still on disk here.
  # Q597: the frame record already says how much of each page sits below its own fold. This reads that number for
  # every frame this board just wrote - the frames on disk here are one board's, which is the reason it runs inside
  # the loop and not after it: a check that runs once, outside the loop, sees only the last board rendered.
  if ! hc=$(QAREEN_ROOT=../.. HB_FRAMES="$BO" python3 ../tests/check_hidden_content.py 2>&1); then
    fail=$((fail+1)); echo "FAIL $b: hidden content"; printf '%s\n' "$hc" | sed 's/^/  /'
  fi
  if ! python3 check_scrollbar.py "$BO" > /tmp/hb-sb.out 2>&1; then
    fail=$((fail+1)); echo "FAIL $b: the scrollbar check"; sed -n '1,4p' /tmp/hb-sb.out
  fi
  # Q314: the PIN is set from the glass. The harness presses the Settings row's own button and enters
  # four digits twice through the pad's own key path; the flow reports what it found, and a missing
  # button or a row that does not change is a failure here rather than a frame that looks fine.
  if ! lout=$(HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR="$BO" "$RENDER" lockset 2>&1); then
    printf '%s\n' "$lout" | head -3
    echo "FAIL $b lockset: render exited non-zero"; fail=$((fail+1))
  else
    for want in 'button=found' 'entry=SET PIN' 'row=PIN set' 'pin=set'; do
      case "$lout" in
        *"$want"*) ;;
        *) echo "FAIL $b lockset: the flow did not report '$want'"; fail=$((fail+1)) ;;
      esac
    done
    for f in "$BO"/lockset-*.layout; do
      [ -e "$f" ] || continue
      check "$b $(basename "$f" .layout)" "$f" "${f%.layout}.ppm"
    done
  fi

  # Q284 closed: the body's shortfall had no reader. It is in the record and, when it is not zero, in the page's note;
  # this holds the two together for every frame this board just wrote - scenes, apps and the extra screens.
  if cs=$(python3 check_short.py "$b" "$BO"); then
    echo "$cs"
    k=$(printf '%s\n' "$cs" | sed -n 's/.*: [0-9][0-9]* frames, \([0-9][0-9]*\) short.*/\1/p')
    short_total=$((short_total + ${k:-0}))
  else
    printf '%s\n' "$cs" | head -4
    echo "FAIL $b: the body's shortfall is not in the record, or the page does not say it"; fail=$((fail+1))
  fi
  # Item 8: the panel's capacity in rows against the rows the body drew. Every page used to be judged against a
  # typed three, on every panel, with the shortfall the only thing that said a 135 px panel holds two. Both numbers
  # are measurements in the record now, and this is the comparison that reads them.
  if rr=$(python3 check_rows.py "$b" "$BO"); then
    echo "$rr"
    k=$(printf '%s\n' "$rr" | sed -n 's/.*: [0-9][0-9]* frames, \([0-9][0-9]*\) with a body.*/\1/p')
    rows_total=$((rows_total + ${k:-0}))
  else
    printf '%s\n' "$rr" | head -4
    echo "FAIL $b: a page drew more rows than its panel holds, or the record has no rows field"; fail=$((fail+1))
  fi
  # Item 10: the action bar's cells, in their order. The assertion about Back lands with the placement change; what
  # this holds now is that the bar can be read at all, because until it could, "Back is the last cell" was a claim
  # nothing in the tree could check.
  if cb=$(python3 check_bar.py "$b" "$BO"); then
    echo "$cb"
    k=$(printf '%s\n' "$cb" | sed -n 's/.*: [0-9][0-9]* frames, [0-9][0-9]* with an action bar, \([0-9][0-9]*\) cells.*/\1/p')
    bar_total=$((bar_total + ${k:-0}))
  else
    printf '%s\n' "$cb" | head -4
    echo "FAIL $b: the record has no usable bar field"; fail=$((fail+1))
  fi
  # A string that runs past its box in a container nothing can scroll is a sentence no one can finish: check_string_fit
  # cannot see it, because the string fits its label and it is the container that clips it.
  if cc=$(python3 check_clip.py "$b" "$BO"); then
    echo "$cc"
  else
    printf '%s\n' "$cc" | head -4
    echo "FAIL $b: the clipping check"; fail=$((fail+1))
  fi
  # Item 10: one on-glass back control on every application page, in the same place on that board.
  if ck=$(python3 check_back.py "$b" "$BO"); then
    echo "$ck"
    k=$(printf '%s\n' "$ck" | sed -n 's/.*: [0-9][0-9]* app frames with one back control at .*, \([0-9][0-9]*\) non-app frames.*/\1/p')
    nonapp_total=$((nonapp_total + ${k:-0}))
  else
    printf '%s\n' "$ck" | head -4
    echo "FAIL $b: a page has no back control, more than one, or the control moves between places"; fail=$((fail+1))
  fi
  # Q302 closed: a figure with no source draws as --, a figure from the board profile is marked ~, and a measured one is
# neither. The monitor page printed the number whatever the source was, so "nothing was read" and "the profile says
# so" were the same digits as a measurement. HB_SYS_SRC is the harness knob that produces the two states; this holds
# all three to the frames, on every board, through the same hb_stat_fmt the page draws with.
python3 check_q302.py --selftest || fail=$((fail+1))
rm -rf /tmp/hb-q302; mkdir -p /tmp/hb-q302
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  ok=1
  HB_BOARD=$b HB_SYS_SRC=unavailable HB_OUT_DIR=/tmp/hb-q302/u-$b "$RENDER" app monitor >/dev/null 2>&1 || ok=0
  HB_BOARD=$b HB_SYS_SRC=declared    HB_OUT_DIR=/tmp/hb-q302/d-$b "$RENDER" app monitor >/dev/null 2>&1 || ok=0
  HB_BOARD=$b                        HB_OUT_DIR=/tmp/hb-q302/m-$b "$RENDER" app monitor >/dev/null 2>&1 || ok=0
  if [ "$ok" -ne 1 ]; then
    echo "FAIL $b: Q302 closed a monitor frame was refused"; fail=$((fail+1)); continue
  fi
  python3 check_q302.py "$b" || fail=$((fail+1))
done

# Q286 closed: how far each page scrolls. It used to be drawn on the glass as "CUT nPX", where it was false for
  # eight of the nine pages it appeared on: a page that scrolls has lost nothing, the row is reachable. It is a
  # number here instead, per page and per board, so it stays visible and can be reduced.
  sc=""
  for f in "$BO"/*.layout; do
    [ -e "$f" ] || continue
    v=$(sed -n 's/.*"scroll":\([0-9][0-9]*\).*/\1/p' "$f" | head -1)
    if [ -n "$v" ] && [ "$v" -gt 0 ]; then sc="$sc $(basename "$f" .layout)=$v"; fi
  done
  echo "scroll $b:$sc"
  # Q294: "fixture" is a fact the record carries, and a fact nothing reads is a fact that can rot. The natural
  # app wifi frame is a harness frame and shows its tag; the fixture frame below is the same fact with the tag
  # displaced or not. Both are asserted here, so the field has a reader that would notice if it stopped being set.
  if [ -e "$BO"/app-wifi.layout ]; then
    fx=$(sed -n 's/.*"fixture":\(true\|false\).*/\1/p' "$BO"/app-wifi.layout | head -1)
    fxt=$(sed -n 's/.*"fixture_tag":\(true\|false\).*/\1/p' "$BO"/app-wifi.layout | head -1)
    if [ "$fx" != "true" ] || [ "$fxt" != "true" ]; then
      echo "FAIL $b: app wifi is a harness frame with its tag shown, the record says fixture=$fx tag=$fxt"
      fail=$((fail+1))
    fi
  fi
  # What the renderer says it wrote for this board, against what was checked here.
  wb=$(wc -l < "$BO"/frames.txt 2>/dev/null || echo 0)
  cb=$((n - before - ub_checked))
  if [ "$wb" -ne "$cb" ]; then
    echo "FAIL $b: the renderer wrote $wb frames, this script checked $cb"; fail=$((fail+1))
  fi
  for want in recovery-verified recovery-absent recovery-refused lock lock-unlocked; do
    grep -qx "$want" "$BO"/frames.txt 2>/dev/null || {
      echo "FAIL $b: $want was not rendered"; fail=$((fail+1)); }
  done
done

# Q303 closed: a page that draws a fraction of a list has to say so, and a page that draws all of it has to say
# nothing. Q305 review added the case a flat fixture could not see: three entries at the top, one of them a
# folder of twenty, so the page's own listing has nothing to say and the nested one has plenty - and the
# nested row must not take the top of the page. Three frames per board, all from the tree, all asserted.
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  probe="$ROOT/probes/$b/files"
  mkdir -p "$probe" "$probe/many" "$probe/few" "$probe/nest" || exit 1
  # Give this board its own image and store rather than inheriting the last board's fixture.
  if [ "$RENDER" = ./render-crypto ] && ! provision_board "$b" "$probe/store"; then
    echo "FAIL $b files: the fixture could not be planted"; fail=$((fail+1)); continue
  fi
  for variant in many few nest; do frame "$probe/$variant/app-files.ppm"; done
  ok=1
  HB_BOARD=$b HB_OUT_DIR="$probe/many" "$RENDER" app files >/dev/null 2>&1 || ok=0
  HB_BOARD=$b HB_FILES_FEW=1 HB_OUT_DIR="$probe/few" "$RENDER" app files >/dev/null 2>&1 || ok=0
  HB_BOARD=$b HB_FILES_NEST=1 HB_OUT_DIR="$probe/nest" "$RENDER" app files >/dev/null 2>&1 || ok=0
  if [ "$ok" = 0 ]; then
    echo "FAIL $b: Q303 closed a files frame was refused"; fail=$((fail+1))
  elif ! python3 check_more.py "$b" "$probe/many/app-files.layout" \
       "$probe/few/app-files.layout" "$probe/nest/app-files.layout"; then
    fail=$((fail+1))
  fi
done

# A name the page cannot shorten is not the end of the listing (check_utf8names.py). The fixture puts a long
# Arabic name second with three entries created behind it: the label must be cut on a character boundary, the
# three entries must still be on the frame, and both configs must select the UTF-8 API encoding.
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  probe="$ROOT/probes/$b/utf8"
  mkdir -p "$probe" || exit 1
  # Give this board its own image and store rather than inheriting the last board's fixture.
  if [ "$RENDER" = ./render-crypto ] && ! provision_board "$b" "$probe/store"; then
    echo "FAIL $b utf8: the fixture could not be planted"; fail=$((fail+1)); continue
  fi
  frame "$probe/app-files.ppm"
  HB_BOARD=$b HB_FILES_UTF8=1 HB_OUT_DIR="$probe" "$RENDER" app files > "$probe/$b.log" 2>&1; urc=$?
  # No ui line at all: the row for a name the face cannot draw shows the entry's type and number, so the face
  # is never asked to draw a character it does not carry. Before that row existed this frame logged the
  # codepoint and the renderer refused it, which is the red this block was written on.
  uilog=$(grep -c '^log .* ui:' "$probe/$b.log" 2>/dev/null || true)
  if [ "$urc" = 0 ] && [ "$uilog" = 0 ]; then
    # Exit 3 is the checker saying it did not run - a config file it needs is not in this tree - and a skip is
    # counted as a skip, named in the pass line, rather than as a board that failed for a file no code can add.
    python3 check_utf8names.py "$b" "$probe/app-files.layout"
    urc2=$?
    if [ "$urc2" = 3 ]; then
      utf8_skipped=$((utf8_skipped+1))
    elif [ "$urc2" != 0 ]; then
      fail=$((fail+1))
    fi
  else
    echo "FAIL $b: the UTF-8 files frame exited $urc with $uilog ui line(s) - it should draw without asking the face for a glyph it lacks"
    fail=$((fail+1))
  fi
done

# Q266 closed: the SIM tag is the harness's mark, and a device never draws it. The knob that takes it off existed and
# nothing turned it, so the bar a device actually shows had no frame on any board. Both states are rendered here,
# and the record says which one the board drew: fixture_tag is true where the tag survived the note and false
# where the note displaced it, and the device-state frame must have neither the text nor the claim.
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  probe="$ROOT/probes/$b/strip"
  mkdir -p "$probe" || exit 1
  frame "$probe/03-defense-center.ppm"
  if [ -x ./render-crypto ] && ! provision_board "$b" "/tmp/hb-q266-prov-$b"; then
    echo "FAIL $b: Q266 closed the fixture could not be planted"; fail=$((fail+1)); continue
  fi
  if ! HB_BOARD=$b HB_STRIP_NO_SIM=1 HB_OUT_DIR="$probe" "$RENDER" 03-defense-center >/dev/null 2>&1; then
    echo "FAIL $b: Q266 closed the device-state bar frame was refused"; fail=$((fail+1)); continue
  fi
  python3 - "$b" "$probe" <<'Q266 closed' || fail=$((fail+1))
import json, sys
b = sys.argv[1]
d = json.load(open(sys.argv[2] + "/03-defense-center.layout"))
bad = []
if any((t.get("t") or "") == "SIM" for t in d.get("texts") or []):
    bad.append("the device-state bar still draws the SIM tag")
if d.get("fixture_tag"):
    bad.append("the record claims the tag is shown on a bar that carries none")
for x in bad:
    print("FAIL %s: Q266 closed %s" % (b, x))
sys.exit(1 if bad else 0)
Q266 closed
done

# Q299 closed: the key/value row splits itself by measurement. The value used to take 36% of the row whatever it had to
# say, so the longest storage state - the one only the formatted state produces - took five lines in a 42 px box
# on the 170 px panels. This renders that state on every board and holds the value to at most two lines.
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  probe="$ROOT/probes/$b/storage"
  mkdir -p "$probe" || exit 1
  # Give this board its own image and store rather than inheriting the last board's fixture.
  if [ "$RENDER" = ./render-crypto ] && ! provision_board "$b" "$probe/store"; then
    echo "FAIL $b storage: the fixture could not be planted"; fail=$((fail+1)); continue
  fi
  frame "$probe/07-settings.ppm"
  if ! HB_BOARD=$b HB_STORAGE_STATE=formatted HB_OUT_DIR="$probe" "$RENDER" 07-settings >/dev/null 2>&1; then
    echo "FAIL $b: Q299 closed the formatted-storage settings frame was refused"; fail=$((fail+1)); continue
  fi
  python3 - "$b" "$probe" <<'Q299 closed' || fail=$((fail+1))
import json, sys
b = sys.argv[1]
d = json.load(open(sys.argv[2] + "/07-settings.layout"))
ts = d.get("texts") or []
val = None
for i, t in enumerate(ts):
    if t.get("t") == "Storage" and i + 1 < len(ts):
        val = ts[i + 1]
if val is None:
    print("FAIL %s: Q299 closed the settings page has no Storage row" % b)
    sys.exit(1)
lh = val.get("lh") or 1
lines = round((val["y2"] - val["y1"] + 1) / lh, 2)
if lines > 2:
    print("FAIL %s: Q299 closed the storage state takes %s lines (%d px wide) - the value was given 36%% of the row"
          % (b, lines, val["x2"] - val["x1"] + 1))
    sys.exit(1)
Q299 closed
done

# Q286 closed: the note that says a page did not fit is a state no page in the tree reaches today, so it is rendered
# as a fixture - from the tree, by this script, on every board - and the frame record plus T8 hold it to the
# glass. HB_FIT_FORCE is the same knob the harness has for the refusal page: a frame from this proves the state
# draws and fits, and says nothing about how often a person sees it.
for b in $BOARDS; do
  man=../../components/qareen/boards/manifests/$b.json
  BOARD_ID=$b
  if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
    continue
  fi
  probe="$ROOT/probes/$b/fitnote"
  mkdir -p "$probe" || exit 1
  # Q291: app wifi carries no note of its own on any board (scroll 0, no bar, no label cut, no lost source), so
  # the forced note is the only note on the frame. On app mission the old fixture proved nothing about the
  # forcing path: the page carried a note without the knob.
  if [ -x ./render-crypto ] && ! provision_board "$b" "/tmp/hb-fitnote-prov-$b"; then
    echo "FAIL $b fitnote: the fixture could not be planted"; fail=$((fail+1)); continue
  fi
  if ! HB_OUT_DIR="$probe" HB_BOARD=$b HB_FIT_FORCE="BAR 12PX" "$RENDER" app wifi >/dev/null 2>&1; then
    echo "FAIL $b fitnote: render exited non-zero"; fail=$((fail+1)); continue
  fi
  if [ ! -e "$probe/app-wifi.layout" ]; then
    echo "FAIL $b fitnote: the fixture wrote no frame"; fail=$((fail+1)); continue
  fi
  frame "$probe/app-wifi.ppm"
  if ! python3 check_layout.py --board "$b" "$probe/app-wifi.layout" "$probe/app-wifi.ppm" > /tmp/chk.out 2>&1; then
    fail=$((fail+1)); echo "FAIL $b fitnote"; sed -n '1,4p' /tmp/chk.out
  fi
  if ! grep -qE '"note":"[^"]' "$probe/app-wifi.layout"; then
    fail=$((fail+1)); echo "FAIL $b fitnote: the record does not carry the note it forced"
  fi
  # Q294: the forced frame is a harness frame too, and the record has to say so - with the tag shown or
  # displaced, the fact that it is a fixture frame is not the tag's to keep.
  if ! grep -q '"fixture":true' "$probe/app-wifi.layout"; then
    fail=$((fail+1)); echo "FAIL $b fitnote: the forced frame does not say it is a harness frame"
  fi
done

# Drive the same passive Scan press in the two boot states. Unlike the results-list
# frame, these leave the Results row and the scan status visible together.
if [ "$RENDER" = ./render-crypto ]; then
  for b in $BOARDS; do
    man=../../components/qareen/boards/manifests/$b.json
    BOARD_ID=$b
    if ! grep -qE '"width": *"[1-9]' "$man" || ! grep -qE '"height": *"[1-9]' "$man"; then
      continue
    fi
    pair="$ROOT/probes/$b/wifi-scan"
    allowed="$pair/verified"
    denied="$pair/absent"
    mkdir -p "$allowed" "$denied/store" || exit 1
    if ! provision_board "$b" "$allowed/store"; then
      echo "FAIL $b Wi-Fi scan pair: the fixture could not be planted"; fail=$((fail+1)); continue
    fi
    if ! HB_BOARD=$b HB_WIFI_PRESS=Scan HB_OUT_DIR="$allowed" \
         "$RENDER" app wifi >"$allowed/renderer.log" 2>&1; then
      echo "FAIL $b Wi-Fi scan pair: verified render failed"; fail=$((fail+1)); continue
    fi
    if ! env -u HB_IMAGE_BIN -u HB_FIXTURE_TRUST_PEM -u HB_FIXTURE_TRUST_FP -u HB_FIXTURE_TRUST_ID \
         -u HB_TRUST_STATE -u HB_TRUST_SEED HB_STORAGE_ROOT="$denied/store" \
         HB_BOARD=$b HB_WIFI_PRESS=Scan HB_OUT_DIR="$denied" \
         "$RENDER" app wifi >"$denied/renderer.log" 2>&1; then
      echo "FAIL $b Wi-Fi scan pair: unprovisioned render failed"; fail=$((fail+1)); continue
    fi
    for output in "$allowed" "$denied"; do
      check "$b Wi-Fi Scan ($(basename "$output"))" "$output/app-wifi-results.layout" "$output/app-wifi-results.ppm"
    done
    python3 check_wifi_scan_pair.py "$b" "$allowed/app-wifi-results.layout" "$denied/app-wifi-results.layout" \
      || fail=$((fail+1))

    # BLE opens on the passive scan. The verified frame above is the ordinary app
    # frame; repeat that opening without a trusted image to check the refusal.
    ble_denied="$ROOT/probes/$b/ble-scan"
    mkdir -p "$ble_denied/store" || exit 1
    if ! env -u HB_IMAGE_BIN -u HB_FIXTURE_TRUST_PEM -u HB_FIXTURE_TRUST_FP -u HB_FIXTURE_TRUST_ID \
         -u HB_TRUST_STATE -u HB_TRUST_SEED HB_STORAGE_ROOT="$ble_denied/store" \
         HB_BOARD=$b HB_OUT_DIR="$ble_denied" "$RENDER" app ble >"$ble_denied/renderer.log" 2>&1; then
      echo "FAIL $b BLE pair: unprovisioned render failed"; fail=$((fail+1)); continue
    fi
    check "$b BLE (absent)" "$ble_denied/app-ble.layout" "$ble_denied/app-ble.ppm"
    python3 check_ble_scan_pair.py "$b" "$ROOT/$b/app-ble.layout" "$ble_denied/app-ble.layout" \
      || fail=$((fail+1))
  done
else
  echo "sweep: Wi-Fi boot-state pair NOT RUN: the plain renderer cannot verify an image"
fi

# Two checks the frame sweep cannot make. The surfaces check reads the drawn text of the status
# strip and the settings Clock row and fails when they disagree about whether the device has a time,
# or when a time is drawn at all before the clock has synced (Q268). The format check keeps the next
# caller from deciding for itself what a defensible time is. Counted apart from the frames so that a
# failure is named as itself rather than folded into a frame count.
xfail=0
python3 check_time_surfaces.py --render "$RENDER" || xfail=$((xfail+1))
python3 check_timefmt.py --root ../.. || xfail=$((xfail+1))

# A run that checked nothing is a failure, not a pass: that is what this script
# used to print when the output directory was missing (audit Q43).
if [ "$n" -eq 0 ]; then
  echo "sweep: FAIL - 0 frames checked, so nothing was asserted"; exit 1
fi
# A pass that does not say what it ran is a number with no denominator: the binary's build time and the
# newest source it was checked against travel with the count.
NEWEST=$(find ../../components/qareen . ../port -name '*.c' -printf '%T@ %p\n' 2>/dev/null | sort -rn | head -1 | cut -d' ' -f2-)
# Q286 closed's note and Q284 closed's shortfall are two different facts, and until item 8 the tree treated the second as the
# first's witness. The shortfall is the panel's capacity against the design's three rows: a body past it scrolls
# (Q397), so nothing is lost, and sixteen cardputer frames said "BODY 22PX" for a design fact. The number stays in
# the record and is reported here; the note's witness is the forced-note frame in the Q286 closed block above, which is
# the only channel a loss has today and which that block asserts on every board.
echo "sweep: $short_total frame(s) hold fewer than the record's three rows (a capacity fact, not a loss)"
# Item 8: a row check that read no row body is not a pass - the same rule as an empty gate set.
if [ "$rows_total" -eq 0 ]; then
  echo "FAIL: the row check read no frame with a row body, so it compared nothing"
  fail=$((fail+1))
else
  echo "sweep: the row check compared $rows_total frame(s) with a row body against their panel's capacity"
fi
# the cut-label row: the number that should fall. Every cut label in the baseline is a page that cannot reach content it
# cut; the rule keeps a new one from joining and makes a settled one leave, and this is the count a reader
# watches rather than a wall of names.
base_left=$(grep -v "^#" layout-baseline.txt 2>/dev/null | wc -l)
echo "sweep: baseline entries remaining: $base_left"
# A check that did not run is neither a pass nor a failure: it is named, with the file it wanted, and counted in
# the line that says how much of the sweep happened.
utf8_note=""
if [ "$utf8_skipped" -gt 0 ]; then
  utf8_note=" (utf8 check not run on $utf8_skipped board(s) - the config file it reads is not in this tree)"
fi
# Q851: the containment rule's line, beside the frame count rather than folded into it. The denominator is the
# objects, because "0 violations" over no objects is the clean report this sweep exists to refuse.
if [ "$c_objects" -eq 0 ]; then
  echo "FAIL: the containment rule checked no object, so it asserted nothing"
  fail=$((fail+1))
else
  echo "sweep: containment: $c_objects object(s) checked, $c_violations violation(s), $c_exceptions exception(s) applied, $c_roles object(s) with a declared role"
fi
echo "sweep: $n frames, $fail failed${skipped:+ (skipped:$skipped - no panel size in the manifest)}${utf8_note} (render built $(date -r "$RENDER" '+%Y-%m-%dT%H:%M:%S'), newest source ${NEWEST:-none})"
[ "$xfail" -eq 0 ] || echo "sweep: $xfail time check(s) failed"
# Compare the exact frame inventory, not every file that happens to survive on disk.
# The baseline is the tree's, not the run's: it is committed, so a change to it is a diff somebody reviews.
TREE=$(cd "$(dirname "$0")/../.." && pwd)
# HB_ACCEPT=1 is the accept target's path (make frames-accept) and nothing else sets it: the run that measures the
# frames is not the run that records them, except when a person says so on purpose and the acceptance is printed.
# N9: a fixture run changes frames on purpose. HB_FAKE_APS_N=30 asks the host for more access points than the page's
# table holds, and four frames differ because of it, so the comparison below always failed it - and the wifi-found
# gate died at this line before its checker was reached, which is why that gate had never run in the set. This switch
# skips the comparison and says so on its own line: a run that skipped the inventory is not a run that passed it.
if [ "${HB_NO_MANIFEST:-0}" = "1" ]; then
  echo "sweep: frame inventory NOT compared to the committed baseline (HB_NO_MANIFEST=1) - this run's frames are a fixture's, not the tree's"
elif [ "${HB_ACCEPT:-0}" = "1" ]; then
  python3 frames_accept.py "$ROOT" "$FRAME_LIST" "$n" "$TREE/host/render/frames.sha256" || exit 1
else
  python3 frame_manifest.py "$ROOT" "$FRAME_LIST" "$n" "$TREE/host/render/frames.sha256" || exit 1
fi
[ "$fail" -eq 0 ] && [ "$xfail" -eq 0 ] || exit 1
