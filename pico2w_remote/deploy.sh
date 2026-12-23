#!/bin/sh
# Copy this project's settings and firmware to the Pico, then restart it.
set -e

if [ "$#" -gt 1 ]; then
    printf 'Usage: %s [serial-port]\n' "$0" >&2
    exit 2
fi

# Use files next to this script, even when it is run from another folder.
cd "$(dirname "$0")"

if [ ! -r settings.json ]; then
    echo "Missing or unreadable settings.json. See the README for Wi-Fi setup." >&2
    exit 1
fi

if [ -n "${MPREMOTE:-}" ]; then
    mpremote="$MPREMOTE"
elif [ -x .venv/bin/mpremote ]; then
    mpremote=.venv/bin/mpremote
else
    mpremote=mpremote
fi

if ! command -v "$mpremote" >/dev/null 2>&1; then
    echo "mpremote not found. See the README for installation steps." >&2
    exit 1
fi

port="${1:-auto}"
echo "Copying firmware to the Pico and restarting it..."
# The + separates mpremote commands so both use the same selected Pico.
"$mpremote" connect "$port" fs cp settings.json pixelblaze.py main.py :/ + reset
echo "Done. The Pico will start the button program automatically."
