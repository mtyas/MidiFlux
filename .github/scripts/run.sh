#!/usr/bin/env bash
# Runs a command. If it fails, the lines that say why are shown on the check's own page, which can be
# read without opening the log. Usage: run.sh <command> [arguments]
set -uo pipefail
log="$(mktemp)"
"$@" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}
[ "$status" = 0 ] && exit 0

# Ninja and make stop at the first error: go on, so that every error is seen at once
if [ "$1 ${2:-}" = "cmake --build" ] && [[ " $* " != *" -- "* ]]; then
  if [ -f "$3/build.ninja" ]; then "$@" -- -k 0 2>&1 | tee -a "$log"
  elif [ -f "$3/Makefile" ]; then "$@" -- -k 2>&1 | tee -a "$log"; fi
fi

why="$(grep -aE '(^|[^a-z])(fatal )?error( [A-Z]+[0-9]+|\[E[0-9]+\])?:|undefined reference|undefined symbol|multiple definition|unresolved external|Assertion|(^|[^A-Za-z])FAIL(ED|URE)?([^A-Za-z]|$)|^ *!!' "$log" | awk '!seen[$0]++' | head -n 25 | cut -c 1-400 || true)"
[ -n "$why" ] || why="$(tail -n 8 "$log" | cut -c 1-400)"
message="exit code $status: $*"$'\n'"$why"
message="${message//'%'/%25}"
message="${message//$'\r'/}"
echo "::error::${message//$'\n'/%0A}"
exit 1
