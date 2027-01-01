#!/usr/bin/env bash
# Publishes the web editor on GitHub Pages: replaces the branch gh-pages of origin (or PAGES_REMOTE) with the current state of this folder.
set -euo pipefail
ROOT=$(git rev-parse --show-toplevel); REMOTE=${PAGES_REMOTE:-$(git -C "$ROOT" remote get-url origin)}
NAME=$(git -C "$ROOT" config user.name); MAIL=$(git -C "$ROOT" config user.email)
PY=python3; python3 --version >/dev/null 2>&1 || PY=python
(cd "$ROOT" && "$PY" tools/make_webfw.py --check)    # firmware present, undamaged, own boot header
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cp -r "$ROOT/editor/." "$T/"; rm -rf "$T/test" "$T/README.md"
mkdir -p "$T/demo" "$T/sounds"
cp "$ROOT/demo/A2.nam" "$ROOT/demo/demo_cab.wav" "$ROOT/demo/LICENSE-NeuralAmpModelerCore.txt" "$T/demo/"
cp "$ROOT"/sounds/real/presets-*.json "$T/sounds/"    # sound library of the editor
cp "$ROOT"/docs/img/*.png "$T/img/"                   # picture for links
cp "$ROOT/LICENSE" "$ROOT/THIRD_PARTY_NOTICES.md" "$T/"
touch "$T/.nojekyll"
cd "$T"; git init -q -b gh-pages; git -c core.safecrlf=false add -A
git -c user.name="$NAME" -c user.email="$MAIL" commit -q -m "Web editor"
git push -f "$REMOTE" gh-pages
cd "$ROOT"
