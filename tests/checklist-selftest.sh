#!/usr/bin/env bash
# Headless checklist self-test: loads editor.html in headless Chromium and runs
# tests/checklist-selftest.html (Enter/Backspace/Tab/toggle/normalize/ledger checks).
# Usage: tests/checklist-selftest.sh [path/to/editor.html]
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
ED="${1:-editor.html}"
BROWSER=""
for b in chromium chromium-browser google-chrome; do command -v "$b" >/dev/null && { BROWSER="$b"; break; }; done
[ -n "$BROWSER" ] || { echo "SKIP: no Chromium for the checklist self-test"; exit 0; }
WORK="$(mktemp -d /tmp/shoin-checklist-XXXXXX)"; trap 'rm -rf "$WORK"' EXIT
cp "$ED" "$WORK/editor.html"
sed 's#src="../editor.html"#src="editor.html"#' tests/checklist-selftest.html > "$WORK/checklist-selftest.html"
timeout 60 "$BROWSER" --headless=new --no-sandbox --disable-gpu --allow-file-access-from-files \
  --virtual-time-budget=6000 --dump-dom "$WORK/checklist-selftest.html" 2>/dev/null \
  | sed -n '/<pre id="out">/,/<\/pre>/p' | sed 's/<[^>]*>//g' > "$WORK/out.txt"
grep -E "^(PASS|FAIL)|RESULT|EXC" "$WORK/out.txt" || true
if grep -q "RESULT pass=[0-9]* fail=0" "$WORK/out.txt" && ! grep -q "^FAIL\|EXC" "$WORK/out.txt"; then
  echo "ok: checklist self-test passed"; exit 0
fi
echo "FAIL: checklist self-test"; exit 1
