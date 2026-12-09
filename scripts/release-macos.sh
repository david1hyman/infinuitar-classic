#!/usr/bin/env bash
# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Build, sign, notarize and package an INFINUITAR Classic release on this Mac (spec §5.7).
# On success dist/ holds exactly these four files, and nothing is published:
#   INFINUITAR-Classic-<version>-macOS.pkg           signed, notarized, stapled installer
#   INFINUITAR-Classic-<version>-macOS.zip           the two signed, stapled bundles
#   INFINUITAR-Classic-<version>-linux-x86_64.tar.gz from the green ci.yml run of HEAD
#   SHA256SUMS.txt
#
# Usage: scripts/release-macos.sh [--dry-run] [--ci-branch BRANCH]
#   --dry-run           Do everything except the Developer ID / notary preflight, Developer ID
#                       signing, notarization and stapling. Bundles stay ad-hoc signed and the
#                       .pkg is unsigned: test artifacts only, never publish them. They go to
#                       dist-dry-run/ (same four file names); dist/ is never touched.
#
# dist/ only ever holds the output of a real run that passed every check: a real run deletes
# dist/ as soon as the preflight passes and recreates it only after the last check.
#   --ci-branch BRANCH  Only accept a ci.yml run on BRANCH. The Linux tarball always comes
#                       from a successful ci.yml run of HEAD itself (push HEAD and wait for
#                       CI first). A dry run whose HEAD has no green run (uncommitted changes,
#                       or not pushed yet) falls back, with a warning, to the newest green run
#                       on BRANCH (default: the current branch).
#
# Environment (all optional):
#   INFINUITAR_SIGN_APP        Name or SHA-1 of the "Developer ID Application: ..." identity.
#                              Needed only when the keychain holds more than one.
#   INFINUITAR_SIGN_INSTALLER  Same, for "Developer ID Installer: ...".
#   INFINUITAR_NOTARY_PROFILE  notarytool keychain profile (default: infinuitar-classic).
#
# Exit status: 0 success; 1 a step or check failed; 2 usage error or missing prerequisite.
#
# The final banner names the commit the release was built from: the one to tag.
#
# The build log goes to build/release-macos.log. As with every macOS build here, the AU
# build step also copies the component into ~/Library/Audio/Plug-Ins/Components.

set -euo pipefail

prog=release-macos
usage() {
  echo "usage: $0 [--dry-run] [--ci-branch BRANCH]" >&2
  echo "  real run: signed + notarized release in dist/; --dry-run: unsigned test build in dist-dry-run/" >&2
  exit 2
}
fail() { echo "$prog: FAILED: $*" >&2; exit 1; }
warn() { echo "$prog: WARNING: $*" >&2; }
step() { echo; echo "== $*"; }

dry_run=0
ci_branch=
while [ $# -gt 0 ]; do
  case $1 in
    --dry-run) dry_run=1 ;;
    --ci-branch) [ $# -ge 2 ] && [ -n "$2" ] || usage; ci_branch=$2; shift ;;
    --ci-branch=?*) ci_branch=${1#--ci-branch=} ;;
    *) usage ;;
  esac
  shift
done

[ "$(uname -s)" = Darwin ] || fail "this script runs on macOS only"
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"

name="INFINUITAR Classic"
vst3_id=com.davidhyman.infinuitar.classic
au_id=com.davidhyman.infinuitar.classic.au
vst3_pkg_id=com.davidhyman.infinuitar.classic.vst3.pkg
au_pkg_id=com.davidhyman.infinuitar.classic.au.pkg
vst3_location="/Library/Audio/Plug-Ins/VST3"
au_location="/Library/Audio/Plug-Ins/Components"
notary_profile=${INFINUITAR_NOTARY_PROFILE:-infinuitar-classic}
build_dir=build/macos-release
built="$build_dir/VST3/Release"
log="$repo/build/release-macos.log"

