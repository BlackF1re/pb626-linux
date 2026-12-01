# Advisory terminal defaults; individual applications may ignore these.
if [ -z "${SSH_CONNECTION:-}" ] && [ "${TERM:-}" = pb626-mono ]; then
    export NO_COLOR=1 CLICOLOR=0
fi
