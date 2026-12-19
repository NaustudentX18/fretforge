#!/usr/bin/env bash
# Render FretForge's 320x170 screens headlessly into screenshots/<view>.png.
# Usage: scripts/screenshot-views.sh [output-dir]
# Requires build-desktop/fretforge (cmake --preset linux-x86-64 && cmake --build --preset linux-x86-64)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${FRETFORGE_BIN:-$ROOT/build-desktop/fretforge}"
OUT="${1:-$ROOT/screenshots}"
mkdir -p "$OUT"

if [[ ! -x "$BIN" ]]; then
    echo "Missing desktop binary: $BIN" >&2
    exit 1
fi
if ! command -v xvfb-run >/dev/null 2>&1; then
    echo "xvfb-run is required for headless screenshots" >&2
    exit 1
fi

VIEWS=(
    welcome home flash inputs inputs_map calibrate lights modes finish live
    settings settings_inputs settings_feel settings_lights settings_modes settings_app
    presets_target presets_lights presets_wiring guide advanced diagnostics about backups textedit
)

run_one() {
    local view="$1"
    local demo="ready"
    local extra=()
    case "$view" in
        flash) demo="bootrom" ;;
        live) extra=("FRETFORGE_DEMO_PRESS=green,strumup,star" "FRETFORGE_DEMO_TILT=1") ;;
    esac
    # Screenshot mode forces the mock device; HOME is isolated so user settings are untouched.
    local tmp_home
    tmp_home="$(mktemp -d)"
    SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy \
        HOME="$tmp_home" XDG_DATA_HOME="$tmp_home/.local/share" \
        xvfb-run -a -s "-screen 0 400x300x24" \
        env FRETFORGE_DEMO="$demo" FRETFORGE_VIEW="$view" \
            FRETFORGE_SCREENSHOT="$OUT/$view.png" "${extra[@]}" \
            "$BIN" >"$tmp_home/run.log" 2>&1 || {
                echo "Failed: $view" >&2
                tail -5 "$tmp_home/run.log" >&2 || true
                rm -rf "$tmp_home"
                return 1
            }
    rm -rf "$tmp_home"
}

for view in "${VIEWS[@]}"; do
    run_one "$view"
done

for view in "${VIEWS[@]}"; do
    [[ -s "$OUT/$view.png" ]] || { echo "Missing screenshot: $view" >&2; exit 1; }
done
echo "Wrote ${#VIEWS[@]} screenshots to $OUT"
