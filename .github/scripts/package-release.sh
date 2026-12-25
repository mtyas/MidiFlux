#!/usr/bin/env bash
# Gets the downloads of a GitHub release ready.
#   package-release.sh check-tag <tag>                      the tag must be the version in CMakeLists.txt
#   package-release.sh pack <plugin> <tag> <builds> <out>   one checked zip per system, named with the tag
# <builds> is where actions/download-artifact put the build jobs' files, one folder per system.
set -euo pipefail

die() { echo "::error::$*"; exit 1; }

check_tag() {
  local version
  version="$(sed -nE 's/^project\([A-Za-z0-9_]+ VERSION ([0-9.]+).*/\1/p' CMakeLists.txt | head -n 1)"
  [ -n "$version" ] || die "no version found in CMakeLists.txt"
  # The plugin tells hosts the version in CMakeLists.txt, so the two have to agree
  [ "$1" = "v$version" ] || die "the tag is $1, but CMakeLists.txt says $version: change project(... VERSION ...), then tag again"
  echo "version $version"
}

pack() {
  local plugin=$1 tag=$2 builds=$3 out=$4 platform zip folder names want
  mkdir -p "$out"
  out="$(cd "$out" && pwd)"
  for platform in Windows macOS-Universal Linux-x64; do
    zip="$out/$plugin-$tag-$platform.zip"
    rm -f "$zip"
    [ -d "$builds/$plugin-$platform" ] || die "no build for $platform"
    if [ "$platform" = Windows ]; then
      # The Windows job uploads loose files, the others a zip that keeps the executable permission
      folder="$(find "$builds/$plugin-$platform" -name "$plugin.vst3" -prune -print | head -n 1)"
      [ -n "$folder" ] || die "no $plugin.vst3 in the Windows build"
      (cd "$(dirname "$folder")" && zip -qr "$zip" .)
      want=("$plugin.vst3/" "$plugin.clap" "$plugin.exe")
    else
      folder="$(find "$builds/$plugin-$platform" -type f -name "$plugin-$platform.zip" | head -n 1)"
      [ -n "$folder" ] || die "no zip in the $platform build"
      cp "$folder" "$zip"
      if [ "$platform" = macOS-Universal ]; then want=("$plugin.vst3/" "$plugin.clap/" "$plugin.component/" "$plugin.app/")
      else want=("$plugin.vst3/" "$plugin.clap" "$plugin"); fi
    fi
    # The build jobs go on when a file is missing, so look before publishing
    names="$(unzip -Z1 "$zip")"
    for w in "${want[@]}"; do
      case "$w" in
        */) grep -q "^$w." <<< "$names" || die "$w is missing from $(basename "$zip")" ;;
        *)  grep -qx "$w" <<< "$names" || die "$w is missing from $(basename "$zip")" ;;
      esac
    done
    echo "$(basename "$zip"): ${want[*]}"
  done
}

case "${1:-}" in
  check-tag) check_tag "$2" ;;
  pack) pack "$2" "$3" "$4" "$5" ;;
  *) die "usage: package-release.sh check-tag <tag> | pack <plugin> <tag> <builds> <out>" ;;
esac
