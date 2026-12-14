#!/bin/bash
set -eu
cd "$(dirname "$0")"
exec python3 ./run_bluetooth_check.py "$@"