# project(InfinuitarClassic VERSION x.y.z ...) in CMakeLists.txt; cross-checked after configure.
version=$(sed -n 's/^[[:space:]]*VERSION[[:space:]][[:space:]]*\([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -1)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "could not read the project VERSION from CMakeLists.txt (got '$version')"
base="INFINUITAR-Classic-$version"
pkg_name="$base-macOS.pkg"
zip_name="$base-macOS.zip"
linux_name="$base-linux-x86_64.tar.gz"
sums_name="SHA256SUMS.txt"
# The license texts every bundle carries in Contents/Resources (src/plugin/CMakeLists.txt).
license_files=(LICENSE THIRD_PARTY_NOTICES.md AudioUnitSDK-LICENSE.txt)

# Dry-run output never goes to dist/, so unsigned files can't be mistaken for a release.
if [ "$dry_run" -eq 1 ]; then
  dest=dist-dry-run
  echo "$prog $version: DRY RUN (no Developer ID signing, no notarization) -> $dest/"
else
  dest=dist
  echo "$prog $version: release run -> $dest/"
fi

# ---------------------------------------------------------------------------------------
# Preflight. Everything here is local except `notarytool history`, which only reads the
# submission list to prove the stored credentials work. Nothing is built, signed or sent.
# ---------------------------------------------------------------------------------------
step "Preflight"

problems=0
# problem WHAT [HOW...]: record and explain a missing prerequisite (HOW lines may hold
# several lines or "SHA-1<TAB>name" identity lists).
problem() {
  problems=$((problems + 1))
  echo >&2
  echo "MISSING ($problems): $1" >&2
  shift
  local l
  for l in "$@"; do printf '%s\n' "$l" | sed $'s/\t/  /; s/^/    /' >&2; done
}

for tool in cmake ctest gh git xcrun codesign ditto pkgbuild productbuild pkgutil plutil shasum lipo unzip; do
  command -v "$tool" >/dev/null 2>&1 || problem "the '$tool' command" \
    "Install Xcode (cmake: brew install cmake; gh: brew install gh), then re-run."
done
if command -v gh >/dev/null 2>&1 && ! gh auth status >/dev/null 2>&1; then
  problem "a GitHub CLI login (needed to download the Linux artifact)" "Run: gh auth login"
fi

# Lines "SHA1<TAB>identity name" for valid identities whose name starts with $1.
list_identities() {
  local prefix=$1; shift
  security find-identity -v "$@" 2>/dev/null | awk -v p="$prefix" '
    { q = index($0, "\""); if (!q) next
      nm = substr($0, q + 1); sub(/"[^"]*$/, "", nm)
      if (index(nm, p) == 1) print $2 "\t" nm }' | sort -u
}

