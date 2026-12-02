#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
target=${1:-build}
if [ "$#" -ne 0 ]; then shift; fi
case "$target" in
    build|all) exec make all "$@" ;;
    clean|run|test|legacy) exec make "$target" "$@" ;;
    *) printf 'Usage: %s [build|clean|run|test|legacy] [MAKE_OPTIONS...]\n' "$0" >&2; exit 2 ;;
esac
