#!/usr/bin/env bash
# Did the device build write the file the gate reads, and if not, where did it write it?
#
# Q811: the build step was green twice while build/compile_commands.json was absent both times. A step that
# succeeds without producing the artifact it exists for is the same defect as a plant whose edit matched
# nothing, so the artifact is asserted here, at the step that is supposed to make it, and the failure says
# both things a reader needs: whether the file the gate reads is there, and where a compile_commands.json
# actually is. A -B path, a project preset, or an IDF build that lands under a subdirectory all put it
# somewhere else, and in that case the fix is the path the gate reads rather than the flag that was set.
set -u
want=build/compile_commands.json
if [ -f "$want" ]; then
    printf 'device-artifact: %s is there (%s bytes), which is what check_device_compile reads\n' "$want" "$(wc -c < "$want")"
    exit 0
fi
printf 'device-artifact: %s is NOT there\n' "$want"
found=$(find . -name compile_commands.json -not -path './.git/*' 2>/dev/null | head -10)
if [ -n "$found" ]; then
    printf 'device-artifact: a compile_commands.json exists elsewhere in the tree:\n'
    printf '  %s\n' $found
    printf 'device-artifact: the gate reads %s, so either the build must write it there or the gate must read where it is\n' "$want"
else
    printf 'device-artifact: no compile_commands.json anywhere in the tree after the build\n'
fi
printf 'device-artifact: what the build did write, first 30 entries of build/:\n'
ls -la build 2>/dev/null | head -30 || printf '  build/ does not exist\n'
if [ -f build/CMakeCache.txt ]; then
    printf 'device-artifact: the cache entry, which a later set() could have turned off:\n'
    grep -n "CMAKE_EXPORT_COMPILE_COMMANDS" build/CMakeCache.txt || printf '  not in the cache at all\n'
fi
exit 1