# select_identity KIND ENV_VAR ACCOUNT_STEP CHECK_CMD [security options...]
# Sets sel_sha and sel_name, or records a problem. Only "KIND: ..." identities are considered.
select_identity() {
  local kind=$1 var=$2 how=$3 check=$4; shift 4
  local list override match count
  list=$(list_identities "$kind: " "$@")
  override=${!var:-}
  sel_sha='' sel_name=''
  if [ -n "$override" ]; then
    match=$(printf '%s\n' "$list" | awk -F '\t' -v o="$override" 'NF == 2 && ($1 == toupper(o) || $2 == o)')
    if [ -z "$match" ]; then
      problem "\"$kind\" identity $var='$override'" \
        "It is not a valid \"$kind: ...\" identity in your keychain (name or SHA-1)." \
        "Valid ones (check: $check):" \
        "${list:-  (none)}"
      return 0
    fi
  else
    match=$list
  fi
  count=$(printf '%s' "$match" | grep -c . || true)
  if [ "$count" -eq 0 ]; then
    problem "a \"$kind\" signing identity in your keychain" \
      "Create it (needs the Account Holder role): Xcode > Settings... > Accounts > select your" \
      "Apple ID > select the team > Manage Certificates... > + > $kind." \
      "It lands in the login keychain. Check with: $check"
  elif [ "$count" -gt 1 ]; then
    problem "a choice between $count \"$kind\" identities" \
      "Pick one by setting $var to its full name or SHA-1, e.g." \
      "  $var=<SHA-1> scripts/release-macos.sh" \
      "Candidates (SHA-1, name):" \
      "$match"
  else
    sel_sha=${match%%$'\t'*}
    sel_name=${match#*$'\t'}
    echo "$how: $sel_name ($sel_sha)"
  fi
}

app_sha='' installer_name=''
if [ "$dry_run" -eq 0 ]; then
  select_identity "Developer ID Application" INFINUITAR_SIGN_APP "codesign identity" \
    "security find-identity -v -p codesigning" -p codesigning
  app_sha=$sel_sha
  select_identity "Developer ID Installer" INFINUITAR_SIGN_INSTALLER "installer identity" \
    "security find-identity -v"
  installer_name=$sel_name

  if notary_out=$(xcrun notarytool history --keychain-profile "$notary_profile" 2>&1); then
    echo "notary profile: $notary_profile (notarytool history OK)"
  else
    problem "a working notarytool keychain profile \"$notary_profile\"" \
      "notarytool said: $(printf '%s\n' "$notary_out" | grep . | head -1)" \
      "1. App Store Connect > Users and Access > Integrations > Team Keys: generate an API key" \
      "   with Developer access and download its AuthKey_XXXX.p8 (it can be downloaded once)." \
      "2. xcrun notarytool store-credentials $notary_profile --key /path/to/AuthKey_XXXX.p8 \\" \
      "     --key-id <Key ID> --issuer <Issuer ID>" \
      "Check with: xcrun notarytool history --keychain-profile $notary_profile"
  fi
fi

if [ "$problems" -gt 0 ]; then
  echo >&2
  echo "$prog: $problems prerequisite(s) missing (spec §5.7, steps 1-3); nothing was built, signed or submitted." >&2
  [ "$dry_run" -eq 1 ] || echo "$prog: to build unsigned test artifacts meanwhile: $0 --dry-run" >&2
  exit 2
fi

head_sha=$(git rev-parse HEAD)
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
  [ "$dry_run" -eq 1 ] || fail "the working tree has uncommitted changes; a release must be built from a commit. Commit or stash them (git status)."
  warn "the working tree has uncommitted changes (allowed in a dry run)"
fi
echo "commit: $head_sha ($(git rev-parse --abbrev-ref HEAD))"
if [ "$dry_run" -eq 0 ] && [ -e dist ]; then
  # Preflight passed: drop any earlier release so a failed run leaves no dist/ at all.
  echo "removing the previous dist/"
  rm -rf dist
fi

stage=$(mktemp -d -t infinuitar-release)
trap 'rm -rf "$stage"' EXIT
out="$stage/out"
mkdir "$out"

# ---------------------------------------------------------------------------------------
# Linux tarball first, so a missing CI run fails before the long build.
# ---------------------------------------------------------------------------------------
step "Linux artifact: successful ci.yml run of $head_sha"
# Prints "id sha url" of the newest successful ci.yml run matching the gh filters in "$@".
green_run() {
  gh run list --workflow ci.yml --status success --limit 1 "$@" \
    --json databaseId,headSha,url --jq '.[0] | select(.) | "\(.databaseId) \(.headSha) \(.url)"' \
    || fail "gh run list failed (check: gh auth status, and that this checkout's remote is the GitHub repo)"
}
branch_filter=()
[ -z "$ci_branch" ] || branch_filter=(--branch "$ci_branch")
run_info=$(green_run --commit "$head_sha" ${branch_filter[@]+"${branch_filter[@]}"})
if [ -z "$run_info" ]; then
  msg="no successful ci.yml run of HEAD ($head_sha)."
  [ -z "$ci_branch" ] || msg="no successful ci.yml run of HEAD ($head_sha) on branch '$ci_branch'."
  [ "$dry_run" -eq 1 ] || fail "$msg Push HEAD and wait for CI to go green (gh run list --workflow ci.yml --commit $head_sha)."
  fallback_branch=${ci_branch:-$(git rev-parse --abbrev-ref HEAD)}
  warn "$msg Dry run: falling back to the newest green run on branch '$fallback_branch'."
  run_info=$(green_run --branch "$fallback_branch")
  [ -n "$run_info" ] || fail "no successful ci.yml run on branch '$fallback_branch' either. Push it and wait for CI to go green, or pass --ci-branch BRANCH."
fi
read -r run_id run_sha run_url <<<"$run_info"
echo "run: $run_url (commit $run_sha)"
if [ "$run_sha" != "$head_sha" ]; then
  # Only the dry-run fallback gets here.
  warn "CI run $run_id built commit $run_sha, but HEAD is $head_sha: the Linux tarball will not match this macOS build (allowed in a dry run)"
fi
download="$stage/linux-download"
mkdir "$download"
gh run download "$run_id" --name linux-vst3 --dir "$download" \
  || fail "could not download artifact 'linux-vst3' from $run_url (artifacts expire after 90 days; re-run with: gh run rerun $run_id)"
[ -f "$download/$linux_name" ] || fail "artifact 'linux-vst3' of $run_url has no $linux_name (it has: $(ls "$download"))"
linux_list=$(tar -tzf "$download/$linux_name") || fail "$linux_name is not a readable .tar.gz"
grep -qx "$name.vst3/Contents/x86_64-linux/$name.so" <<<"$linux_list" \
  || fail "$linux_name does not contain '$name.vst3/Contents/x86_64-linux/$name.so'"
if [ "$run_sha" = "$head_sha" ]; then
  for f in "${license_files[@]}"; do
    grep -qx "$name.vst3/Contents/Resources/$f" <<<"$linux_list" \
      || fail "$linux_name does not contain '$name.vst3/Contents/Resources/$f'"
  done
fi
mv "$download/$linux_name" "$out/"
echo "ok: $linux_name"

# ---------------------------------------------------------------------------------------
# Clean universal build + tests.
# ---------------------------------------------------------------------------------------
step "Clean build: $build_dir (log: build/release-macos.log)"
rm -rf "$build_dir"
mkdir -p build
run_logged() {
  echo "\$ $*" >>"$log"
  "$@" >>"$log" 2>&1 || { tail -40 "$log" >&2; fail "'$*' failed; full log: $log"; }
}
: >"$log"
run_logged cmake --preset macos-release
cached_version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build_dir/CMakeCache.txt")
[ "$cached_version" = "$version" ] || fail "CMake project version '$cached_version' != '$version' parsed from CMakeLists.txt"
run_logged cmake --build --preset macos-release
echo "ok: build"

step "Tests"
ctest --preset macos-release || fail "ctest --preset macos-release failed"

step "Check build products"
check_product() {
  local bundle=$1 id=$2 archs v got_id
  [ -d "$bundle" ] || fail "missing $bundle"
  archs=$(lipo -archs "$bundle/Contents/MacOS/$name") || fail "lipo could not read $bundle"
  [[ " $archs " == *" arm64 "* && " $archs " == *" x86_64 "* ]] || fail "$bundle is not universal (archs: $archs)"
  got_id=$(plutil -extract CFBundleIdentifier raw -o - "$bundle/Contents/Info.plist")
  [ "$got_id" = "$id" ] || fail "$bundle has bundle ID '$got_id', expected '$id'"
  v=$(plutil -extract CFBundleShortVersionString raw -o - "$bundle/Contents/Info.plist")
  [ "$v" = "$version" ] || fail "$bundle has version '$v', expected '$version'"
  has_licenses "$bundle" || fail "$bundle lacks the license texts in Contents/Resources"
  echo "ok: $(basename "$bundle"): $got_id $v [$archs]"
}
# has_licenses BUNDLE: every license text is a regular file in BUNDLE/Contents/Resources.
has_licenses() {
  local f
  for f in "${license_files[@]}"; do
    [ -f "$1/Contents/Resources/$f" ] && [ ! -L "$1/Contents/Resources/$f" ] || { echo "missing: $1/Contents/Resources/$f" >&2; return 1; }
  done
}
check_product "$built/$name.vst3" "$vst3_id"
check_product "$built/$name.component" "$au_id"

# ---------------------------------------------------------------------------------------
# Sign. The component embeds the VST3 as Contents/Resources/plugin.vst3; the build links it
# to the build tree, so embed a real copy of the signed VST3 before signing the component.
# ---------------------------------------------------------------------------------------
bundles="$stage/bundles"
mkdir "$bundles"
vst3="$bundles/$name.vst3"
component="$bundles/$name.component"
ditto --norsrc --noextattr --noqtn "$built/$name.vst3" "$vst3"
ditto --norsrc --noextattr --noqtn "$built/$name.component" "$component"
# Drop leftover extended attributes (the build leaves detached com.apple.cs.* signatures on
# moduleinfo.json). macOS may keep com.apple.provenance; it is outside the code signature.
xattr -cr "$vst3" "$component"

sign_bundle() {
  local bundle=$1 info
  if [ "$dry_run" -eq 1 ]; then
    codesign --force --sign - "$bundle"   # re-seal ad-hoc (embedding changed the component)
  else
    codesign --force --options runtime --timestamp --sign "$app_sha" "$bundle"
  fi
  codesign --verify --deep --strict --verbose=2 "$bundle" || fail "codesign --verify failed for $bundle"
  if [ "$dry_run" -eq 0 ]; then
    info=$(codesign -dvv "$bundle" 2>&1)
    grep -q '^Authority=Developer ID Application: ' <<<"$info" || fail "$bundle is not signed with Developer ID Application"
    grep -q 'flags=0x[0-9a-f]*([^)]*runtime' <<<"$info" || fail "$bundle lacks the hardened runtime flag"
    grep -q '^Timestamp=' <<<"$info" || fail "$bundle has no secure timestamp"
  fi
}

if [ "$dry_run" -eq 1 ]; then step "Sign (ad-hoc: dry run)"; else step "Sign (Developer ID Application, hardened runtime, timestamp)"; fi
sign_bundle "$vst3"
rm -rf "$component/Contents/Resources/plugin.vst3"
ditto "$vst3" "$component/Contents/Resources/plugin.vst3"
sign_bundle "$component"

# notarize FILE LABEL: submit, wait, require status Accepted.
notarize() {
  local file=$1 label=$2 result rc=0 id status
  result="$stage/notary-$label.json"
  echo "submitting $label to the notary service (this can take several minutes)..."
  xcrun notarytool submit "$file" --keychain-profile "$notary_profile" --wait --output-format json >"$result" || rc=$?
  id=$(sed -n 's/.*"id"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$result" | head -1)
  status=$(sed -n 's/.*"status"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$result" | head -1)
  if [ "$status" != Accepted ]; then
    cat "$result" >&2
    [ -n "$id" ] || fail "notarytool submit of $label failed (exit $rc) without a submission id"
    fail "notarization of $label: status '${status:-unknown}' (exit $rc). Details: xcrun notarytool log $id --keychain-profile $notary_profile"
  fi
  echo "ok: $label notarized (submission $id)"
}

staple() {
  xcrun stapler staple "$1" || fail "stapler staple failed for $1"
  xcrun stapler validate "$1" || fail "stapler validate failed for $1"
}

if [ "$dry_run" -eq 0 ]; then
  step "Notarize and staple the bundles"
  ditto -c -k --norsrc --noextattr "$bundles" "$stage/bundles-for-notary.zip"
  notarize "$stage/bundles-for-notary.zip" bundles
  staple "$vst3"
  staple "$component"
fi

step "Zip: $zip_name"
ditto -c -k --norsrc --noextattr "$bundles" "$out/$zip_name"
echo "ok: $zip_name"

# ---------------------------------------------------------------------------------------
# Installer package.
# ---------------------------------------------------------------------------------------
step "Package: $pkg_name"
pkgs="$stage/pkgs"
mkdir "$pkgs"

# component_pkg BUNDLE INSTALL_LOCATION IDENTIFIER OUTPUT_NAME
component_pkg() {
  local bundle=$1 location=$2 id=$3 file=$4 root plist n=0
  root="$stage/root-$id"
  plist="$stage/$id.plist"
  mkdir "$root"
  ditto "$bundle" "$root/$(basename "$bundle")"
  pkgbuild --analyze --root "$root" "$plist" >/dev/null
  # Install exactly at LOCATION: never "upgrade" a copy the user moved elsewhere.
  while plutil -extract "$n" xml1 -o /dev/null "$plist" 2>/dev/null; do
    plutil -replace "$n.BundleIsRelocatable" -bool NO "$plist"
    n=$((n + 1))
  done
  [ "$n" -gt 0 ] || fail "pkgbuild --analyze found no bundle in $root"
  pkgbuild --root "$root" --component-plist "$plist" --identifier "$id" --version "$version" \
    --install-location "$location" "$pkgs/$file" >/dev/null
  echo "ok: $file -> $location"
}
component_pkg "$vst3" "$vst3_location" "$vst3_pkg_id" vst3.pkg
component_pkg "$component" "$au_location" "$au_pkg_id" au.pkg

distribution="$stage/distribution.xml"
cat >"$distribution" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>INFINUITAR Classic</title>
    <license file="LICENSE.txt"/>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true" enable_currentUserHome="false" enable_anywhere="false"/>
    <allowed-os-versions>
        <os-version min="12.0"/>
    </allowed-os-versions>
    <choices-outline>
        <line choice="default">
            <line choice="$vst3_pkg_id"/>
            <line choice="$au_pkg_id"/>
        </line>
    </choices-outline>
    <choice id="default"/>
    <choice id="$vst3_pkg_id" visible="false">
        <pkg-ref id="$vst3_pkg_id"/>
    </choice>
    <choice id="$au_pkg_id" visible="false">
        <pkg-ref id="$au_pkg_id"/>
    </choice>
    <pkg-ref id="$vst3_pkg_id" version="$version" onConclusion="none">vst3.pkg</pkg-ref>
    <pkg-ref id="$au_pkg_id" version="$version" onConclusion="none">au.pkg</pkg-ref>
</installer-gui-script>
EOF

# The installer shows LICENSE on its License page.
pkg_resources="$stage/pkg-resources"
mkdir "$pkg_resources"
cp LICENSE "$pkg_resources/LICENSE.txt"

if [ "$dry_run" -eq 1 ]; then
  productbuild --distribution "$distribution" --resources "$pkg_resources" --package-path "$pkgs" "$out/$pkg_name"
else
  productbuild --distribution "$distribution" --resources "$pkg_resources" --package-path "$pkgs" \
    --sign "$installer_name" --timestamp "$out/$pkg_name"
  step "Notarize and staple the package"
  notarize "$out/$pkg_name" pkg
  staple "$out/$pkg_name"
fi

step "Checksums: $sums_name"
(cd "$out" && shasum -a 256 "$pkg_name" "$zip_name" "$linux_name" >"$sums_name" && shasum -a 256 -c "$sums_name") \
  || fail "could not write or check $sums_name"

# ---------------------------------------------------------------------------------------
# Verify the files as a user receives them.
# ---------------------------------------------------------------------------------------
step "Verify"

# The zip: exactly the two bundles at top level, the AU with a real embedded VST3.
zip_list=$(unzip -Z1 "$out/$zip_name")
zip_top=$(printf '%s\n' "$zip_list" | cut -d/ -f1 | sort -u | tr '\n' '|')
[ "$zip_top" = "$name.component|$name.vst3|" ] || fail "$zip_name top level is '$zip_top', expected the two bundles only"
unzipped="$stage/unzipped"
ditto -x -k "$out/$zip_name" "$unzipped"
[ -d "$unzipped/$name.component/Contents/Resources/plugin.vst3" ] && [ ! -L "$unzipped/$name.component/Contents/Resources/plugin.vst3" ] \
  || fail "$zip_name: the component's Contents/Resources/plugin.vst3 is not a real bundle"
for b in "$unzipped/$name.vst3" "$unzipped/$name.component" "$unzipped/$name.component/Contents/Resources/plugin.vst3"; do
  has_licenses "$b" || fail "$zip_name: $(basename "$b") lacks the license texts"
done
for b in "$unzipped/$name.vst3" "$unzipped/$name.component"; do
  codesign --verify --deep --strict "$b" || fail "codesign --verify failed for $(basename "$b") from $zip_name"
done
echo "ok: $zip_name holds both bundles at top level, each with ${license_files[*]}; both pass codesign --verify --deep --strict"

# The pkg: two component packages, each installing its bundle at the right place, with a
# payload whose code signatures are intact.
expanded="$stage/expanded"
pkgutil --expand "$out/$pkg_name" "$expanded"
appledouble=0
check_component_pkg() {
  local sub=$1 id=$2 location=$3 bundle=$4 info files payload
  info="$expanded/$sub/PackageInfo"
  [ -f "$info" ] || fail "$pkg_name has no $sub"
  grep -q "identifier=\"$id\"" "$info" || fail "$sub: identifier is not $id"
  grep -q "install-location=\"$location\"" "$info" || fail "$sub: install-location is not $location"
  grep -q "<bundle path=\"./$bundle\"" "$info" || fail "$sub does not install ./$bundle"
  if grep -q '<relocate>' "$info"; then fail "$sub: bundle is relocatable"; fi
  files=$(lsbom -s "$expanded/$sub/Bom") || fail "lsbom failed on $sub"
  grep -qx "./$bundle/Contents/MacOS/$name" <<<"$files" || fail "$sub payload lacks ./$bundle/Contents/MacOS/$name"
  appledouble=$((appledouble + $(grep -c '/\._' <<<"$files" || true)))
  payload="$stage/payload-$sub"
  mkdir "$payload"
  (cd "$payload" && gzip -dc "$expanded/$sub/Payload" | cpio -i --quiet) || fail "could not unpack the $sub payload"
  codesign --verify --deep --strict "$payload/$bundle" || fail "codesign --verify failed for $bundle from $sub"
  has_licenses "$payload/$bundle" || fail "$sub payload: $bundle lacks the license texts"
  echo "ok: $sub: $id installs ./$bundle to $location (non-relocatable; signature verifies; license texts present)"
}
check_component_pkg vst3.pkg "$vst3_pkg_id" "$vst3_location" "$name.vst3"
check_component_pkg au.pkg "$au_pkg_id" "$au_location" "$name.component"
[ -d "$stage/payload-au.pkg/$name.component/Contents/Resources/plugin.vst3/Contents/MacOS" ] \
  || fail "au.pkg payload lacks the embedded plugin.vst3"
has_licenses "$stage/payload-au.pkg/$name.component/Contents/Resources/plugin.vst3" \
  || fail "au.pkg payload: the embedded plugin.vst3 lacks the license texts"
if [ "$appledouble" -gt 0 ]; then
  warn "the .pkg payload stores extended attributes for $appledouble files (._ entries)," \
    "most likely com.apple.provenance, which macOS adds to files written by some apps and" \
    "xattr cannot remove. It is outside the code signature (verified above). List them with:" \
    "pkgutil --expand $dest/$pkg_name /tmp/x && lsbom -s /tmp/x/au.pkg/Bom | grep /._"
fi
grep -q 'hostArchitectures="arm64,x86_64"' "$expanded/Distribution" || fail "Distribution lacks hostArchitectures"
grep -q '<os-version min="12.0"/>' "$expanded/Distribution" || fail "Distribution lacks the macOS 12.0 minimum"
grep -q '<license file="LICENSE.txt"/>' "$expanded/Distribution" || fail "Distribution lacks the license"
cmp -s LICENSE "$expanded/Resources/LICENSE.txt" || fail "$pkg_name: Resources/LICENSE.txt is not LICENSE"
echo "ok: Distribution: arm64 + x86_64, macOS 12.0 or later, LICENSE shown"

if [ "$dry_run" -eq 0 ]; then
  # Plain `spctl -a` rejects non-app bundles ("does not seem to be an app"); assess them
  # as documents with their primary signature, which is how a host's loading is judged.
  expect_notarized() {
    local what=$1 result; shift
    result=$(spctl -a -vv "$@" 2>&1) || { echo "$result" >&2; fail "spctl rejected $what"; }
    echo "$result"
    grep -q ': accepted' <<<"$result" || fail "spctl did not accept $what"
    grep -q '^source=Notarized Developer ID' <<<"$result" || fail "$what is not 'Notarized Developer ID'"
  }
  expect_notarized "$pkg_name" -t install "$out/$pkg_name"
  for b in "$unzipped/$name.vst3" "$unzipped/$name.component"; do
    expect_notarized "$(basename "$b")" -t open --context context:primary-signature "$b"
    xcrun stapler validate "$b" || fail "$(basename "$b") from $zip_name has no valid stapled ticket"
  done
  sig=$(pkgutil --check-signature "$out/$pkg_name") || { echo "$sig" >&2; fail "pkgutil --check-signature failed"; }
  echo "$sig"
  grep -q 'signed by a developer certificate issued by Apple for distribution' <<<"$sig" \
    || fail "$pkg_name is not signed by a Developer ID Installer certificate"
  grep -q 'Notarization: trusted by the Apple notary service' <<<"$sig" \
    || fail "$pkg_name is not trusted by the Apple notary service"
fi

# Move the files into $dest/ only now, so a failed run never leaves a partial one.
rm -rf "$dest"
mv "$out" "$dest"

step "$dest/"
ls -l "$dest"
cat "$dest/$sums_name"
echo
if [ "$dry_run" -eq 1 ]; then
  echo "=================================================================================="
  echo " DRY RUN — artifacts in $dest/ are NOT signed or notarized. Do not publish them."
  echo " Bundles are ad-hoc signed; the .pkg is unsigned. dist/ was not touched."
  echo " Built from commit: $head_sha"
  echo " Linux tarball: $run_url (commit $run_sha)"
  echo "=================================================================================="
else
  echo "=================================================================================="
  echo " Release $version in $dest/: signed, notarized, stapled and verified. Nothing was published."
  echo " Commit to tag: $head_sha"
  echo " Linux tarball: $run_url (same commit)"
  echo "=================================================================================="
fi
