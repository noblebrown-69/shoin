#!/usr/bin/env bash
# Shoin test suite. Usage: tests/run-tests.sh [path/to/Shoin or Shoin.AppImage]
# Runs on a private virtual X display with an isolated Docs dir; never touches :0 or real Docs.
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
BIN="$(readlink -f "${1:-./build/Shoin}")"
ARC="${ODA_ARC_RUN:-$HOME/.local/bin/oda-arc-run}"
[ -x "$BIN" ] || { echo "ERROR: no binary at $BIN" >&2; exit 2; }
command -v python3 >/dev/null || { echo "ERROR: python3 missing" >&2; exit 2; }
[ -x "$ARC" ] || ARC=""
export LD_LIBRARY_PATH="$HOME/.local/opt/qt6-webengine/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export APPIMAGE_EXTRACT_AND_RUN=1
case "$BIN" in
  *.AppImage) ;;
  *) QW="$HOME/.local/opt/qt6-webengine/usr"
     export QTWEBENGINEPROCESS_PATH="${QTWEBENGINEPROCESS_PATH:-$QW/lib/qt6/libexec/QtWebEngineProcess}"
     export QTWEBENGINE_RESOURCES_PATH="${QTWEBENGINE_RESOURCES_PATH:-$QW/share/qt6/resources}"
     export QTWEBENGINE_LOCALES_PATH="${QTWEBENGINE_LOCALES_PATH:-$QW/share/qt6/translations/qtwebengine_locales}" ;;
esac
unset QT_QPA_PLATFORM WAYLAND_DISPLAY
WORK="$(mktemp -d /tmp/shoin-tests-XXXXXX)"
export TMPDIR="$WORK/tmp"; mkdir -p "$TMPDIR"
export SHOIN_DOCS_DIR="$WORK/docs"; mkdir -p "$SHOIN_DOCS_DIR"
XPID=""
cleanup() { [ -n "$XPID" ] && kill "$XPID" 2>/dev/null; wait 2>/dev/null; chmod -R u+w "$WORK" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT
run() { if [ -n "$ARC" ]; then timeout 60 "$ARC" "$BIN" "$@"; else timeout 60 "$BIN" "$@"; fi; }
fail=0
FX=tests/fixtures/ledger_roundtrip.html

echo "=== [1/6] Async capture static guard ==="
tests/check-async-captures.sh || fail=1
scripts/sync-monastery-editor.sh --check || fail=1

echo "=== [2/6] Ledger round trip (HTML -> DOCX -> HTML, HTML -> HTML) ==="
( unset DISPLAY; run --convert "$FX" "$WORK/rt.docx" ) > "$WORK/c1.log" 2>&1
( unset DISPLAY; run --convert "$WORK/rt.docx" "$WORK/rt.html" ) > "$WORK/c2.log" 2>&1
( unset DISPLAY; run --convert "$FX" "$WORK/rt2.html" ) > "$WORK/c3.log" 2>&1
grep -h "^version:" "$WORK/c1.log" | head -1
python3 - "$WORK/rt.html" "$WORK/rt2.html" <<'PY' || fail=1
import re, sys
ok = True
for p in sys.argv[1:]:
    h = open(p, encoding='utf-8').read()
    boxes = re.findall(r'<input[^>]*>', h)
    ids = [re.search(r'data-ledger-id="([^"]+)"', b).group(1) if 'data-ledger-id' in b else None for b in boxes]
    checked = ['checked' in b for b in boxes]
    # Ledger IDs live in the HTML (Daily.html) format; DOCX keeps only the checked state.
    want_ids = ['arsenal-001', 'arsenal_002', None] if p.endswith('rt2.html') else [None, None, None]
    want_chk = [False, True, False]
    good = ids == want_ids and checked == want_chk and '<h1' in h.lower() and 'cell b' in h
    print(("  PASS" if good else "  FAIL") + ": %s ids=%s checked=%s" % (p.rsplit('/',1)[1], ids, checked))
    ok = ok and good
sys.exit(0 if ok else 1)
PY

echo "=== [3/6] Atomic save safety ==="
printf '<p>original</p>' > "$WORK/keep.html"; ( unset DISPLAY; run --convert "$FX" "$WORK/keep.docx" ) >/dev/null 2>&1
cp "$WORK/keep.docx" "$WORK/keep.docx.ref"; chmod 444 "$WORK/keep.docx"
( unset DISPLAY; run --convert "$WORK/keep.html" "$WORK/keep.docx" ) > "$WORK/ro.log" 2>&1
if grep -q "health: fail" "$WORK/ro.log" && cmp -s "$WORK/keep.docx" "$WORK/keep.docx.ref"; then echo "ok: read-only DOCX refused and left byte-identical"; else echo "FAIL: read-only DOCX"; fail=1; fi
ln -s "$WORK/target.html" "$WORK/link.html"
( unset DISPLAY; run --convert "$FX" "$WORK/link.html" ) >/dev/null 2>&1
if [ -L "$WORK/link.html" ] && [ -s "$WORK/target.html" ]; then echo "ok: dangling symlink preserved, target written"; else echo "FAIL: symlink"; fail=1; fi
if ls -a "$WORK" | grep -q '\.tmp$'; then echo "FAIL: temp file left behind"; fail=1; else echo "ok: no temp files left"; fi

echo "=== [4/6] --version (no display) ==="
( unset DISPLAY; run --version ) > "$WORK/v.log" 2>&1; cat "$WORK/v.log"
grep -qE "^Shoin [0-9]+\.[0-9]+\.[0-9]+$" "$WORK/v.log" || { echo "FAIL: --version"; fail=1; }

echo "=== [5/6] --listen health on a private display ==="
D=""; for n in $(seq 91 125); do [ ! -e /tmp/.X11-unix/X$n ] && [ ! -e /tmp/.X$n-lock ] && { D=$n; break; }; done
[ -n "$D" ] || { echo "FAIL: no free display"; exit 1; }
Xvnc ":$D" -SecurityTypes None -localhost -rfbport -1 -geometry 1280x960 -depth 24 >/dev/null 2>&1 &
XPID=$!; sleep 1.5
echo "display: :$D (Xvnc, isolated)"
cp "$FX" "$SHOIN_DOCS_DIR/ledger.html"
( export DISPLAY=":$D"; run --listen "$SHOIN_DOCS_DIR/ledger.html" ) > "$WORK/listen.log" 2>/dev/null
grep -E "^(opened|version|still_running|health):" "$WORK/listen.log" || tail -8 "$WORK/listen.log"
grep -q "^health: ok" "$WORK/listen.log" || fail=1
kill "$XPID" 2>/dev/null; wait "$XPID" 2>/dev/null; XPID=""

echo "=== [6/6] Checklist self-test (headless Chromium) ==="
tests/checklist-selftest.sh || fail=1

if [ "$fail" -eq 0 ]; then echo; echo "ALL 6 TEST SUITES PASSED"; exit 0; fi
echo; echo "TESTS FAILED"; exit 1
