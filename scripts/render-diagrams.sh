#!/usr/bin/env bash
# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Renders docs/diagrams/*.mmd to light and dark SVGs for the README.
# The images are committed, so they show anywhere (GitHub's mobile app and
# diff views don't draw Mermaid). Needs Node.js; fetches @mermaid-js/mermaid-cli
# with npx. Re-run after editing a .mmd file and commit the SVGs.
set -euo pipefail

cd "$(dirname "$0")/.."
cli="@mermaid-js/mermaid-cli@11"
cfg="$(mktemp -t mmdcfg).json"
trap 'rm -f "$cfg"' EXIT
# Plain SVG text (no HTML labels), so the files render inside <img>.
printf '{"htmlLabels":false,"flowchart":{"htmlLabels":false,"curve":"basis"}}\n' >"$cfg"

for src in docs/diagrams/*.mmd; do
  base="${src%.mmd}"
  npx -y "$cli" -q -i "$src" -o "$base-light.svg" -t default -b transparent -c "$cfg"
  npx -y "$cli" -q -i "$src" -o "$base-dark.svg" -t dark -b transparent -c "$cfg"
  echo "rendered $base-{light,dark}.svg"
done
