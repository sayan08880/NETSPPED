#!/bin/bash

APP_DIR="/home/sayan/.AI/NETSPEED"
APP="$APP_DIR/build/NETSPEED"

if [ ! -x "$APP" ]; then
    echo "NETSPEED application not found. Building..."
    cmake --build "$APP_DIR/build" -j"$(nproc)" || exit 1
fi

exec "$APP" "$@"
