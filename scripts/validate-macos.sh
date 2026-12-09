#!/usr/bin/env bash
# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Validate a macOS build of INFINUITAR Classic:
#   1. Steinberg's VST3 validator on the .vst3 bundle.
#   2. Install the .component into ~/Library/Audio/Plug-Ins/Components
#      (replacing any older copy), with the VST3 bundle embedded rather than symlinked.
#   3. auval -v aufx InfC DaHy.
# Exits non-zero on any failure.
#
# Usage: scripts/validate-macos.sh <build-dir> [Release|Debug]
#   e.g. scripts/validate-macos.sh build/macos-release
#        scripts/validate-macos.sh build/macos-dev
# Without a configuration it uses Release if that was built, otherwise Debug.

set -euo pipefail

usage() { echo "usage: $0 <build-dir> [Release|Debug]" >&2; exit 2; }
fail() { echo "validate-macos: $*" >&2; exit 1; }

[ $# -ge 1 ] && [ $# -le 2 ] || usage
build_dir=${1%/}
config=${2:-}
[ -d "$build_dir" ] || fail "no such build directory: $build_dir"

if [ -z "$config" ]; then
  for c in Release Debug; do
    if [ -d "$build_dir/VST3/$c/INFINUITAR Classic.vst3" ]; then config=$c; break; fi
  done
  [ -n "$config" ] || fail "no VST3/Release or VST3/Debug bundle under $build_dir (did the build run?)"
fi

name="INFINUITAR Classic"
vst3="$build_dir/VST3/$config/$name.vst3"
component="$build_dir/VST3/$config/$name.component"
validator="$build_dir/bin/$config/validator"

[ -d "$vst3" ] || fail "missing $vst3"
[ -d "$component" ] || fail "missing $component"
[ -x "$validator" ] || fail "missing validator executable $validator"

echo "== VST3 validator ($config): $vst3"
"$validator" "$vst3" || fail "VST3 validator failed"

# auval is a protected system binary: it can't preload the ASan runtime, so an
# ASan-instrumented component aborts on load ("Interceptors are not working").
# Don't install such a build (no DAW could load it either); auval runs on macos-release.
# Capture otool's output first: under pipefail, grep -q exiting early can SIGPIPE otool.
linked=$(otool -L "$component/Contents/MacOS/$name") || fail "otool -L failed on $component"
if grep -q 'libclang_rt\.asan' <<<"$linked"; then
  echo "== SKIPPED install + auval: $component is built with AddressSanitizer."
  echo "== VST3 validation passed ($config); run auval on a non-sanitized build (macos-release)."
  exit 0
fi

components_dir="$HOME/Library/Audio/Plug-Ins/Components"
installed="$components_dir/$name.component"
echo "== Installing $installed"
mkdir -p "$components_dir"
rm -rf "$installed"
ditto "$component" "$installed"
# The build links Contents/Resources/plugin.vst3 to the build tree; embed a real copy instead.
rm -rf "$installed/Contents/Resources/plugin.vst3"
ditto "$vst3" "$installed/Contents/Resources/plugin.vst3"
codesign --force --sign - "$installed"

killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "== auval -v aufx InfC DaHy"
log=$(mktemp -t infinuitar-auval)
trap 'rm -f "$log"' EXIT
status=0
auval -v aufx InfC DaHy 2>&1 | tee "$log" || status=$?
[ "$status" -eq 0 ] || fail "auval exited with status $status"
grep -q "AU VALIDATION SUCCEEDED" "$log" || fail "auval did not report AU VALIDATION SUCCEEDED"

echo "== All validation passed ($config)"
