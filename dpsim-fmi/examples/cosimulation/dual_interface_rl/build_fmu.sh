#!/usr/bin/env bash
set -euo pipefail
case_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$case_dir/../../../../" && pwd)"
build_dir="${1:-$repo/build-fmi-cosim/dual-interface-rl-fmu}"
mkdir -p "$build_dir"
build_dir="$(cd "$build_dir" && pwd)"
staging="$build_dir/ThreePhaseRL.fmutmp"
case "$(uname -s):$(uname -m)" in
  Linux:x86_64) platform="x86_64-linux"; extension="so"; link_flag="-shared" ;;
  Linux:aarch64|Linux:arm64) platform="aarch64-linux"; extension="so"; link_flag="-shared" ;;
  Darwin:arm64|Darwin:aarch64) platform="aarch64-darwin"; extension="dylib"; link_flag="-dynamiclib" ;;
  Darwin:x86_64) platform="x86_64-darwin"; extension="dylib"; link_flag="-dynamiclib" ;;
  *) echo "Unsupported FMU host: $(uname -s) $(uname -m)" >&2; exit 1 ;;
esac
mkdir -p "$staging/binaries/$platform"
cp "$case_dir/sources/modelDescription.xml" "$staging/modelDescription.xml"
c++ -std=c++17 -O2 -fPIC "$link_flag" \
  -I"$repo/dpsim-fmi/third_party/fmi3" \
  "$case_dir/sources/ThreePhaseRL.cpp" \
  -o "$staging/binaries/$platform/ThreePhaseRL.$extension"
rm -f "$build_dir/ThreePhaseRL.fmu"
(cd "$staging" && zip -qr "$build_dir/ThreePhaseRL.fmu" .)
rm -rf "$staging"
printf '%s\n' "$build_dir/ThreePhaseRL.fmu"
