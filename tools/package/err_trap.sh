# Sourced by the package scripts after set -euo pipefail (BT-109, docs/launcher.md, Mac signing):
# a command that stops the script says where first ("<script>:<line>: stopped, exit <n>: <command>"), and `step`
# logs a step's start ("<script>: <words>"). Both on stderr. Bash 3.2 (the Mac's /bin/bash) included.
set -o errtrace
trap 'rc=$?; printf "%s:%s: stopped, exit %s: %s\n" "${BASH_SOURCE[0]##*/}" "$LINENO" "$rc" "$BASH_COMMAND" >&2; exit "$rc"' ERR
step() { printf '%s: %s\n' "${BASH_SOURCE[1]##*/}" "$*" >&2; }
