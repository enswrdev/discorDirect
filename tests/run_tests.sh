#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

CC="${CC:-gcc}"
OUT_DIR="${TMPDIR:-/tmp}/discorddirect-tests"
mkdir -p "$OUT_DIR"

"$CC" -std=c99 -Wall -Wextra -Wpedantic -D_GNU_SOURCE \
    -DHAVE_GETLINE=1 -DHAVE_GETDELIM=1 \
    -I src src/blackwhitelist.c src/tls_sni.c src/dns_query.c tests/test_isolation.c \
    -o "$OUT_DIR/test_isolation"

"$OUT_DIR/test_isolation"
