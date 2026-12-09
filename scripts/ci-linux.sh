#!/usr/bin/env bash
# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Linux build and verification for INFINUITAR Classic. Used by the CI linux job and as
# the entrypoint of docker/linux.Dockerfile, so both run the same steps.
#
# Usage: scripts/ci-linux.sh [stage...]
# Stages, run in the order given (default: release validator pluginval asan):
#   release    cmake/build/ctest with the linux-release preset
#   validator  Steinberg's VST3 validator on the release bundle
#   pluginval  pluginval --strictness-level 5 on the release bundle
#              (pluginval on PATH, or set PLUGINVAL=/path/to/pluginval)
#   asan       cmake/build/ctest with the linux-asan preset (ASan + UBSan), then the
#              validator on the ASan bundle
#   package    tar the release bundle into
#              build/INFINUITAR-Classic-<version>-linux-<arch>.tar.gz
# Exits non-zero on the first failure.

set -euo pipefail

cd "$(dirname "$0")/.."

name="INFINUITAR Classic"
# UBSan only reports by default; make any finding fail the run.
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1

fail() { echo "ci-linux: $*" >&2; exit 1; }
banner() { echo; echo "==== $* ===="; }

bundle_of() { echo "build/$1/VST3/$2/$name.vst3"; }
validator_of() { echo "build/$1/bin/$2/validator"; }

stage_release() {
  banner "linux-release: configure, build, test"
  cmake --preset linux-release
  cmake --build --preset linux-release
  ctest --preset linux-release
}

stage_validator() {
  local vst3 validator
  vst3=$(bundle_of linux-release Release)
  validator=$(validator_of linux-release Release)
  [ -d "$vst3" ] || fail "missing $vst3 (run the release stage first)"
  [ -x "$validator" ] || fail "missing validator executable $validator"
  banner "VST3 validator: $vst3"
  "$validator" "$vst3"
}

stage_pluginval() {
  local vst3 pluginval
  vst3=$(bundle_of linux-release Release)
  [ -d "$vst3" ] || fail "missing $vst3 (run the release stage first)"
  pluginval=${PLUGINVAL:-$(command -v pluginval || true)}
  [ -n "$pluginval" ] && [ -x "$pluginval" ] || fail "pluginval not found (put it on PATH or set PLUGINVAL)"
  banner "pluginval --strictness-level 5: $vst3"
  # The plug-in has no editor, so there are no GUI tests to run.
  "$pluginval" --strictness-level 5 --skip-gui-tests --validate "$vst3"
}

stage_asan() {
  local vst3 validator
  banner "linux-asan: configure, build, test (ASan + UBSan, leak detection on)"
  cmake --preset linux-asan
  cmake --build --preset linux-asan
  ctest --preset linux-asan
  # The preset sets SMTG_RUN_VST_VALIDATOR=OFF. With it ON, the SDK runs `validator
  # -selftest` after linking the validator, and LeakSanitizer fails the build on the SDK's
  # self-test registry (never freed; SDK code, not ours). The validator still runs on the
  # plug-in here, with leak detection on: that run is leak-free.
  vst3=$(bundle_of linux-asan Debug)
  validator=$(validator_of linux-asan Debug)
  [ -d "$vst3" ] || fail "missing $vst3"
  [ -x "$validator" ] || fail "missing validator executable $validator"
  banner "VST3 validator (ASan + UBSan build): $vst3"
  "$validator" "$vst3"
}

stage_package() {
  local vst3 version arch tarball list f
  vst3=$(bundle_of linux-release Release)
  [ -d "$vst3" ] || fail "missing $vst3 (run the release stage first)"
  version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' build/linux-release/CMakeCache.txt)
  [ -n "$version" ] || fail "could not read CMAKE_PROJECT_VERSION from build/linux-release/CMakeCache.txt"
  arch=$(uname -m)
  tarball="build/INFINUITAR-Classic-$version-linux-$arch.tar.gz"
  banner "package: $tarball"
  rm -f "$tarball"
  tar -czf "$tarball" -C "$(dirname "$vst3")" --owner=0 --group=0 "$name.vst3"
  tar -tzvf "$tarball"
  # The license texts the bundle must carry (src/plugin/CMakeLists.txt).
  list=$(tar -tzf "$tarball")
  for f in LICENSE THIRD_PARTY_NOTICES.md AudioUnitSDK-LICENSE.txt; do
    grep -qx "$name.vst3/Contents/Resources/$f" <<<"$list" \
      || fail "$tarball lacks $name.vst3/Contents/Resources/$f"
  done
  ls -l "$tarball"
}

stages=("$@")
[ ${#stages[@]} -gt 0 ] || stages=(release validator pluginval asan)
for s in "${stages[@]}"; do
  case "$s" in
    release|validator|pluginval|asan|package) ;;
    *) echo "usage: $0 [release|validator|pluginval|asan|package]..." >&2; exit 2 ;;
  esac
done

echo "ci-linux: $(uname -m), $(cmake --version | head -1), $(g++ --version | head -1)"
for s in "${stages[@]}"; do
  "stage_$s"
done
banner "ci-linux: all stages passed (${stages[*]})"
