# Local graphical terminals use the monochrome terminfo entry. Keep remote
# terminals and the USB serial console unchanged; their capabilities differ.
if [ -z "${SSH_CONNECTION:-}" ] && [ -z "${SSH_TTY:-}" ]; then
    case "${TERM:-}" in
        xterm|xterm-color|xterm-256color|vte|vte-256color)
            if [ -n "${DISPLAY:-}" ]; then export TERM=pb626-mono; fi ;;
    esac
    if [ "${TERM:-}" = pb626-mono ]; then
        export NO_COLOR=1 CLICOLOR=0
        unset COLORTERM CLICOLOR_FORCE
    fi
fi
