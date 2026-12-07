# Qareen fuzz / test-adequacy kit (host, no root)

Everything here ran on Ubuntu 22.04 with gcc 11 and clang 14.

## Toolchain without root
    mkdir -p /tmp/debs /tmp/llvmroot && cd /tmp/debs
    mkdir -p /tmp/apt/{lists,state,etc,cache,empty}
    printf 'deb http://archive.ubuntu.com/ubuntu jammy main universe\n' > /tmp/apt/etc/sources.list
    AOPT="-o Dir::State=/tmp/apt/state -o Dir::State::lists=/tmp/apt/lists -o Dir::Cache=/tmp/apt/cache -o Dir::Etc::sourcelist=/tmp/apt/etc/sources.list -o Dir::Etc::sourceparts=/tmp/apt/empty -o APT::Sandbox::User=$USER"
    apt-get $AOPT update
    apt-get $AOPT download clang-14 libclang-cpp14 libllvm14 libclang-common-14-dev libclang1-14
    for d in *.deb; do dpkg -x "$d" /tmp/llvmroot; done
    export LD_LIBRARY_PATH=/tmp/llvmroot/usr/lib/x86_64-linux-gnu
    /tmp/llvmroot/usr/bin/clang-14 --version
    pip3 install --user universalmutator gcovr

## Targets
- rsn_fuzz.c: libFuzzer harness for hb_rsn_parse. Build:
      clang-14 -g -O1 -fsanitize=fuzzer,address,undefined -I<core> rsn_fuzz.c <core>/hb_rsn.c -o rsn_fuzz
      ./rsn_fuzz corpus/rsn -max_total_time=60 -max_len=512 -use_value_profile=1
- proto_fuzz.c: libFuzzer harness for hb_proto_decode (IR pulse trains).
- prop_roundtrip.c: property test, hb_proto_encode then hb_proto_decode must return the same bits and bit count.
- mutants.py: mutation run with an object-code + gcov reachability filter, so equivalent mutants do not inflate the score.

## Per-commit budget measured on one core
- libFuzzer, 60 s per target: 22M execs (hb_rsn_parse), 36M execs (hb_proto_decode).
- mutants.py on one 150-line header: about 20 s wall.
- gcov branch coverage of the host tests: about 2 s.

## CBMC on the gate (no root)
    cd /tmp/cbmc
    AOPT="-o Dir::State=/tmp/apt/state -o Dir::State::lists=/tmp/apt/lists -o Dir::Cache=/tmp/apt/cache -o Dir::Etc::sourcelist=/tmp/apt/etc/sources.list -o Dir::Etc::sourceparts=/tmp/apt/empty -o APT::Sandbox::User=$USER"
    apt-get $AOPT download cbmc minisat
    for d in *.deb; do dpkg -x "$d" /tmp/cbmc/root; done
    export PATH=/tmp/cbmc/root/usr/bin:$PATH LD_LIBRARY_PATH=/tmp/cbmc/root/usr/lib
    cbmc cbmc/gate_proof.c -I<core> --function main --unwind 12          # 0.34 s, 12 of 12 SUCCESS
    cbmc cbmc/gate_symbolic.c -I<core> --function main --unwind 64       # 0.81 s, any refused class
    cbmc cbmc/radio.c -I<core> --function main                           # 0.06 s, RADIO_TX always refused

## CBMC on the fill (hb_gate_check_target, tip 75412d8)
    # from the tree root, CORE=components/qareen/src/core
    cbmc cbmc/fill/fill_proof.c $CORE/hb_gate.c cbmc/fill/stubs.c \
         -I$CORE -Icbmc/fill/stub -DHB_HOST_BUILD --function main --unwind 4     # 0.8 s, F1-F4 SUCCESS
    cbmc cbmc/fill/gate_tip.c -I$CORE --function main --unwind 64               # 1.0 s, P1/P4/P5/P9 SUCCESS
    cbmc cbmc/fill/w3.c $CORE/hb_gate.c cbmc/fill/stubs.c \
         -I$CORE -Icbmc/fill/stub -DHB_HOST_BUILD --function main --unwind 4     # W3 fails: ALLOW reachable with HB_BOOT_UNCHECKED
stubs.c models hb_token_verify, hb_token_covers, hb_crypto_verify_msg, the clock, the log and events; everything else is the real code, with hb_scope.c included so the harness can read s_scope.
