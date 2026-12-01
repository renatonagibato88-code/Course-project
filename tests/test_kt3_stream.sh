#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
cd "$ROOT"
${CC:-gcc} -std=c99 -Wall -Wextra -Wpedantic kt3_stream.c -lm -o "$TMP/kt3_stream"
"$TMP/kt3_stream" --file kt3_measurements.txt --mode compact >"$TMP/valid"
grep -F "8.25" "$TMP/valid" >/dev/null
grep -F "45.35" "$TMP/valid" >/dev/null
grep -F "61.50" "$TMP/valid" >/dev/null
grep -F "processed=3, rejected=0" "$TMP/valid" >/dev/null
set +e
"$TMP/kt3_stream" --file kt3_measurements_invalid.txt >"$TMP/invalid" 2>"$TMP/errors"
rc=$?
set -e
[ "$rc" -eq 2 ]
grep -F "processed=2, rejected=3" "$TMP/invalid" >/dev/null
printf '# comments only\n\n' >"$TMP/empty"
set +e
"$TMP/kt3_stream" --file "$TMP/empty" >"$TMP/eout" 2>"$TMP/eerr"
rc=$?
set -e
[ "$rc" -eq 1 ]
grep -F "empty" "$TMP/eerr" >/dev/null
set +e
"$TMP/kt3_stream" --file "$TMP/missing" >/dev/null 2>"$TMP/merr"
rc=$?
set -e
[ "$rc" -eq 1 ]
echo "KT3 stream tests: OK"
