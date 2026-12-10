#!/bin/sh
# Compatibility entry point. The actual report lives in the diagnostics tool.
set -eu
source="$(dirname "$0")/../diagnostics/pb626-diagnostics"
if [ -r "$source" ]; then
    exec sh "$source" --memory
fi
exec /usr/sbin/pb626-diagnostics --memory
