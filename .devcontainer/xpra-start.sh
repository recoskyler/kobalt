#!/bin/bash
# Starts an Xpra session on $DISPLAY with the HTML5 client on port 14500.
# Open http://localhost:14500 in a browser, then launch the app, e.g.
#   build/desktop-linux/Kobalt
# Usage: kobalt-xpra [start|stop|status]
set -euo pipefail
display=${DISPLAY:-:100}
port=${XPRA_PORT:-14500}
case "${1:-start}" in
    start)
        if xpra list 2>/dev/null | grep -q "LIVE session at $display"; then
            echo "Xpra already running on $display (http://localhost:$port)"
            exit 0
        fi
        xpra start "$display" \
            --bind-tcp=0.0.0.0:"$port" --html=on \
            --daemon=yes --notifications=no --pulseaudio=no --audio=no \
            --mdns=no --webcam=no --printing=no --file-transfer=no \
            --systemd-run=no --start-via-proxy=no \
            --log-dir=/tmp
        echo "Xpra on $display: http://localhost:$port"
        ;;
    stop) xpra stop "$display" ;;
    status) xpra list ;;
    *) echo "Usage: kobalt-xpra [start|stop|status]" >&2; exit 2 ;;
esac
