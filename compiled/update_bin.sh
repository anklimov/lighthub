#!/bin/sh
exec python3 "$(dirname "$0")/firmware.py" update "$@"
