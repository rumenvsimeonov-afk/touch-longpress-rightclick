#!/usr/bin/env bash

set -euo pipefail

PROJECT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
INSTALL_DEPS=1
AUTOSTART=1
UNINSTALL=0

DEVICE_NAME="ILITEK ILITEK-TP"
OUTPUT_NAME=""
HOLD_MS=560
MOVE_PX=32
DOUBLE_CLICK_TIME=650
DOUBLE_CLICK_DISTANCE=32
VERBOSE=0

usage()
{
    cat <<'EOF'
Usage:
  ./install-touch-longpress-rightclick.sh [options]

Options:
  --device NAME       Touchscreen XInput name. Default: ILITEK ILITEK-TP
  --output NAME       Optional xrandr output, for example HDMI-2
  --hold-ms MS        Long-press time. Default: 560
  --move-px PX        Tap movement tolerance. Default: 32
  --no-deps           Do not install build dependencies
  --no-autostart      Install the binary only
  --verbose           Enable helper diagnostic logging
  --uninstall         Remove installed files and autostart entry
  --help              Show this help
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
    --device)
        DEVICE_NAME=$2
        shift 2
        ;;
    --output)
        OUTPUT_NAME=$2
        shift 2
        ;;
    --hold-ms)
        HOLD_MS=$2
        shift 2
        ;;
    --move-px)
        MOVE_PX=$2
        shift 2
        ;;
    --no-deps)
        INSTALL_DEPS=0
        shift
        ;;
    --no-autostart)
        AUTOSTART=0
        shift
        ;;
    --verbose)
        VERBOSE=1
        shift
        ;;
    --uninstall)
        UNINSTALL=1
        shift
        ;;
    --help|-h)
        usage
        exit 0
        ;;
    *)
        printf 'Unknown argument: %s\n' "$1" >&2
        usage >&2
        exit 2
        ;;
    esac
done

if [ "$(id -u)" -eq 0 ]; then
    SUDO=()
elif command -v sudo >/dev/null 2>&1; then
    SUDO=(sudo)
else
    printf 'sudo is required when the script is not run as root.\n' >&2
    exit 1
fi

CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/touch-longpress-rightclick"
AUTOSTART_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/autostart"
CONFIG_FILE="$CONFIG_DIR/config"
DESKTOP_FILE="$AUTOSTART_DIR/touch-longpress-rightclick.desktop"

if [ "$UNINSTALL" -eq 1 ]; then
    pkill -u "$USER" -x touch-longpress-rightclick 2>/dev/null || true
    rm -f "$DESKTOP_FILE"
    rm -f "$CONFIG_FILE"
    rmdir "$CONFIG_DIR" 2>/dev/null || true
    "${SUDO[@]}" rm -f /usr/local/bin/touch-longpress-rightclick
    "${SUDO[@]}" rm -f /usr/local/bin/touch-longpress-rightclick-start
    printf 'Uninstalled touch-longpress-rightclick.\n'
    exit 0
fi

if [ "$INSTALL_DEPS" -eq 1 ] && command -v apt-get >/dev/null 2>&1; then
    "${SUDO[@]}" env DEBIAN_FRONTEND=noninteractive apt-get install -y \
        build-essential pkgconf libx11-dev libxi-dev libxtst-dev
fi

for command_name in make cc pkg-config; do
    if ! command -v "$command_name" >/dev/null 2>&1; then
        printf 'Required command not found: %s\n' "$command_name" >&2
        exit 1
    fi
done

make -C "$PROJECT_DIR"

"${SUDO[@]}" install -D -m 0755 \
    "$PROJECT_DIR/touch-longpress-rightclick" \
    /usr/local/bin/touch-longpress-rightclick
"${SUDO[@]}" install -D -m 0755 \
    "$PROJECT_DIR/touch-longpress-rightclick-start" \
    /usr/local/bin/touch-longpress-rightclick-start

if [ "$AUTOSTART" -eq 1 ]; then
    mkdir -p "$CONFIG_DIR" "$AUTOSTART_DIR"
    cat >"$CONFIG_FILE" <<EOF
TOUCH_LONGPRESS_DEVICE="$DEVICE_NAME"
TOUCH_LONGPRESS_OUTPUT="$OUTPUT_NAME"
TOUCH_LONGPRESS_HOLD_MS="$HOLD_MS"
TOUCH_LONGPRESS_MOVE_PX="$MOVE_PX"
TOUCH_LONGPRESS_RIGHT_BUTTON="3"
TOUCH_LONGPRESS_LEFT_BUTTON="1"
TOUCH_LONGPRESS_VERBOSE="$VERBOSE"
TOUCH_LONGPRESS_CONFIGURE_XFCE="1"
TOUCH_LONGPRESS_DOUBLE_CLICK_TIME="$DOUBLE_CLICK_TIME"
TOUCH_LONGPRESS_DOUBLE_CLICK_DISTANCE="$DOUBLE_CLICK_DISTANCE"
EOF

    cat >"$DESKTOP_FILE" <<'EOF'
[Desktop Entry]
Type=Application
Name=Touch Long Press Right Click
Comment=Add tap click and long-press right click to X11 touchscreens
Exec=/usr/local/bin/touch-longpress-rightclick-start
Terminal=false
X-GNOME-Autostart-enabled=true
EOF
fi

printf 'Installed touch-longpress-rightclick.\n'
if [ "$AUTOSTART" -eq 1 ]; then
    printf 'Autostart file: %s\n' "$DESKTOP_FILE"
    printf 'Config file: %s\n' "$CONFIG_FILE"
fi
printf 'Run now with:\n'
printf '  /usr/local/bin/touch-longpress-rightclick-start\n'
