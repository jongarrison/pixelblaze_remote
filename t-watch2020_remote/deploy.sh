#!/bin/sh
set -eu

cd "$(dirname "$0")"

target=upload
if [ "${1:-}" = "--settings" ]; then
    target=uploadfs
    shift
    if [ ! -r data/settings.json ]; then
        echo "Missing or unreadable data/settings.json. See README.md for Wi-Fi setup." >&2
        exit 1
    fi
fi

port="${1:-}"
if [ "$#" -gt 1 ] || [ "${port#-}" != "$port" ]; then
    echo "Usage: $0 [--settings] [serial-port]" >&2
    exit 2
fi

if command -v pio >/dev/null 2>&1; then
    pio=pio
elif [ -x "$HOME/.platformio/penv/bin/pio" ]; then
    pio="$HOME/.platformio/penv/bin/pio"
else
    echo "PlatformIO not found. Install the PlatformIO IDE extension or PlatformIO Core." >&2
    exit 1
fi

# Let PlatformIO detect the watch unless the user selects a port.
if [ "$#" -eq 1 ]; then
    exec "$pio" run -t "$target" --upload-port "$1"
fi
exec "$pio" run -t "$target"
