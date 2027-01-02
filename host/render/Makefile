LVGL := ../../components/lvgl
LVGL_SRC_DIR := $(LVGL)/src
# A bare archive has no components/lvgl until `make vendor` runs, and a find over a missing
# directory prints two errors before the first command anyone runs has done anything. Ask
# whether it is there first.
SRC_LVGL := $(if $(wildcard $(LVGL_SRC_DIR)),$(shell find $(LVGL_SRC_DIR) -name '*.c'))
SRC_HB := $(filter-out ../../components/qareen/src/ui/hb_display.c,$(wildcard ../../components/qareen/src/ui/*.c)) \
          $(wildcard ../../components/qareen/src/ui/fonts/*.c) $(wildcard ../../components/qareen/src/apps/*.c) \
          ../../components/qareen/src/core/hb_bootid.c ../../components/qareen/src/core/hb_bootline.c ../../components/qareen/src/core/hb_sys.c ../../components/qareen/src/core/hb_time.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_scanwin.c ../../components/qareen/src/core/hb_event.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_claim.c ../../components/qareen/src/core/hb_claims.c ../../components/qareen/src/core/hb_ckpt.c ../../components/qareen/src/core/hb_oui.c ../../components/qareen/src/core/hb_ble_adv.c ../../components/qareen/src/core/hb_spam.c ../../components/qareen/src/core/hb_session.c ../../components/qareen/src/core/hb_card.c ../../components/qareen/src/core/hb_tracker.c ../../components/qareen/src/core/hb_surv.c ../../components/qareen/src/core/hb_rid.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_region.c ../../components/qareen/src/core/hb_caps.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_deauth.c ../../components/qareen/src/core/hb_ir.c ../../components/qareen/src/core/hb_findings.c ../../components/qareen/src/core/hb_finding_record.c ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_bootfault.c ../../components/qareen/src/core/hb_pinmap.c ../../components/qareen/src/core/hb_gauge.c ../../components/qareen/src/core/hb_seal_key_names.c \
          ../../components/qareen/src/core/hb_fmt.c ../../components/qareen/src/core/hb_pn532.c ../../components/qareen/src/net/hb_web_status.c ../../components/qareen/interfaces/hb_hal_input_serial.c ../../components/qareen/interfaces/hb_hal_host.c ../../components/qareen/interfaces/hb_hal_ir.c ../../components/qareen/interfaces/hb_hal_pins.c ../../components/qareen/interfaces/hb_hal_net.c ../../components/qareen/interfaces/hb_board_claims.c ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/boards/hb_board_profile.c
SRC_HOST := stubs.c stubs_time.c stub_sha256.c main_render.c ../../host/port/rtos_host.c ../../host/port/hb_host_display.c
SRC_BOOT := ../../components/qareen/src/core/hb_boottrust_card.c ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_boottrust.c
OBJ := $(patsubst %.c,obj/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_HOST)))
vpath %.c $(if $(wildcard $(LVGL_SRC_DIR)),$(shell find $(LVGL_SRC_DIR) -type d)) ../../host/port ../../components/qareen/src/ui ../../components/qareen/src/ui/fonts ../../components/qareen/src/apps ../../components/qareen/src/core ../../components/qareen/src/net ../../components/qareen/interfaces ../../components/qareen/boards .

HOST_INCS := -I../../build/esp-idf/qareen/gen -I. -I../port/include -I../../components/qareen -I../../components/qareen/src/core -I../../components/qareen/src/net -I../../components/qareen/interfaces -I../../components/qareen/src/ui -I../../components/qareen/src/apps -I../../components/qareen/boards -I$(LVGL) -I$(MBED_SRC)/include
# -w used to hide every warning here, so the host gate could not see a class the
# device build fails on. It is gone: the warnings that appear now are real.
# Item 6: the build header, generated outside the tree into the directory device-compile looks in by default, so the
# gates, the suites and the render binary all read the same file.
GEN_DIR := ../../build/esp-idf/qareen/gen

# Q828, twice over. First the directory was /tmp/hb-render for everything, so a gate that ran after a render from
# another commit read that render's frames and reported them against this tree. Keying it by commit fixed that and left
# the second half: two gates in one commit still shared one directory, so a gate read frames an earlier gate's render had
# written - "310 frame(s) read, 5 text(s) carrying a source identifier" and rostate's "every board refused to answer
# (5 of 5)" on a tree that carried neither.
#
# The rule now: a gate that reads frames names its own directory and clears it before it renders (see ui-copy and
# refusal-reason below, and hidden-content, which always did), and no checker falls back to a directory it did not
# create - check_ui_copy, check_refusal_reason, check_app_scope, check_input_paths and check_operable all refuse an
# unset HB_OUT_DIR with a NOT RUN sentence instead of reading /tmp/hb-render. This default is for a person running the
# render by hand, and for the sweep itself.
HB_OUT_DIR ?= /tmp/hb-render-$(shell git rev-parse --short HEAD 2>/dev/null || echo no-git)
export HB_OUT_DIR
# Item 7: the LVGL objects this build already produced, archived for the suites that read widget state back. The list is
# derived from SRC_LVGL rather than a glob over obj/, because obj/ also holds main_render.o and the stubs - a suite
# linking those gets two mains and duplicate symbols, which is a link error rather than a wrong answer.
LVGL_ARCHIVE := /tmp/hb-lvgl/libqareen_host.a
LVGL_OBJ := $(patsubst %.c,obj/%.o,$(notdir $(SRC_LVGL))) obj/hb_host_display.o
CFLAGS := -I$(GEN_DIR) -O1 -g -Werror=implicit-function-declaration -MMD -MP -DHB_HOST_BUILD -DHB_PIN_TIMER -DLV_CONF_INCLUDE_SIMPLE $(HOST_INCS)

# The link depends on the sources themselves, not only on their objects. A source edited
# after its object was built (a restored clock, a file touched after a build, an object
# carried over from another checkout) leaves make saying "up to date" while the binary
# is older than the tree it would name, and the freshness guard in main_render.c then
# refuses to render. That refusal is correct, so the graph must make it unnecessary:
# every source the binary is built from is a prerequisite of the binary.
# Every source and header under the component and host trees, so the binary is rebuilt
# whenever any of them changes. This is deliberately wider than the set it compiles: the
# freshness guard in main_render.c compares the binary against the whole tree it would
# name, and a guard that refuses is right, so the graph has to cover what the guard watches
# rather than the guard having to know the build's source list. The cost is a relink when a
# file the host build stubs is edited; the other choice cost a red gate and a frame that
# was the old picture under a new commit.
TREE_SRC := $(shell find ../../components/qareen ../../host -name '*.c' 2>/dev/null) \
            $(shell find ../../components/qareen ../../host -name '*.h' 2>/dev/null)
lvgl-archive: render
	@mkdir -p $(dir $(LVGL_ARCHIVE))
	@rm -f $(LVGL_ARCHIVE)
	ar rcs $(LVGL_ARCHIVE) $(LVGL_OBJ)

# Both binaries, because several gates read whichever of the two exists and they prefer render-crypto: a tree where
# `make render` left render-crypto from an older source reads red on gates that are looking at a stale picture, and the
# reading then depends on which command somebody happened to run last. One command, one fresh pair.
render: render-crypto $(OBJ) $(TREE_SRC) $(GEN_DIR)/hb_build.h
	$(CC) -o render $(OBJ) -lm

# The same harness with AddressSanitizer, in objects of its own. A crash hunt without one costs a run per guess, and the
# first attempt to get one by putting -fsanitize=address on CFLAGS left an instrumented main_render.o behind that broke
# the next plain link - which is what a shared object directory invites. Nothing here is shared with the build above:
# its own directory, its own binary, and the ordinary render target is never touched by it.
ASAN_DIR := obj-asan
ASAN_OBJ := $(patsubst %.c,$(ASAN_DIR)/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_HOST)))
ASAN_CFLAGS := $(CFLAGS) -fsanitize=address -fno-omit-frame-pointer

$(ASAN_DIR)/%.o: %.c $(LV_CONF)
	@mkdir -p $(ASAN_DIR)
	$(CC) $(ASAN_CFLAGS) -c $< -o $@

render-asan: $(ASAN_OBJ) $(GEN_DIR)/hb_build.h
	$(CC) -fsanitize=address -o render-asan $(ASAN_OBJ) -lm

# A second build of the same harness with the real signature verifier linked in, so a
# signed token can install and the ALLOW branch of a gated effect can be pressed on a
# host. Same sources, separate objects: the plain build's own objects do not link mbedtls and it
# must stay unable to show an authorised scope, which is why the stub verifier lives behind
# #ifndef HB_HOST_CRYPTO. It is not free of the tree, though, and the sentence here used to say it
# was: `render` builds `render-crypto` first because the sweep drives it, so the vendored mbedtls
# headers are needed to make a renderer at all. That is what the order-only vendor below is for.
# mbedtls is vendored for the same reason LVGL is: a Makefile that ships must not name a
# path on one machine. The default is the vendored tree `make vendor` fetches; the version
# is the one the device build links (the ESP-IDF tree's include/mbedtls/version.h reports
# 3.6.7 for IDF 5.5.6), because a host verifier on a different library would prove
# something about code the device does not run. MBED_SRC is overridable for a machine that
# already has an ESP-IDF checkout.
MBED_VERSION ?= 3.6.7
MBED_SRC ?= ../../host/vendor/mbedtls
MBED_BUILD ?= /tmp/hb-mbed-$(notdir $(abspath $(MBED_SRC)))
MBED_LIB := $(MBED_BUILD)/library/libmbedcrypto.a
# The header a fresh clone lacks, and the URL its rule fetches. Declared here, beside MBED_SRC, because a
# rule's prerequisites are expanded where the rule is read - a definition further down would leave the
# crypto objects with no such prerequisite at all.
MBED_HDR := $(MBED_SRC)/include/mbedtls/sha256.h
MBED_URL := https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$(MBED_VERSION)/mbedtls-$(MBED_VERSION).tar.bz2
# Q763: the crypto build carries the real boot check as well as the real verifier, so a manifest the harness's own card
# holds is read and judged by the code the device runs. It is here and not in SRC_HB on purpose - the plain build must
# stay unable to show a provisioned board, and the frames it draws must not change because a fixture exists.
# A3: the sources that need mbedtls. They are compiled by the crypto binary only, and they are named here rather
# than in SRC_HB because the plain build has no mbedtls to link against - and named at all because a device source
# that no host build compiles is a source no host gate sees (check_srcset says so).
SRC_CRYPTO := ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_imagewin.c
OBJC := $(patsubst %.c,objc/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_CRYPTO) $(SRC_BOOT) $(SRC_HOST)))
CFLAGS_CRYPTO := $(CFLAGS) -DHB_HOST_CRYPTO $(CRYPTO_EXTRA_DEFS) -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

render-crypto: $(OBJC) $(MBED_LIB) $(TREE_SRC) $(GEN_DIR)/hb_build.h
	$(CC) -o render-crypto $(OBJC) $(MBED_LIB) -lm

# Q642: a third build, with the real hb_lock.c and the real verifier in it, so a PIN can be set and
# entered on the host instead of the stub that answers true for any PIN. Same sources, its own objects:
# the plain build has to stay buildable without the mbedtls tree, and the frames it draws must not
# change because a lock started verifying.
OBJL := $(patsubst %.c,objl/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) ../../components/qareen/src/core/hb_lock.c $(SRC_HOST)))
CFLAGS_LOCK := $(CFLAGS) -DHB_REAL_LOCK -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

render-real: $(OBJL) $(MBED_LIB)
	$(CC) -o render-real $(OBJL) $(MBED_LIB) -lm

# Q662: the archive the mbedcrypto suites link against was built only as a prerequisite of the crypto
# renders, so a run that called `make tests` on its own skipped every one of those suites - and a skip
# fails the run. This target is what CI calls before the suites.
mbedcrypto: $(MBED_LIB)

$(MBED_LIB):
	cmake -S $(MBED_SRC) -B $(MBED_BUILD) -DENABLE_TESTING=Off -DENABLE_PROGRAMS=Off \
	  -DCMAKE_BUILD_TYPE=Release && make -C $(MBED_BUILD) -j8 mbedcrypto

objl/%.o: %.c
	@mkdir -p objl
	$(CC) $(CFLAGS_LOCK) -c $< -o $@

# Every object depends on the LVGL configuration, because every object's behaviour depends on it: turning shaping on or
# off changes what lv_text does, and a build that does not rebuild for it is a binary that disagrees with its own config.
# That is not hypothetical - a stale objc/ let the arabic-shape gate pass against a binary compiled with shaping off,
# which is a gate that can pass on a build nobody made.
LV_CONF := lv_conf.h

# A stranger clones this repo and types `make render`. host/vendor/ is not tracked, so the first thing they
# met was a compiler error about mbedtls/pk.h, from an object they never asked for. The header is a real
# prerequisite with a rule that fetches the tree when it is missing, so one command produces a binary and
# no command names a path on one machine. It is a file and not the phony vendor target for a reason worth
# keeping: a phony prerequisite makes render-crypto out of date forever, and the sweep's stale-binary guard
# reads `make -q render-crypto` - so the fix for a fresh clone would have made every sweep refuse.
objc/%.o: %.c $(GEN_DIR)/hb_build.h $(LV_CONF) $(MBED_HDR)
	@mkdir -p objc
	$(CC) $(CFLAGS_CRYPTO) -c $< -o $@

# The version header is a real prerequisite, not an order-only one. Order-only meant a change to the commit the
# binary was compiled from never rebuilt the object that records it, so a frame could be stamped with a commit it
# was not built from - and the frame record then said "unknown" and check_frames called the frame evidence for
# nothing. A header that says which tree the binary is must force that binary's objects to rebuild when it moves.
obj/%.o: %.c $(GEN_DIR)/hb_build.h $(LV_CONF)
	@mkdir -p obj
	$(CC) $(CFLAGS) -c $< -o $@

# Host tests. The gate vectors are pure policy; the token vectors are the format,
# the window and the "not a blanket yes" rule. Run on every push.
# Every suite in host/tests runs, and each one declares what it links in a
# `// deps:` line at the top of the file. A hand-written list of suites is the same
# defect as a hand-written list of sources: it silently stops covering what it was
# written for. check_tests.py accounts for any file in the directory that is not a
# suite, so a new test runs by construction.
TEST_SRC := $(shell python3 ../tests/runlist.py --files)
# Item 6: the build header, generated outside the tree, into the directory device-compile looks in by default so the
# gate and the suites read the same file. A prerequisite of the gate-and-suite target: device-compile compiles every
# device-only source, and one that includes a generated header fails there before any device build has run.
# The header is generated when the commit or the staged tree moves, not on every make: a FORCE prerequisite is always
# newer than its target, so anything depending on this header is out of date forever and `make -q render` answers "yes,
# rebuild" straight after a successful build - which the sweep reads as a stale binary and refuses to render a frame.
# HEAD, not .git/index: the index moves on every git command - a status, a diff - so a rule keyed on it re-runs and marks
# the header updated forever, which is the same defect as FORCE. The dirty flag is read whenever the commit moves.
# The version header carries the commit it was built from. Two earlier shapes failed here: a rule keyed on .git/HEAD
# never re-ran, because HEAD holds "ref: refs/heads/main" and does not change when a commit lands, so the header kept
# naming the commit before the last one; a rule that regenerated on every make left the header newer than the binary
# just linked, so `make -q render` never answered 0 and the sweep refused a tree that had just been built (Q831).
#
# So the header's prerequisite is the file the commit is actually recorded in - the branch ref, or .git/HEAD when it is
# detached, resolved through git so a worktree or a packed ref gives the right path. When the commit moves that file is
# newer than the header and the recipe runs; when it does not, make sees the header as up to date and answers 0. The
# recipe writes to a scratch directory and copies only when the content differs, so rebuilding the same commit never
# moves the header and never drags the objects behind it. When the ref moved but the commit did not (a checkout of the
# same commit rewrites HEAD), the header is given the ref's own timestamp instead of a new one, so the tree still
# answers 0 without a rebuild rather than sitting permanently out of date. The path is empty when there is no git directory at all (a
# source tarball), and the header is then built once and left alone.
GIT_STAMP := $(shell cd ../.. && f=$$(git rev-parse --absolute-git-dir 2>/dev/null)/$$(git symbolic-ref -q HEAD 2>/dev/null || echo HEAD); [ -f "$$f" ] && echo "$$f")
$(GEN_DIR)/hb_build.h: $(GIT_STAMP)
	@mkdir -p $(GEN_DIR)
	@python3 ../tests/gen_build.py --out $(GEN_DIR)/.new >/dev/null
	@if ! cmp -s $(GEN_DIR)/.new/hb_build.h $@; then \
	   cp $(GEN_DIR)/.new/hb_build.h $@; echo "version-header: the commit moved to $$(sed -n 's/.*HB_BUILD_COMMIT *"\([^"]*\)".*/\1/p' $@)"; \
	 elif [ -n "$(GIT_STAMP)" ]; then touch -r $(GIT_STAMP) $@; fi
	@rm -rf $(GEN_DIR)/.new
TEST_INCS := -I$(GEN_DIR) -I../port/include -I../../components/qareen -I../../components/qareen/src/core -I../../components/qareen/src/ui -I../../components/qareen/src/net -I../../components/qareen/interfaces -I../../components/qareen/boards

# Q203: this loop used to stop at the first suite that did not build, so a broken suite near
# the top of the list made every suite after it silently unrun while the line above said "15
# suites run". It now runs everything, counts what ran and what failed, and prints both.
# Every gate, every time. This target used to run them as a sequence of make lines, so the first red
# one exited and everything after it was never run - and the sweep sat in front of the suite loop, so a
# red sweep meant no suite ran at all while a suite count from before it kept being quoted. A gate that
# cannot run is not the same as a gate that passed, and neither is a gate nobody reached.
#
# So: the gates are data, each one runs whatever the one before it did, a gate that hangs is killed and
# counts as failed, the suite loop runs after them either way, and the run ends with one line per gate
# and the suite count beside them. It exits non-zero at the end, not in the middle.
# negative-controls is one checker in two halves: a full run is 41 plants over one work copy and measured
# 129 s, longer than a single gate runs for here, so the gate names the halves. --only refuses a name that is
# not registered, because a typo used to run nothing and report all hold.
# Q804: the last gate compiles every suite with the warnings the CI compiler turns into errors, from one flag
# list (host/tests/strict_flags.txt). Q801 and Q803 were both a suite calling a function no header declared:
# gcc 11 warns, the CI compiler errors, so the suite built here and the host job was red there.
# Q879, closed at e861c860: one sweep per tree. The runner exports HB_SWEEP_DIR, keyed by the tree; the sweep gate renders into it and
# every gate that reads frames reads it instead of rendering its own. A reader that finds it missing says NOT RUN.
GATES := \
  srcset="python3 check_srcset.py" \
  apps-fit="QAREEN_ROOT=../.. python3 ../tests/check_apps_fit.py" \
  callers="python3 ../tests/check_callers.py" \
  input-paths="QAREEN_ROOT=../.. python3 ../tests/check_input_paths.py" \
  app-scope="QAREEN_ROOT=../.. python3 ../tests/check_app_scope.py" \
  counts="python3 ../tests/gen_counts.py --check" \
  doc-pins="QAREEN_ROOT=../.. python3 ../tests/check_doc_pins.py" \
  board-table="python3 ../tests/gen_board_table.py --check" \
  doc-counts="python3 ../tests/gen_docs_counts.py --check" \
  doc-count-quotes="QAREEN_ROOT=../.. python3 ../tests/check_doc_counts.py" \
  doc-paths="QAREEN_ROOT=../.. python3 ../tests/check_doc_paths.py" \
  build-flags="QAREEN_ROOT=../.. python3 ../tests/check_build_flags.py" \
  gate-log="QAREEN_ROOT=../.. python3 ../tests/check_gate_log.py" \
  gate-count="QAREEN_ROOT=../.. python3 ../tests/check_gate_count.py" \
  status-buffer="QAREEN_ROOT=../.. python3 ../tests/check_status_buffer.py" \
  string-fit="QAREEN_ROOT=../.. python3 ../tests/check_string_fit.py" \
  hidden-content="test -d ${HB_SWEEP_DIR} || { echo 'hidden-content: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; QAREEN_ROOT=../.. HB_FRAMES=${HB_SWEEP_DIR} python3 ../tests/check_hidden_content.py" \
  frame-dirs="python3 ../tests/check_frame_dirs.py --selftest && python3 ../tests/check_frame_dirs.py" \
  back-path="$(MAKE) -s render-crypto >/dev/null 2>&1 && QAREEN_ROOT=../.. python3 check_back_path.py" \
  bands="test -d ${HB_SWEEP_DIR} || { echo 'bands: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; HB_OUT_DIR=${HB_SWEEP_DIR} python3 check_bands.py" \
  rows="python3 check_rows.py --selftest" \
  bar="python3 check_bar.py --selftest" \
  back="python3 check_back.py --selftest" \
  gauge="$(MAKE) -s render >/dev/null 2>&1 && python3 ../tests/check_gauge.py" \
  effects="python3 check_effects.py --selftest" \
  render="$(MAKE) -s render" \
  suites="$(MAKE) -s suites" \
  bars="sh check_bars.sh" \
  stubs="python3 ../tests/check_stubs.py" \
  hooks="python3 ../tests/check_hooks.py" \
  owner="python3 ../tests/gate_strip_owner.py" \
  buildgen="python3 ../tests/check_build_gen.py" \
  reach="python3 ../tests/check_reach.py" \
  token="bash token_proof.sh" \
  editing="bash editing_proof.sh" \
  typed="bash typed_proof.sh" \
  hold="bash hold_proof.sh" \
  repaint="bash repaint_proof.sh" \
  image-fit="QAREEN_ROOT=../.. python3 ../tests/check_image_fit.py" \
  board-fit-table="QAREEN_ROOT=../.. python3 ../tests/check_board_fit_table.py --selftest" \
  deploy-map="QAREEN_ROOT=../.. python3 ../tests/check_deploy_map.py" \
  terminal-cmds="QAREEN_ROOT=../.. python3 ../tests/check_terminal_cmds.py --selftest" \
  terminal-record="QAREEN_ROOT=../.. python3 ../tests/check_terminal_record.py" \
  seal-key="QAREEN_ROOT=../.. python3 ../tests/check_seal_key.py" \
  boot-steps="QAREEN_ROOT=../.. python3 ../tests/check_boot_steps.py" \
  app-list="QAREEN_ROOT=../.. python3 ../tests/check_app_list.py" \
  caps="python3 ../tests/check_caps.py" \
  queue="python3 ../tests/check_queue.py --selftest && python3 ../tests/check_queue.py" \
  release="python3 ../tests/check_release.py --selftest && python3 ../tests/check_release.py" \
  tests="python3 ../tests/check_tests.py" \
  lock-back="python3 check_lock_back.py" \
  console="python3 ../tests/check_console.py" \
  ungated="python3 ../tests/check_ungated.py" \
  protected="python3 ../tests/check_protected.py" \
  scope-id="python3 ../tests/check_scope_id.py" \
  count-raise="QAREEN_ROOT=../.. python3 ../tests/check_count_raise.py" \
  chain-reload="QAREEN_ROOT=../.. python3 ../tests/check_chain_reload.py" \
  auth-record="QAREEN_ROOT=../.. python3 ../tests/check_auth_record.py" \
  dev-key-guard="QAREEN_ROOT=../.. python3 ../tests/check_dev_key_guard.py" \
  web-tokens="QAREEN_ROOT=../.. python3 ../tests/check_web_tokens.py" \
  result-codes="QAREEN_ROOT=../.. python3 ../tests/check_result_codes.py" \
  codes="QAREEN_ROOT=../.. python3 ../tests/check_codes.py" \
  gate-coverage="QAREEN_ROOT=../.. python3 ../tests/check_gate_coverage.py ../.." \
  verdicts="python3 ../tests/check_verdicts.py --selftest && python3 ../tests/check_verdicts.py" \
  empty="QAREEN_ROOT=../.. python3 ../tests/check_empty.py" \
  fonts="QAREEN_ROOT=../.. python3 ../tests/check_fonts.py" \
  guard_order="QAREEN_ROOT=../.. python3 ../tests/check_guard_order.py" \
  names="QAREEN_ROOT=../.. python3 ../tests/check_names.py" \
  readback_proof="QAREEN_ROOT=../.. python3 ../tests/check_readback_proof.py" \
  records="QAREEN_ROOT=../.. python3 ../tests/check_records.py" \
  removed="QAREEN_ROOT=../.. python3 ../tests/check_removed.py" \
  rollback_boundary="QAREEN_ROOT=../.. python3 ../tests/check_rollback_boundary.py" \
  state_sentences="QAREEN_ROOT=../.. python3 ../tests/check_state_sentences.py ../.." \
  absence-proof="QAREEN_ROOT=../.. python3 ../tests/check_absence_proof.py" \
  token-display="QAREEN_ROOT=../.. python3 ../tests/check_token_display.py" \
  token-display-selftest="python3 ../tests/check_token_display.py --selftest" \
  web-token-transport="QAREEN_ROOT=../.. python3 ../tests/check_web_token_transport.py" \
  web-refusals="QAREEN_ROOT=../.. python3 ../tests/check_web_refusals.py" \
  device-compile="QAREEN_ROOT=../.. python3 ../tests/check_device_compile.py" \
  device-build="QAREEN_ROOT=../.. bash ../tests/device_build.sh" \
  silent-return="QAREEN_ROOT=../.. python3 ../tests/check_silent_return.py" \
  home-pages="QAREEN_ROOT=../.. python3 ../tests/check_home_pages.py" \
  event-wiring="QAREEN_ROOT=../.. python3 ../tests/check_event_wiring.py" \
  record-width="QAREEN_ROOT=../.. python3 ../tests/check_record_width.py" \
  record-width-selftest="python3 ../tests/check_record_width.py --selftest" \
  scope-record="QAREEN_ROOT=../.. python3 ../tests/check_scope_record.py" \
  scope-record-selftest="python3 ../tests/check_scope_record.py --selftest" \
  no-erase="QAREEN_ROOT=../.. python3 ../tests/check_no_erase.py" \
  no-erase-selftest="python3 ../tests/check_no_erase.py --selftest" \
  start-hooks="QAREEN_ROOT=../.. python3 ../tests/check_start_hooks.py" \
  start-hooks-selftest="python3 ../tests/check_start_hooks.py --selftest" \
  debris="QAREEN_ROOT=../.. python3 ../tests/check_debris.py" \
  board-manifest="QAREEN_ROOT=../.. python3 ../tests/check_board_manifest.py" \
  board-one-table="python3 ../tests/check_board_one_table.py --selftest && QAREEN_ROOT=../.. python3 ../tests/check_board_one_table.py" \
  probe-mask="python3 ../tests/check_probe_mask.py --selftest && QAREEN_ROOT=../.. python3 ../tests/check_probe_mask.py" \
  boardgen="python3 ../../tools/boardgen.py --check" \
  excluded-compiles="sh check_excluded_compiles.sh" \
  log-reserve="sh ../tests/log-reserve/probe.sh ../.." \
  proofs-can-fail="QAREEN_ROOT=../.. python3 ../tests/check_proofs_can_fail.py" \
  operable="QAREEN_ROOT=../.. python3 ../tests/check_operable.py" \
  user-key="QAREEN_ROOT=../.. python3 ../tests/check_user_key.py" \
  mission-note="QAREEN_ROOT=../.. python3 ../tests/check_mission_note.py" \
  wifi-mode="QAREEN_ROOT=../.. python3 ../tests/check_wifi_mode.py" \
  page-states="QAREEN_ROOT=../.. python3 ../tests/check_page_states.py" \
  perm-scope="QAREEN_ROOT=../.. python3 ../tests/check_perm_scope.py" \
  boot-evidence="QAREEN_ROOT=../.. python3 ../tests/check_boot_evidence.py" \
  register="python3 ../tests/check_register.py" \
  docs="$(MAKE) -s docs-check" \
  bootanim="python3 check_bootanim.py" \
  page-state="python3 ../tests/check_page_state.py" \
  fields="python3 ../tests/check_fields.py" \
  rostate="python3 ../tests/check_rostate.py" \
  refusal-drawn="QAREEN_ROOT=../.. python3 ../tests/check_refusal_drawn.py" \
  citations="python3 ../tests/check_citations.py" \
  scratch="python3 ../tests/check_scratch.py" \
  negative-controls-a="python3 ../tests/negative_controls.py ../.. --part 1/2" \
  negative-controls-b="python3 ../tests/negative_controls.py ../.. --part 2/2" \
  sweep="rm -rf ${HB_SWEEP_DIR} && $(MAKE) -s sweep HB_OUT_DIR=${HB_SWEEP_DIR}" \
  frame-manifest="python3 ../tests/check_frame_manifest.py" \
  claim-prose="python3 ../tests/check_claim_prose.py" \
  claim-counts="QAREEN_ROOT=../.. python3 ../tests/check_claim_counts.py" \
  recon-press="QAREEN_ROOT=../.. python3 ../tests/check_recon_press.py" \
  nfc-radio="$(MAKE) -s render-crypto >/dev/null 2>&1 && python3 ../tests/check_nfc_radio_sentence.py" \
  defense-dwell="python3 ../tests/check_defense_dwell.py" \
  defense-hop="python3 ../tests/check_defense_hop.py" \
  boot-radio="$(MAKE) -s render-crypto >/dev/null 2>&1 && python3 ../tests/check_boot_radio_step.py" \
  scan-fail-clear="python3 ../tests/check_scan_fail_clear.py" \
  files-unreadable="python3 ../tests/check_files_unreadable.py" \
  logs-head="python3 ../tests/check_logs_head.py" \
  wifi-wedge="python3 ../tests/check_wifi_wedge.py" \
  csi-stop="$(MAKE) -s render-crypto >/dev/null 2>&1 && python3 ../tests/check_csi_stop.py" \
  gpio-drive="$(MAKE) -s render render-crypto >/dev/null 2>&1 && $(MAKE) -s -C ../tests token-mint >/dev/null 2>&1 && python3 ../tests/check_gpio_drive.py" \
  gate-chain="python3 ../tests/check_gate_chain.py" \
  board-docs="python3 ../tests/check_board_docs.py" \
  wifi-found="$(MAKE) -s render render-crypto >/dev/null 2>&1 && rm -rf /tmp/hb-gate-wifi && HB_ALLOW_DIRTY=1 HB_FAKE_APS_N=30 HB_NO_MANIFEST=1 HB_OUT_DIR=/tmp/hb-gate-wifi ./sweep.sh >/dev/null 2>&1 && python3 ../tests/check_wifi_found.py /tmp/hb-gate-wifi" \
  frame-baseline="git -C ../.. diff --quiet -- host/render/frames.sha256 || { echo 'frame-baseline: frames.sha256 in this working copy differs from the committed one - someone adopted a baseline and did not commit it, or a frame changed; review the diff and commit it'; false; }" \
  frames="test -d ${HB_SWEEP_DIR} || { echo 'frames: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; QAREEN_ROOT=../.. python3 ../tests/check_frames.py ${HB_SWEEP_DIR}/t-deck" \
  applayer="$(MAKE) -s render render-crypto >/dev/null 2>&1 && $(MAKE) -s -C ../tests token-mint >/dev/null 2>&1 && QAREEN_ROOT=../.. python3 ../tests/check_applayer.py" \
  cbmc="bash cbmc_proofs.sh" \
  input-model="QAREEN_ROOT=../.. python3 ../tests/check_input_model.py" \
  ui-copy="test -d ${HB_SWEEP_DIR} || { echo 'ui-copy: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; HB_OUT_DIR=${HB_SWEEP_DIR} python3 ../tests/check_ui_copy.py" \
  band-drawn="test -d ${HB_SWEEP_DIR} || { echo 'band-drawn: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; python3 ../tests/check_band_drawn.py ${HB_SWEEP_DIR}" \
  sheet-compare="python3 ../tools/sheet/compare.py --selftest" \
  failure-directions="python3 ../tests/check_failure_directions.py" \
  board-pins="python3 ../tests/check_board_pins_complete.py" \
  sheet-glyphs="python3 ../tests/check_sheet_glyphs.py" \
  strict-compile="python3 ../tests/check_strict_compile.py" \
  gate-explain="python3 ../tests/check_gate_explain.py" \
  absence-names="python3 ../tests/check_absence_names.py" \
  hold-class="QAREEN_ROOT=../.. python3 ../tests/check_hold_class.py" \
  refusal-reason="test -d ${HB_SWEEP_DIR} || { echo 'refusal-reason: NOT RUN - the sweep did not run, so there are no frames to read (Q879)'; exit 2; }; HB_OUT_DIR=${HB_SWEEP_DIR} python3 ../tests/check_refusal_reason.py" \
  annotation-reserve="python3 ../tests/check_annotation_reserve.py" \
  readme-quarantine="python3 ../tests/check_readme_quarantine.py" \
  arabic-shape="$(MAKE) -s render-crypto >/dev/null && python3 ../tests/check_arabic_shape.py"

# A suite that declares libs: mbedcrypto needs two things that can each be absent: the vendored tree it
# includes from, and the archive built out of it. Either absence is a SKIP with its own sentence, never a
# build failure - an archive of this tree ships no host/vendor, so every mbedcrypto suite there was being
# reported as broken code when the truth was that the tree cannot build it. A build failure and a skip are
# different facts and used to share one word.
#
# A gate that hangs must not hold the run: it is killed and fails that gate only.
GATE_TIMEOUT ?= 900

# The suites on their own. The gate loop reports in about four seconds and must never wait behind a
# ninety-second suite run, and a single invocation here is cut at 119 seconds: the two halves are run
# as two commands, and the gate half is docs-check, which runs the same list through the same loop.
suites:
	@$(MAKE) -s tests GATES_RUN=

# The gate half is run by host/tools/gates/run.py and by nothing else: a number that can come from two
# loops is a number whose provenance has to be asked about, which is how "50 of 50" was a count of the
# lines that ran rather than of the set (Q676). GATES_RUN= is the suites-only path.
GATES_RUN ?= --all

# The gate set reads frames that only the sweep writes, and the CI step used to express that ordering in a shell
# `&&` chain: `make tests && ... && make sweep`. So every frame-reading gate ran before any frame existed, in a job where
# the order lived in one line of gates.yml and nowhere the build could see it. The dependency is here now: `make tests`
# cannot start until the run directory it consumes has been written, and reordering the step cannot break it.
tests: $(GEN_DIR)/hb_build.h sweep
	@rc=0; \
	if [ -n '$(GATES_RUN)' ]; then python3 ../../host/tools/gates/run.py $(GATES_RUN) --timeout $(GATE_TIMEOUT) || rc=1; fi; \
	mkdir -p /tmp/hb-tests; \
	set -- $(TEST_SRC); total=$$#; ran=0; failed=0; skipped=0; bad=""; \
	for t in $(TEST_SRC); do \
	  deps=$$(sed -n 's#^// deps: ##p' $$t); \
	  case "$$deps" in "(none"*) deps="";; esac; \
	  libs=$$(sed -n 's#^// libs: ##p' $$t); \
	  extra=""; \
	  defs=$$(sed -n 's#^// defines: ##p' $$t); \
	  case "$$libs" in *mbedcrypto*) \
	    if [ ! -f $(MBED_SRC)/include/mbedtls/sha256.h ]; then \
	      echo "suite $$(basename $$t .c): SKIPPED - it declares libs: mbedcrypto and the vendored tree at $(MBED_SRC) is not in this tree; run make -C host/render vendor"; \
	      skipped=$$((skipped+1)); rc=1; bad="$$bad $$(basename $$t .c)(no vendor tree)"; continue; fi; \
	    if [ ! -f $(MBED_LIB) ]; then \
	      echo "suite $$(basename $$t .c): SKIPPED - it declares libs: mbedcrypto and no archive is built at $(MBED_LIB); run make -C host/tests mbedcrypto"; \
	      skipped=$$((skipped+1)); rc=1; bad="$$bad $$(basename $$t .c)(no mbedcrypto archive)"; continue; fi; \
	    extra="-I$(MBED_BUILD)/include -I$(MBED_SRC)/include $(MBED_LIB)";; esac; \
	  case "$$libs" in *pthread*) extra="$$extra -pthread";; esac; \
	  case "$$libs" in *lvgl*) \
	    if [ ! -d $(LVGL) ]; then \
	      echo "suite $$(basename $$t .c): SKIPPED - it declares libs: lvgl and the vendored tree at $(LVGL) is not in this tree; run make -C host/render vendor"; \
	      skipped=$$((skipped+1)); rc=1; bad="$$bad $$(basename $$t .c)(no lvgl tree)"; continue; fi; \
	    if [ ! -f $(LVGL_ARCHIVE) ]; then \
	      echo "suite $$(basename $$t .c): SKIPPED - it declares libs: lvgl and no archive is built at $(LVGL_ARCHIVE); run make -C host/render lvgl-archive"; \
	      skipped=$$((skipped+1)); rc=1; bad="$$bad $$(basename $$t .c)(no lvgl archive)"; continue; fi; \
	    extra="$$extra -I$(LVGL) -I. -DLV_CONF_INCLUDE_SIMPLE -DHB_HOST_BUILD $(LVGL_ARCHIVE)";; esac; \
	  if ! $(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD $$defs $(TEST_INCS) -o /tmp/hb-tests/$$(basename $$t .c) $$t $$deps $$extra; then \
	    echo "suite $$(basename $$t .c): DOES NOT BUILD"; \
	    failed=$$((failed+1)); bad="$$bad $$(basename $$t .c)(build)"; continue; fi; \
	  ran=$$((ran+1)); \
	  out=$$(timeout $(GATE_TIMEOUT) /tmp/hb-tests/$$(basename $$t .c) 2>&1); st=$$?; \
	  if [ $$st -ne 0 ]; then \
	    echo "suite $$(basename $$t .c): FAILED  $$(printf '%s\n' "$$out" | grep -E 'FAIL|failures|failed' | head -3 | tr '\n' ' ')"; \
	    echo "suite $$(basename $$t .c): what it printed, in full - a failed suite's own output is the only thing that can say why, and this line used to keep its first three failures and drop the rest:"; \
	    printf '%s\n' "$$out" | sed 's/^/    /'; \
	    failed=$$((failed+1)); bad="$$bad $$(basename $$t .c)"; \
	  else \
	    echo "suite $$(basename $$t .c): ok  $$(printf '%s\n' "$$out" | tail -1)"; \
	  fi; \
	done; \
	[ $$total -gt 0 ] || { echo "tests: the runner was given an empty suite list - 0 of 0 is not a pass"; rc=1; }; \
	[ $$failed -eq 0 ] || rc=1; \
	[ -n "$$bad" ] || bad=" none"; \
	[ $$skipped -eq 0 ] || printf 'tests: %d suite(s) skipped - a skip is a missing dependency, not evidence, and this run is not a pass because of it\n' $$skipped; \
	printf 'tests: suites %d of %d ran, %d failed, %d skipped; failed:%s\n' \
	  "$$ran" "$$total" "$$failed" "$$skipped" "$$bad"; \
	python3 ../tests/runlist.py --excluded-summary; \
	exit $$rc

# The register page is generated, so a hand edit to it is a defect and the check
# is mechanical: regenerate into a scratch file and refuse to pass if the
# committed page differs. This is what keeps "generated rather than written
# twice" a property of the tree instead of a habit.
docs-check: render
	@cp ../../docs/CLAIMS.md /tmp/claims-before.md
	@cp ../../docs/FEATURE-INVENTORY.md /tmp/inventory-before.md
	@./render claims >/dev/null
	@if ! diff -q /tmp/claims-before.md ../../docs/CLAIMS.md >/dev/null; then \
	  echo "docs/CLAIMS.md is stale: run 'make docs'"; \
	  diff /tmp/claims-before.md ../../docs/CLAIMS.md | head -20; \
	  cp /tmp/claims-before.md ../../docs/CLAIMS.md; exit 1; \
	fi
	@if ! diff -q /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md >/dev/null; then \
	  echo "docs/FEATURE-INVENTORY.md is stale: run 'make docs'"; \
	  diff /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md | head -20; \
	  cp /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md; exit 1; \
	fi
	@cp ../../docs/FEATURE-INVENTORY.md /tmp/inventory-before-console.md
	@python3 ../tests/check_console.py --write
	@if ! diff -q /tmp/inventory-before-console.md ../../docs/FEATURE-INVENTORY.md >/dev/null; then \
	  echo "docs/FEATURE-INVENTORY.md's Console row is stale: the dispatch moved"; \
	  diff /tmp/inventory-before-console.md ../../docs/FEATURE-INVENTORY.md | head -10; \
	  cp /tmp/inventory-before-console.md ../../docs/FEATURE-INVENTORY.md; exit 1; \
	fi
	@python3 ../tests/check_fonts.py
	@python3 ../tests/check_names.py
	@python3 ../tests/check_records.py
	@python3 ../tests/check_removed.py
	@python3 ../tests/check_scope_id.py
	@QAREEN_ROOT=../.. python3 ../tests/check_count_raise.py
	@QAREEN_ROOT=../.. python3 ../tests/check_chain_reload.py
	@QAREEN_ROOT=../.. python3 ../tests/check_auth_record.py
	@QAREEN_ROOT=../.. python3 ../tests/check_dev_key_guard.py
	@QAREEN_ROOT=../.. python3 ../tests/check_web_tokens.py
	@QAREEN_ROOT=../.. python3 ../tests/check_result_codes.py
	@QAREEN_ROOT=../.. python3 ../tests/check_absence_proof.py
	@echo "docs/CLAIMS.md and the inventory's claim counts match the register"

docs: render
	@./render claims

# The whole surface: every scene and every app on every panel. Run before a push
# that touches the UI.
# A buffer that cannot hold what is written into it passes every host gate and
# fails the ESP-IDF build after a push: that is how a 64-byte line holding four
# counts reached main (Q54 fix-up). The device build carries
# -Werror=format-truncation and the host build does not, and the analysis only
# runs where GCC optimises: at -O1 it is silent and -fsyntax-only skips it
# entirely, so this compiles our own sources at -O2 and nothing else changes.
# What the host build compiles, one path per line: check_srcset.py compares this
# against components/qareen/CMakeLists.txt so the gate cannot drift from the
# device build the way hb_sys.c did.
print-src:
	@for f in $(SRC_HB) $(SRC_CRYPTO); do echo $$f; done

# Fails when a device source is neither compiled here nor excluded with a reason. Q357: this runs first in the
# tests target, ahead of the suites, because a suite that tests a file no image compiles proves nothing and looks
# exactly like a suite that proves something. It caught hb_baseline.c absent from the device build only after 27
# green suites had already said the tree was fine.
srclist:
	@python3 check_srcset.py

# A generated file that nothing regenerates and nothing diffs is a file somebody edits by hand, and one
# was: kb_sel read { 11, 9, 8 } where the generator produces { 8, 9, 11 }. This regenerates in memory and
# compares, so the next hand edit fails here instead of surviving into an image.
boardgen:
	@python3 ../../tools/boardgen.py --check

# The app layer, asserted through the screen. Q80 and Q81 both lived in a UI callback
# that no scene could reach, so this runs the callback and reads the row back.
# LVGL is vendored, not committed: a bare git archive has no components/lvgl, so every
# render harness - the app-layer cases included - fails to build until this runs. The
# version is the one the tree is built against (components/lvgl/lv_version.h: 9.2.2).
LVGL_VERSION ?= 9.2.2
# The one thing a fresh clone lacks. A file target with a rule, so make can say whether it is there
# without being told that something needs rebuilding every time.

$(MBED_HDR):
	@url="$(MBED_URL)"; \
	echo "vendor: fetching mbedtls v$(MBED_VERSION) into $(MBED_SRC) from $$url"; \
	mkdir -p /tmp/mbed-dl ../../host/vendor; \
	curl -sSLf "$$url" -o /tmp/mbed-dl/mbedtls.tar.bz2 || { \
	  echo "vendor: could not download mbedtls v$(MBED_VERSION) from $$url (curl exit $$?). The renderer needs its"; \
	  echo "vendor: headers and they are not in this checkout. Three ways forward, in order of how little they cost:"; \
	  echo "vendor:   1. give this machine network for one fetch and run the same command again;"; \
	  echo "vendor:   2. put an mbedtls $(MBED_VERSION) tree at $(MBED_SRC) yourself (the release tarball, not the git tag"; \
	  echo "vendor:      archive - the tag archive has no framework/ and mbedtls 3.6 will not configure without it);"; \
	  echo "vendor:   3. point MBED_SRC at a checkout that already has one, e.g. an ESP-IDF tree:"; \
	  echo "vendor:      make -C host/render render MBED_SRC=$$HOME/esp/esp-idf/components/mbedtls/mbedtls"; \
	  echo "vendor: Nothing else in the build needs the network."; \
	  exit 1; }; \
	tar xjf /tmp/mbed-dl/mbedtls.tar.bz2 -C /tmp/mbed-dl || { \
	  echo "vendor: the download completed but would not extract (tar exit $$?). A truncated or HTML response looks"; \
	  echo "vendor: like this. Delete /tmp/mbed-dl/mbedtls.tar.bz2 and run the same command again."; \
	  exit 1; }; \
	mv /tmp/mbed-dl/mbedtls-$(MBED_VERSION) "$(MBED_SRC)" || { \
	  echo "vendor: the archive extracted but /tmp/mbed-dl/mbedtls-$(MBED_VERSION) is not there, so the download was"; \
	  echo "vendor: not the release tarball it should be. Remove /tmp/mbed-dl and run the same command again."; \
	  exit 1; }; \
	echo "vendor: $(MBED_SRC) present (mbedtls $(MBED_VERSION))"

vendor:
	@test -d ../../components/lvgl || { \
	  echo "vendor: fetching LVGL v$(LVGL_VERSION) into components/lvgl"; \
	  mkdir -p /tmp/lvgl-dl && \
	  curl -sSL "https://github.com/lvgl/lvgl/archive/refs/tags/v$(LVGL_VERSION).tar.gz" \
	       -o /tmp/lvgl-dl/lvgl.tgz && \
	  tar xzf /tmp/lvgl-dl/lvgl.tgz -C /tmp/lvgl-dl && \
	  mv /tmp/lvgl-dl/lvgl-$(LVGL_VERSION) ../../components/lvgl; }
	@echo "vendor: components/lvgl present (LVGL $(LVGL_VERSION))"
	@test -d ../../host/vendor/mbedtls || { \
	  echo "vendor: fetching mbedtls v$(MBED_VERSION) into host/vendor/mbedtls"; \
	  mkdir -p /tmp/mbed-dl ../../host/vendor && \
	  curl -sSL "https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$(MBED_VERSION)/mbedtls-$(MBED_VERSION).tar.bz2" \
	       -o /tmp/mbed-dl/mbedtls.tar.bz2 && \
	  tar xjf /tmp/mbed-dl/mbedtls.tar.bz2 -C /tmp/mbed-dl && \
	  mv /tmp/mbed-dl/mbedtls-$(MBED_VERSION) ../../host/vendor/mbedtls; }
	@echo "vendor: host/vendor/mbedtls present (mbedtls $(MBED_VERSION))"
# The release tarball, not the git tag archive: the tag archive has no framework/
# submodule, and mbedtls 3.6 refuses to configure without it ("ModuleNotFoundError:
# mbedtls_framework"). The release tarball bundles it, which is what makes a bare
# archive able to build the crypto suites with one command and no ESP-IDF.
#
# host/vendor/, not components/: ESP-IDF treats every directory under components/ as one
# of its own components and fails the device build on mbedtls's own CMakeLists. LVGL is
# different - its tree carries an IDF port and is meant to sit there. Learned by running
# the device build after vendoring it into components/, which is the only way that would
# have been noticed.

cbmc-check:
	@python3 ../tests/check_cbmc.py

# Both builds: the plain one for the refusal cases, render-crypto for the granted ones,
# and the mint tool for the tokens those need.
# The rule from the audit, as a gate rather than a habit: a non-static function must have a
# caller outside its own file. Fails on anything not on callers-baseline.txt.
callers:
	@python3 ../tests/check_callers.py

# Q198: no two HB_ERR_* values may share a number. The two outcomes an evidence device must
# never confuse were the same integer until this check existed.
codes:
	@python3 ../tests/check_codes.py

# A zero-byte file under components/qareen is a named error, not a mystery: a working copy is not the archive, and
# an empty header shadowing a real one makes an include silently become nothing. Third-party trees are excluded by
# path in the script, so a new empty file under our own component is always a finding.
board-manifest:
	@QAREEN_ROOT=../.. python3 ../tests/check_board_manifest.py

# The harness answers a board's capabilities from the generated table, and no C file keeps a second one.
# The plant is the point: a drifted row must be refused by name, because the last one passed every gate.
board-one-table:
	@python3 ../tests/check_board_one_table.py --selftest
	@QAREEN_ROOT=../.. python3 ../tests/check_board_one_table.py

# Every device the boot may fail a board for has a probe that can set it, and the CC1101 read asks the board's claim
# before it reads a register at the radio's chip select (the T-Deck's chip select belongs to an SX1262).
probe-mask:
	@python3 ../tests/check_probe_mask.py --selftest
	@QAREEN_ROOT=../.. python3 ../tests/check_probe_mask.py

debris:
	@QAREEN_ROOT=../.. python3 ../tests/check_debris.py

empty:
	@python3 ../tests/check_empty.py

# Q262: a debug print left in the firmware printed on every refresh of the status bar, on every device. The
# three files whose job is to print are named in the script; anywhere else a printf is a leftover.
prints:
	@python3 ../tests/check_prints.py

# Q272/Q277: the log's reserve and rotation, against the tree's own source. Section F is the release and the
# hysteresis; sections A-E are the auditor's.
logreserve:
	@sh ../tests/log-reserve/probe.sh "$$(cd ../.. && pwd)"

# The repo graph, regenerated as the last step before a push (see docs/GATES.md). It installs
# nothing: without joern, a JDK 17 and graphify at the pinned versions it exits 2 and names
# what is missing, and a push that skips it is a push with no graph for the change.
graph:
	@bash ../../host/tools/graph/regen.sh

# The archive the auditor receives, with the exclusions defined once in the script (Q195).
archive:
	@bash ../../host/tools/graph/make-archive.sh $(or $(OUT),/tmp/qareen-archive.tar.gz)

applayer: render render-crypto
	@$(MAKE) --no-print-directory -C ../tests token-mint
	@python3 ../tests/check_applayer.py

# Mutation testing: does the suite notice a changed program? It FAILS when a mutant
# changes the object code and the suite still passes, which is the rule the audit set.
# It is not yet in the per-push chain because the ten survivors of the first run are
# not triaged: a gate that is red on arrival is a gate people learn to ignore, so it
# joins the chain when each survivor is pinned or shown equivalent. Target now is
# hb_gate.h with test_gate; then the other header-only units.
# Q603: this target was reachable from nothing, so the score it produces could never be dated - a number that
# describes a tree that no longer exists. It refuses loudly when the mutator is absent rather than printing a
# green with nothing mutated, and on success it records the commit and the time, which is the only thing that
# makes the number quotable later.
mutation:
	@command -v mutate >/dev/null 2>&1 || { echo "mutation: universalmutator is not installed (pip3 install universalmutator); nothing was mutated, so this is not a pass"; exit 1; }
	@python3 ../tests/mutation.py ../../components/qareen/src/core/hb_gate.h ../tests/test_gate.c --max 60
	@python3 ../tests/mutation.py ../../components/qareen/src/core/hb_token.c ../tests/test_token.c --max 60
	@printf 'mutation: ran green at %s on %s\n' "$$(git -C ../.. rev-parse --short HEAD)" "$$(date -u +%Y-%m-%dT%H:%M:%SZ)" > ../../docs/AUDIT/mutation-last-run.txt
	@cat ../../docs/AUDIT/mutation-last-run.txt

# An uninitialised stack read is invisible until the stack happens to hold a bad
# value, which is why the GPIO page crashed on one build and rendered on the next.
# zig ships clang, whose -ftrivial-auto-var-init=pattern fills every automatic
# variable with a pattern, so "sometimes" becomes "every time": the unguarded GPIO
# page died at rc 139 under this build and the fixed one is clean on every board.
# gcc 11 has no such flag, so this target needs zig (pip install ziglang) and says
# so instead of passing silently.
ZIG ?= $(shell python3 -c "import ziglang,os;print(os.path.join(os.path.dirname(ziglang.__file__),'zig'))" 2>/dev/null)

pattern: render-crypto
	@test -n "$(ZIG)" || { 	  if [ -n "$$CI" ]; then 	    echo "pattern: no zig installed and CI is set - this gate catches uninitialised"; 	    echo "pattern: stack reads and cannot be skipped silently in CI (Q108)"; exit 1; 	  else echo "pattern: no zig installed, skipped (pip install ziglang)"; exit 0; fi; }
	@mkdir -p obj-pattern
# Q792: the pattern build is a crypto build. The plain build cannot check an image, so on a provisioned board it still
# refuses the radio pages, the refusal is logged, and a frame that logs fails - the gate was measuring a device that
# could not check itself. Same sources, same pattern flag, the verifier the device runs.
	@set -e; for f in $(SRC_HB); do \
	  $(ZIG) cc -O1 -g -ftrivial-auto-var-init=pattern -DHB_HOST_BUILD -DHB_HOST_CRYPTO $(CRYPTO_EXTRA_DEFS) -I$(MBED_BUILD)/include -I$(MBED_SRC)/include -DLV_CONF_INCLUDE_SIMPLE $(HOST_INCS) -c $$f -o obj-pattern/$$(basename $$f .c).o; done
	@$(ZIG) cc -o render-pattern $(filter-out $(patsubst %.c,objc/%.o,$(notdir $(SRC_HB))),$(OBJC)) obj-pattern/*.o $(MBED_LIB) -lm
	@sh pattern.sh

# The launch path itself: launch, relaunch while running, Home, launch again.
# A second timer or a radio Home did not give back fails here.
lifecycle: render
	@set -e; for a in wifi ble csi; do ./render lifecycle $$a | tail -1; done


# Every source the host compiler accepts goes through the warn analysis, including
# the ones host-excluded.txt lists as un-compilable: the list is prose, the
# compiler is not, and a file that compiles today is a file the gate should see
# (Q84). The list is derived on every run, so the gate grows as the ESP-only
# surface shrinks and nobody has to remember to move a file.
WARN_EXTRA := $(shell sh check_excluded_compiles.sh --list 2>/dev/null)

warn: srclist
	@set -e; n=0; for f in $(SRC_HB) $(WARN_EXTRA); do \
	  cc -O2 -c -o /dev/null -Wformat-truncation=2 -Werror=format-truncation \
	     -Werror=implicit-function-declaration -Wredundant-decls -Werror=redundant-decls \
	     -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE $(HOST_INCS) $$f || { \
	     echo "warn: $$f fails the warn gate - buffers, implicit declarations or redundant declarations"; exit 1; }; \
	  n=$$((n+1)); \
	done; echo "warn: $$n sources fit their buffers"

# The radio has one owner. A mode change made behind the arbiter's back changes
# the radio under a capture that believes it owns it, which is what hb_netmgr did
# from four call sites (N2). Only components/qareen/interfaces/ may touch the
# driver; everything else asks the arbiter.
radio:
	@bad=$$(grep -rn -E "esp_wifi_[a-z_]+\(" ../../components --include=*.c | grep -v "/interfaces/"); \
	if [ -n "$$bad" ]; then \
	  echo "radio: the radio has one owner, and this file is not it:"; echo "$$bad"; exit 1; \
	fi; echo "radio: every esp_wifi call goes through the interface layer"

# A pin belongs to the board. Only the HAL layer may configure or drive one; a
# feature asks for a role and gets a refusal with the holder's name (N1).
pin:
	@bad=$$(grep -rn -E "(^|[^_[:alnum:]])(gpio|ledc)_[a-z_]+\(" ../../components --include=*.c | grep -v "/interfaces/"); \
	if [ -n "$$bad" ]; then \
	  echo "pin: a pin belongs to the board, and this file is not the board:"; echo "$$bad"; exit 1; \
	fi; echo "pin: no pin or LEDC channel is touched outside the HAL"

# The arrival on both panels, drawn through the real draw path and compared pixel for
# pixel to the same beats built from the header in Python. It is in the gate rather than
# beside it: a beat that draws the wrong rows still looks like a ghost, and the only thing
# that tells them apart is the table.
bootanim-check: render
	@python3 check_bootanim.py

# The only target that writes host/render/frames.sha256, and it is never run by CI. It prints every frame it
# accepted with the digest it had and the digest it now has, so a reflexive acceptance leaves a trail; the commit
# message carries the reason. The comparing form is `make sweep`.
frames-accept:
	@$(MAKE) -s sweep HB_ACCEPT=1

# The mynet frame is rendered with a token the device's own verifier accepts, and the mint that writes it is
# gitignored: on a clean checkout the sweep found no mint, the page drew a refusal where the frame is about the
# answer, and the scope line it logged made the render exit 6. It was green here only because an earlier applayer
# run had left the binary behind, and red in CI, which is the same defect the other way round. The sweep builds
# what it runs.
token-mint:
	@$(MAKE) --no-print-directory -C ../tests token-mint

# A9: the sweep prefers render-crypto and this target did not depend on it, so `make sweep` measured whatever binary
# was last built by hand. A cap raised in a header, an app added to the registry - none of it reached the binary the
# frames came from, and the sweep reported two pages missing that a rebuilt binary draws. The comment above says the
# sweep builds what it runs; it did not, and now it does.
sweep: render render-crypto warn radio pin token-mint
	@./sweep.sh

clean:
	rm -rf obj render

-include $(OBJ:.o=.d)

# Q232: the layout target that stood here asserted three boards from a hand-written list while the
# product has six manifests, missed cardputer and t-display-s3, and named t-watch-s3, which sweep.sh's
# own header records as removed. It was the second hand-written board list in the tree and the sweep is
# the argument for one derived list, so it is deleted rather than repaired: the sweep renders every
# board and checks every frame. The half of Q232 that stands is hb_caps_active(), which now refuses an
# id it does not recognise instead of rendering a t-deck frame under the caller's name.

# Q239: the layout target stood here and wrote frames outside the sweep - it left /tmp/lay-*.ppm and
# .json for boards it never rendered, and it was how safe-s3.json came to contain a cardputer frame. The
# sweep is the only path that writes frames: it clears the directory per board, checks the render status
# and passes --board on every frame. Deleted, not repaired.

# say anything about.
# Q232: this loop named three boards while the capability table has six, and the comment above it said
# every panel we claim. It missed cardputer and t-display-s3, and it named t-watch-s3, which has no
# manifest. The list is derived from the manifests now, so a board added to the product is asserted by
# construction rather than by someone remembering to edit this line.
