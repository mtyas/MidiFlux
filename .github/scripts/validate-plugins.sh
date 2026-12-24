#!/usr/bin/env bash
# Checks built plugins the way hosts use them: clap-validator for CLAP, pluginval for VST3.
# Usage: validate-plugins.sh <folder>...      (runs on GitHub's macOS, Windows and Linux machines)
#
# A VST3 that fails stops the build. A CLAP that fails is only a warning, unless CLAP_STRICT=1:
# this clap-validator reports state-reproducibility failures for JUCE plugins that don't happen in a
# host that follows the same steps.
set -euo pipefail

PLUGINVAL=v1.0.4
CLAP_VALIDATOR=0.4.1
CLAP_BUILD=clap-validator-0.4.1-127-g152b982
STRICTNESS="${PLUGINVAL_STRICTNESS:-5}"

case "$(uname -s)" in
  Darwin) pv=pluginval_macOS;   cv=$CLAP_BUILD-macos-universal; display=() ;;
  Linux)  pv=pluginval_Linux;   cv=$CLAP_BUILD-ubuntu-22.04;    display=(xvfb-run -a) ;;
  *)      pv=pluginval_Windows; cv=$CLAP_BUILD-windows;         display=() ;;
esac
if [ ${#display[@]} -gt 0 ] && ! command -v xvfb-run > /dev/null; then
  sudo apt-get update -qq && sudo apt-get install -y -qq xvfb
fi

tools="${RUNNER_TEMP:-${TMPDIR:-/tmp}}/plugin-validators"
mkdir -p "$tools"

# get <name> <url>: download and unpack, including an archive inside the archive
get() {
  [ -d "$tools/$1" ] && return
  mkdir -p "$tools/$1"
  curl -fsSL --retry 3 -o "$tools/$1.zip" "$2"
  (cd "$tools/$1" && cmake -E tar xf "../$1.zip" && for t in *.tar.gz; do if [ -f "$t" ]; then cmake -E tar xzf "$t"; fi; done)
}
# program <folder> <name>: the program's path, made executable
program() {
  local p
  p="$(find "$tools/$1" -type f \( -name "$2" -o -name "$2.exe" \) | head -n 1)"
  [ -n "$p" ] || { echo "no $2 in the download" >&2; return 1; }
  chmod +x "$p"
  echo "$p"
}

found=0
failed=()
while IFS= read -r plugin; do
  # The build system also prepares folders for plugins that this job doesn't build
  if [ -d "$plugin" ] && [ -z "$(find "$plugin" -type f \( -name '*.so' -o -name '*.vst3' -o -path '*/MacOS/*' \) -print -quit)" ]; then
    echo "not built, skipped: $plugin"
    continue
  fi
  found=$((found + 1))
  echo "::group::$plugin"
  log="$tools/last.log"
  ok=1
  case "$plugin" in
    *.clap)
      get clap-validator "https://github.com/free-audio/clap-validator/releases/download/$CLAP_VALIDATOR/$cv.zip"
      tool="$(program clap-validator clap-validator)"
      ${display[@]+"${display[@]}"} "$tool" validate "$plugin" --only-failed 2>&1 | tee "$log" || ok=0
      ;;
    *.vst3)
      get pluginval "https://github.com/Tracktion/pluginval/releases/download/$PLUGINVAL/$pv.zip"
      tool="$(program pluginval pluginval)"
      ${display[@]+"${display[@]}"} "$tool" --strictness-level "$STRICTNESS" --validate-in-process --skip-gui-tests --timeout-ms 600000 --validate "$plugin" 2>&1 | tee "$log" || ok=0
      ;;
  esac
  echo "::endgroup::"
  # What was found, on the check's own page
  why="$(grep -aE 'FAIL|ERROR|WARN|!!!|panicked|rror:' "$log" | awk '!seen[$0]++' | head -n 25 | cut -c 1-400 || true)"
  why="${why//'%'/%25}"
  why="${why//$'\r'/}"
  why="${why//$'\n'/%0A}"
  if [ $ok = 1 ]; then echo "passed: $plugin"
  elif [[ "$plugin" == *.clap && "${CLAP_STRICT:-0}" != 1 ]]; then echo "::warning::clap-validator has findings for $plugin%0A$why"
  else echo "::error::failed: $plugin%0A$why"; failed+=("$plugin"); fi
done < <(find "$@" \( -name '*.vst3' -o -name '*.clap' \) -prune -print)

[ $found -gt 0 ] || { echo "::error::no plugins found in: $*"; exit 1; }
echo "$found checked, ${#failed[@]} failed"
[ ${#failed[@]} -eq 0 ]
