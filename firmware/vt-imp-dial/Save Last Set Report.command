#!/bin/bash
# RC32: kept so the old command still works. It runs Save Dial Report.
exec /bin/bash "$(dirname "$0")/Save Dial Report.command" "$@"
