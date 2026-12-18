#!/usr/bin/env bash
# Run core tests and a GUI smoke test under a locally available 32-bit Wine
# (system package or portable Kron4ek Wine). No container images required.
set -euo pipefail

cd "$(dirname "$0")"

command -v wine >/dev/null 2>&1 || {
    echo "wine not found in PATH (set PATH to a portable Wine build)." >&2
    exit 1
}
command -v xvfb-run >/dev/null 2>&1 || {
    echo "xvfb-run not found." >&2
    exit 1
}

make test-dll >/dev/null

TMPROOT="$(mktemp -d)"
trap 'rm -rf "$TMPROOT"' EXIT
export WINEPREFIX="${WINEPREFIX:-$TMPROOT/prefix}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"
if [ ! -d "$WINEPREFIX" ]; then
    xvfb-run -a wineboot --init >/dev/null 2>&1 || true
    wineserver -w || true
fi

echo "== unit tests =="
(cd build && xvfb-run -a wine test_journal.exe)

if ! command -v xdotool >/dev/null 2>&1; then
    echo "xdotool not found; skipping GUI smoke test."
    exit 0
fi

echo "== app smoke =="
mkdir -p tests/out
DATA="$TMPROOT/data"
mkdir -p "$DATA"
export SALAAT_JOURNAL_DATA_DIR="Z:$(echo "$DATA" | sed 's#/#\\\\#g')"
xvfb-run -a -s "-screen 0 1024x768x24" bash -lc '
    set -e
    wine dist/SalaatJournal.exe &
    APP_PID=$!
    for i in $(seq 1 30); do
        sleep 0.5
        if xdotool search --name "Salaat Journal" >/dev/null 2>&1; then break; fi
    done
    sleep 1
    import -window root tests/out/app.png 2>/dev/null || true
    kill $APP_PID 2>/dev/null || true
    sleep 1
'
wineserver -k 2>/dev/null || true
echo "Screenshot: tests/out/app.png"
