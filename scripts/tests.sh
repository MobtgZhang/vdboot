#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
case "${1:-all}" in
    all) exec make test ;;
    unit) exec make test-unit ;;
    build) exec make all ;;
    qemu|qemu-boot|qemu-serial) exec make test-qemu ;;
    qemu-visual) exec make run ;;
    clean) exec make clean ;;
    *) printf 'Usage: %s [all|unit|build|qemu|qemu-visual|clean]\n' "$0" >&2; exit 2 ;;
esac
