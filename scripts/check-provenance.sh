#!/usr/bin/env bash
# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Fails (non-zero) if any tracked file looks like a Steinberg VST2 SDK file or
# carries a forbidden copyright line. Scans tracked files only, outside
# extern/ and build*/, excluding docs/superpowers/ and this script.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
export LC_ALL=C
fail=0
self="scripts/check-provenance.sh"
files=()
# -z and core.quotepath=off: every path verbatim (spaces, newlines, non-ASCII).
while IFS= read -r -d '' f; do
  case "$f" in
    extern/*|build*/*|docs/superpowers/*|"$self") continue ;;
  esac
  files+=("$f")
done < <(git -c core.quotepath=off ls-files -z)

banned='^(aeffect\.h|aeffectx\.h|audioeffect\.h|audioeffect\.cpp|audioeffectx\.h|audioeffectx\.cpp|aeffeditor\.h|vstplugmain\.cpp|vstfxstore\.h)$'
for f in ${files[@]+"${files[@]}"}; do
  base=$(basename "$f" | tr 'A-Z' 'a-z')
  lower=$(printf '%s' "$f" | tr 'A-Z' 'a-z')
  if [[ "$base" =~ $banned ]] || [[ "$lower" == *vstgui* ]] || [[ "$lower" == *pluginterfaces/vst2.x* ]]; then
    echo "FORBIDDEN PATH: $f"; fail=1
  fi
done
# scan_text <label> <pattern> [grep mode]: grep exits 0 (match), 1 (no match) or 2 (error).
# The mode is -F (fixed string, the default) or -iE (case-insensitive extended regex).
# An error means files went unscanned, so it fails loudly rather than passing.
scan_text() {
  local label=$1 pattern=$2 mode=${3:--F} out status=0
  out=$(grep -al $mode -- "$pattern" "${files[@]}") || status=$?
  if [ $status -gt 1 ]; then
    echo "ERROR: grep failed (exit $status) scanning for '$pattern'" >&2; exit 2
  fi
  if [ -n "$out" ]; then
    while IFS= read -r f; do echo "FORBIDDEN TEXT ($label): $f"; done <<<"$out"
    fail=1
  fi
}
if [ ${#files[@]} -gt 0 ]; then
  # A copyright line naming Tulane (the 2011 headers had them). Mentioning the thesis is fine.
  scan_text "Tulane copyright" '(copyright|\(c\)|©).*tulane|tulane.*(copyright|all rights reserved)' -iE
  scan_text "Steinberg copyright" 'Steinberg Media Technologies, All Rights Reserved'
fi
[ $fail -eq 0 ] && echo "provenance OK"
exit $fail
