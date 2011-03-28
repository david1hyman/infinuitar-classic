#!/usr/bin/env bash
# Fails (non-zero) if any tracked file looks like a Steinberg VST2 SDK file or
# carries a forbidden copyright line. Scans tracked files only, outside
# extern/ and build*/, excluding docs/superpowers/ and this script.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
export LC_ALL=C
fail=0
self="scripts/check-provenance.sh"
files=()
while IFS= read -r f; do
  case "$f" in
    extern/*|build*/*|docs/superpowers/*|"$self") continue ;;
  esac
  files+=("$f")
done < <(git ls-files)

banned='^(aeffect\.h|aeffectx\.h|audioeffect\.h|audioeffect\.cpp|audioeffectx\.h|audioeffectx\.cpp|aeffeditor\.h|vstplugmain\.cpp|vstfxstore\.h)$'
for f in ${files[@]+"${files[@]}"}; do
  base=$(basename "$f" | tr 'A-Z' 'a-z')
  lower=$(printf '%s' "$f" | tr 'A-Z' 'a-z')
  if [[ "$base" =~ $banned ]] || [[ "$lower" == *vstgui* ]] || [[ "$lower" == *pluginterfaces/vst2.x* ]]; then
    echo "FORBIDDEN PATH: $f"; fail=1
  fi
done
if [ ${#files[@]} -gt 0 ]; then
  while IFS= read -r f; do echo "FORBIDDEN TEXT (Tulane): $f"; fail=1
  done < <(grep -al 'Tulane' -- "${files[@]}")
  while IFS= read -r f; do echo "FORBIDDEN TEXT (Steinberg copyright): $f"; fail=1
  done < <(grep -al 'Steinberg Media Technologies, All Rights Reserved' -- "${files[@]}")
fi
[ $fail -eq 0 ] && echo "provenance OK"
exit $fail
