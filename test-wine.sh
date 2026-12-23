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
# Desktop Integration -> No Theme: classic Win32 colours and controls instead
# of the built-in Wine Light theme (same registry changes as winecfg).
cat > "$TMPROOT/no-theme.reg" <<'REG'
Windows Registry Editor Version 5.00

[HKEY_CURRENT_USER\Control Panel\Colors]
"ActiveBorder"="212 208 200"
"ActiveTitle"="10 36 106"
"AppWorkSpace"="128 128 128"
"Background"="58 110 165"
"ButtonAlternateFace"="181 181 181"
"ButtonDkShadow"="64 64 64"
"ButtonFace"="212 208 200"
"ButtonHilight"="255 255 255"
"ButtonLight"="212 208 200"
"ButtonShadow"="128 128 128"
"ButtonText"="0 0 0"
"GradientActiveTitle"="166 202 240"
"GradientInactiveTitle"="192 192 192"
"GrayText"="128 128 128"
"Hilight"="10 36 106"
"HilightText"="255 255 255"
"HotTrackingColor"="0 0 200"
"InactiveBorder"="212 208 200"
"InactiveTitle"="128 128 128"
"InactiveTitleText"="212 208 200"
"InfoText"="0 0 0"
"InfoWindow"="255 255 225"
"Menu"="212 208 200"
"MenuBar"="212 208 200"
"MenuHilight"="10 36 106"
"MenuText"="0 0 0"
"Scrollbar"="212 208 200"
"TitleText"="255 255 255"
"Window"="255 255 255"
"WindowFrame"="0 0 0"
"WindowText"="0 0 0"

[HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\ThemeManager]
"ThemeActive"="0"
"ColorName"=-
"DllName"=-
"LoadedBefore"=-
"SizeName"=-
REG
xvfb-run -a wine reg import "$TMPROOT/no-theme.reg" >/dev/null 2>&1 || true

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
xvfb-run -a -s "-screen 0 1280x900x24" bash -lc '
    set -e
    shot() {
        xdotool mousemove 1250 880 2>/dev/null || true
        sleep 0.15
        if command -v import >/dev/null 2>&1; then
            import -window root "$1" 2>/dev/null || true
        elif command -v ffmpeg >/dev/null 2>&1; then
            ffmpeg -loglevel error -f x11grab -video_size 1280x900 \
                -i "$DISPLAY" -frames:v 1 -y "$1" 2>/dev/null || true
        fi
    }
    key() { xdotool key --delay 80 "$1" 2>/dev/null || true; }
    click() { xdotool mousemove "$1" "$2" click 1 2>/dev/null || true; }
    wine dist/SalaatJournal.exe &
    APP_PID=$!
    for i in $(seq 1 40); do
        sleep 0.5
        if xdotool search --name "Salaat Journal" >/dev/null 2>&1; then break; fi
    done
    sleep 2
    shot tests/out/today.png
    WID=$(xdotool search --name "Salaat Journal" | head -n 1 || true)
    if [ -n "$WID" ]; then
        xdotool windowfocus --sync "$WID" 2>/dev/null || xdotool windowactivate --sync "$WID" 2>/dev/null || true
        # Context menu on Today list.
        xdotool mousemove 200 200 click 3
        sleep 0.7
        shot tests/out/context_today.png
        key Escape
        sleep 0.4
        # History and Summary tabs.
        key ctrl+2
        sleep 0.8
        shot tests/out/history.png
        xdotool mousemove 200 160 click 3
        sleep 0.7
        shot tests/out/context_history.png
        key Escape
        sleep 0.4
        key F2
        sleep 0.8
        shot tests/out/edit.png
        key Escape
        sleep 0.4
        key ctrl+3
        sleep 0.8
        shot tests/out/summary.png
        key ctrl+1
        sleep 0.5
        # Add qada record dialog: Журнал -> Добавить запись када…
        click 25 39
        sleep 0.4
        click 80 125
        sleep 0.8
        shot tests/out/qada.png
        key Escape
        sleep 0.4
        # Initial qada dialog: Журнал -> Начальный долг када…
        click 25 39
        sleep 0.4
        click 80 142
        sleep 0.8
        shot tests/out/initial_qada.png
        key Escape
        sleep 0.4
        # Settings property sheet and its five pages.
        click 180 39
        sleep 0.4
        key Down
        key Return
        sleep 1
        CFG=$(xdotool search --name "Параметры Salaat Journal" | head -n 1 || true)
        if [ -n "$CFG" ]; then
            eval "$(xdotool getwindowgeometry --shell "$CFG")"
            shot tests/out/settings_location.png
            click $((X + 154)) $((Y + 20))
            sleep 0.6
            shot tests/out/settings_calc.png
            click $((X + 211)) $((Y + 20))
            sleep 0.6
            shot tests/out/settings_journal.png
            click $((X + 282)) $((Y + 20))
            sleep 0.6
            shot tests/out/settings_reminders.png
            click $((X + 357)) $((Y + 20))
            sleep 0.6
            shot tests/out/settings_adjust.png
            # City dialog from Location page.
            click $((X + 68)) $((Y + 20))
            sleep 0.5
            click $((X + 499)) $((Y + 90))
            sleep 1
            shot tests/out/city.png
            key Escape
            sleep 0.5
            key Escape
            sleep 0.5
        fi
        # About dialog (F1).
        key F1
        sleep 0.8
        shot tests/out/about.png
        key Return
        sleep 0.5
    fi
    kill $APP_PID 2>/dev/null || true
    sleep 1
'
wineserver -k 2>/dev/null || true

echo "== app smoke (English) =="
DATA_EN="$TMPROOT/data_en"
mkdir -p "$DATA_EN"
printf '{"layout_version":4,"language":"en"}' > "$DATA_EN/settings.json"
export SALAAT_JOURNAL_DATA_DIR="Z:$(echo "$DATA_EN" | sed 's#/#\\\\#g')"
xvfb-run -a -s "-screen 0 1280x900x24" bash -lc '
    set -e
    shot() {
        xdotool mousemove 1250 880 2>/dev/null || true
        sleep 0.15
        if command -v import >/dev/null 2>&1; then
            import -window root "$1" 2>/dev/null || true
        elif command -v ffmpeg >/dev/null 2>&1; then
            ffmpeg -loglevel error -f x11grab -video_size 1280x900 \
                -i "$DISPLAY" -frames:v 1 -y "$1" 2>/dev/null || true
        fi
    }
    key() { xdotool key --delay 80 "$1" 2>/dev/null || true; }
    wine dist/SalaatJournal.exe &
    APP_PID=$!
    for i in $(seq 1 40); do
        sleep 0.5
        if xdotool search --name "Salaat Journal" >/dev/null 2>&1; then break; fi
    done
    sleep 2
    shot tests/out/today_en.png
    WID=$(xdotool search --name "Salaat Journal" | head -n 1 || true)
    if [ -n "$WID" ]; then
        xdotool windowfocus --sync "$WID" 2>/dev/null || xdotool windowactivate --sync "$WID" 2>/dev/null || true
        key ctrl+2
        sleep 0.8
        shot tests/out/history_en.png
    fi
    kill $APP_PID 2>/dev/null || true
    sleep 1
'
wineserver -k 2>/dev/null || true
echo "Screenshots: tests/out/*.png"
