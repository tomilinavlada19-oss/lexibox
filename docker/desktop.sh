#!/bin/sh
set -eu

if [ "${LEXIBOX_X_ACTIVE:-}" != 1 ]; then
    export LEXIBOX_X_ACTIVE=1
    exec xvfb-run -a -s '-screen 0 1280x900x24 -nolisten tcp' /bin/sh "$0"
fi

openbox >/tmp/openbox.log 2>&1 &
x11vnc -display "$DISPLAY" -localhost -rfbport 5900 -forever -shared -nopw \
    >/tmp/x11vnc.log 2>&1 &
websockify --web /usr/share/novnc 6080 localhost:5900 &
exec "${LEXIBOX_BIN:-/usr/local/bin/lexibox}"
