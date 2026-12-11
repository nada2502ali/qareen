#!/usr/bin/env bash
# Builds the sim's modules: one WebAssembly module per board, from this tree.
#
# Why this script exists at all: the five modules under site/sim/ are builds of this firmware, but no recipe in the
# tree produced them, they carry no commit id, and no file defined the exports site/sim.js calls. A module that
# cannot name the tree it came from is the defect. This script compiles the harness (the same sources the native
# renderer and the gates read) plus sim/qareen_sim.c, bakes the commit id in, and writes one module per board.
#
# Usage:
#   ./sim/build.sh                 # every board
#   ./sim/build.sh cardputer       # one board
#   ./sim/build.sh "t-deck t-embed"
#
# Needs emscripten on PATH. If it is not, EMSDK is sourced from $EMSDK, or from ../emsdk beside this checkout.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

if ! command -v emcc >/dev/null 2>&1; then
    for cand in "${EMSDK:-}" "$root/../emsdk" "$HOME/emsdk"; do
        if [ -n "$cand" ] && [ -f "$cand/emsdk_env.sh" ]; then
            # shellcheck disable=SC1090
            . "$cand/emsdk_env.sh" >/dev/null 2>&1
            break
        fi
    done
fi
if ! command -v emcc >/dev/null 2>&1; then
    echo "build.sh: no emcc on PATH, and no emsdk found (set EMSDK to the directory holding emsdk_env.sh)" >&2
    exit 2
fi

# The source and include lists are the Makefile's, not a second copy of them: a list that can drift is a module
# built from a different tree than the one the gates read.
src=$(make -s -C host/render print-module-src | sed -n 's/^SRC //p')
incs=$(make -s -C host/render print-module-src | sed -n 's/^INCS //p')
if [ -z "$src" ] || [ -z "$incs" ]; then
    echo "build.sh: host/render/Makefile did not answer with its source and include lists" >&2
    exit 2
fi

# The commit this module comes from, and whether the tree was dirty when it was built. Both are baked in, so a
# module can always answer what it is: qareen_build() returns this string.
id=$(git rev-parse --short=12 HEAD 2>/dev/null || echo unknown)
# Q707: the stamp says which commit the module is a build of, and a module built from a tree with changes in it is not a
# build of any commit. It used to say so by appending -dirty and shipping anyway, which is how 8334faec720e-dirty reached
# the published site: this script's own outputs under site/sim make the tree dirty, so the second build in a row was always
# stamped dirty and committed with the rest. Two things, separated: a tree dirty only in the paths this script writes is not
# a dirty build and is stamped clean; a tree dirty anywhere the module is built from is refused, naming the files.
own_outputs=":(exclude)site/sim"
dirty=$(git status --porcelain -- . "$own_outputs" 2>/dev/null)
if [ -n "$dirty" ]; then
    {
        echo "build.sh: refusing to build - this tree has changes the module would be built from:"
        printf '%s\n' "$dirty" | sed 's/^/  /'
        echo "  A module built here would claim to be $id and would not be. Commit, stash, or build from a clean worktree."
        echo "  Only site/sim, the files this script writes, is allowed to be modified."
    } >&2
    exit 2
fi

# The native renderer's main() is not the module's entry point; sim/qareen_sim.c is. Everything else is shared, so
# the module and the frames the gates check come from the same objects' sources.
sources=""
for f in $src; do
    case "$f" in
        main_render.c|*/main_render.c) continue ;;
    esac
    sources="$sources $f"
done

boards=${1:-t-embed-cc1101 t-embed t-display-s3 t-deck cardputer}

mkdir -p site/sim
cd host/render
for b in $boards; do
    echo "build.sh: $b from $id"
    # -DHB_HOST_BUILD: the harness's own HAL, the same one every frame the gates read is drawn through.
    # --no-entry: a module has no main(); the exports are the interface.
    # -sALLOW_MEMORY_GROWTH: the toolkit's pools are sized at run time, and a fixed heap fails on the wide boards.
    # -sSINGLE_FILE: one .js per board, the shape the site loads. A sibling .wasm is a second request and a second
    # thing that can be missing from a deploy, and the page names one file.
    emcc $sources ../../sim/qareen_sim.c $incs \
        -O1 -DHB_HOST_BUILD -DHB_PIN_TIMER -DQAREEN_SIM_TRACE -DLV_CONF_INCLUDE_SIMPLE \
        -DHB_SIM_BOARD="\"$b\"" -DQAREEN_BUILD_ID="\"$id\"" \
        --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createQareen \
        -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 -sSINGLE_FILE=1 \
        -sEXPORTED_FUNCTIONS=_qareen_fb,_qareen_tick,_qareen_page,_qareen_boot,_qareen_init,_qareen_hold,_qareen_key,_qareen_key_down,_qareen_key_up,_qareen_user_key,_qareen_build \
        -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPU8 \
        -o ../../site/sim/"$b".js
done
echo "build.sh: wrote $(echo $boards | wc -w) module(s) to site/sim/"
