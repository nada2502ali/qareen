#!/bin/bash
# The three tools the pipeline was proved on, or an exit that names what is missing.
#
# This script installs nothing. The toolchain is about 2.6 GB (Joern 4.0.703 is 1.8 GB of it),
# it needs the network once, and a build step that silently downloads a gigabyte is a build step
# nobody can reproduce. Pinned versions are the ones the graph was proved on: a different Joern
# or a different graphify produces a different graph, and a graph that changes shape without the
# code changing is worse than no graph, because it trains everyone to ignore the diff.
set -uo pipefail

JOERN_VERSION=4.0.703
JDK_MAJOR=17
GRAPHIFY_VERSION=0.9.110

# No sandbox defaults: a path that exists on one machine and nowhere else is how a check starts
# passing for the wrong reason. Every one of these is an explicit export (see README.md).
JOERN=${JOERN:-}
GV=${GV:-}
missing=0

fail() { echo "graph: $*" >&2; missing=1; }

# 1. Joern, at the pinned version.
if [ ! -x "$JOERN/joern-parse" ]; then
    fail "joern $JOERN_VERSION not found: JOERN is ${JOERN:-unset} (set it to the joern-cli directory holding joern-parse)"
elif ! ls "$JOERN"/lib/*-"$JOERN_VERSION".jar >/dev/null 2>&1; then
    # joern-parse has no --version flag: on 4.0.703 it answers "Error: Unknown option --version", so the
    # probe that asked it for one failed a correct install and reported the toolchain as not provisioned.
    # The version is in the jar names the distribution ships, which is the same fact without a flag.
    fail "joern at $JOERN is not $JOERN_VERSION: no lib/*-$JOERN_VERSION.jar (found $(ls "$JOERN"/lib/io.joern.*.jar 2>/dev/null | head -1 | xargs -r -n1 basename))"
fi

# 2. A JDK 17. Joern 4 refuses older ones, so a box with only Java 11 must say so here rather
#    than fail inside joern-parse with a stack trace nobody reads.
if [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/java" ]; then
    jver=$("$JAVA_HOME/bin/java" -version 2>&1 | sed -n 's/.*version "\([0-9]*\).*/\1/p' | head -1)
else
    jver=$(java -version 2>&1 | sed -n 's/.*version "\([0-9]*\).*/\1/p' | head -1)
fi
if [ -z "${jver:-}" ] || [ "$jver" -lt "$JDK_MAJOR" ]; then
    fail "JDK $JDK_MAJOR required, found ${jver:-none} (set JAVA_HOME to a JDK $JDK_MAJOR)"
fi

# 3. graphify, pinned.
if [ ! -x "$GV" ]; then
    fail "graphify $GRAPHIFY_VERSION not found: GV is ${GV:-unset} (set it to the graphify executable)"
elif ! "$GV" --version 2>&1 | grep -q "$GRAPHIFY_VERSION"; then
    fail "graphify at $GV is not $GRAPHIFY_VERSION: $("$GV" --version 2>&1 | head -1)"
fi

# 4. The one call the pipeline must never make. `graphify extract` is the LLM path: it is
#    non-deterministic and needs the network, and its help text advertises it for CI.
HERE=$(cd "$(dirname "$0")" && pwd)
if grep -rn --include='*.sh' --include='*.py' --exclude=check-tools.sh \
        'graphify[[:space:]]\+extract' "$HERE" >/dev/null 2>&1; then
    fail "the pipeline calls 'graphify extract', which is the non-deterministic path; use 'update'"
fi

if [ "$missing" -ne 0 ]; then
    cat >&2 <<EOF

graph: the toolchain is not provisioned. It needs the network once, about 2.6 GB:

  joern $JOERN_VERSION (1.8 GB)   https://github.com/joernio/joern/releases
      unzip into \$HOME/joern, export JOERN=\$HOME/joern/joern-cli
  JDK $JDK_MAJOR                     apt install openjdk-$JDK_MAJOR-jdk  (or a rootless tarball)
      export JAVA_HOME=/path/to/jdk-$JDK_MAJOR
  graphify $GRAPHIFY_VERSION    python3 -m venv \$HOME/.venvs/graph \\
      && \$HOME/.venvs/graph/bin/pip install graphifyy==$GRAPHIFY_VERSION
      export GV=\$HOME/.venvs/graph/bin/graphify

Nothing is installed by this build. A graph built by a different version is a different graph.
EOF
    exit 2
fi
echo "graph: joern $JOERN_VERSION, JDK $JDK_MAJOR, graphify $GRAPHIFY_VERSION"
