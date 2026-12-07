#!/bin/sh
# Compatibility entry point. The actual report lives in the diagnostics tool.
set -eu
if [ -x /usr/sbin/pb626-diagnostics ]; then
    exec /usr/sbin/pb626-diagnostics --memory
fi
exec sh "$(dirname "$0")/../diagnostics/pb626-diagnostics" --memory
