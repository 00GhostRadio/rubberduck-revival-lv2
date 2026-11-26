#!/bin/bash
# Launch RubDuck Standalone on the Zynthian VNC display (:1).
# Usage: rubduck-standalone.sh [start|stop|status]
set -euo pipefail

NAME=RubDuck
BIN="${RDBIN:-/opt/rubduck/RubDuck}"
DISPLAY_VNC="${RUBDUCK_DISPLAY:-:1}"
PIDFILE=/run/rubduck-standalone.pid
LOG=/var/log/rubduck-standalone.log

start() {
    if [[ -f "$PIDFILE" ]] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
        echo "$NAME already running (pid $(cat "$PIDFILE"))"
        return 0
    fi
    if [[ ! -x "$BIN" ]]; then
        echo "missing binary: $BIN" >&2
        exit 1
    fi
    export DISPLAY="$DISPLAY_VNC"
    # Prefer JACK so audio joins the Zynthian graph.
    export JUCE_DISABLE_AUDIOUNITS=1
    nohup "$BIN" >>"$LOG" 2>&1 &
    echo $! >"$PIDFILE"
    echo "$NAME started pid $! on DISPLAY=$DISPLAY_VNC"
    echo "Open noVNC :6081 — Options → audio device → JACK if needed."
}

stop() {
    if [[ -f "$PIDFILE" ]]; then
        pid=$(cat "$PIDFILE")
        kill "$pid" 2>/dev/null || true
        rm -f "$PIDFILE"
        echo "stopped $pid"
    fi
    pkill -f "/opt/rubduck/RubDuck" 2>/dev/null || true
}

status() {
    if [[ -f "$PIDFILE" ]] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
        echo "running pid $(cat "$PIDFILE")"
    else
        echo "stopped"
        return 1
    fi
}

case "${1:-start}" in
    start) start ;;
    stop) stop ;;
    status) status ;;
    restart) stop; start ;;
    *) echo "usage: $0 {start|stop|status|restart}" >&2; exit 2 ;;
esac
