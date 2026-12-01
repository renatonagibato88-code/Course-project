#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM

cd "$ROOT_DIR"
CC=${CC:-gcc}
"$CC" -std=c99 -Wall -Wextra -Wpedantic main.c -lm -o "$TMP_DIR/course_project"

"$TMP_DIR/course_project" --file measurements.txt --mode compact >"$TMP_DIR/valid.out"
grep -F "1.000" "$TMP_DIR/valid.out" >/dev/null
grep -F "8.25" "$TMP_DIR/valid.out" >/dev/null
grep -F "45.35" "$TMP_DIR/valid.out" >/dev/null
grep -F "61.50" "$TMP_DIR/valid.out" >/dev/null
grep -F "успешно обработано — 3; отклонено — 0" "$TMP_DIR/valid.out" >/dev/null

set +e
"$TMP_DIR/course_project" --file measurements_invalid.txt --mode compact >"$TMP_DIR/invalid.out" 2>"$TMP_DIR/invalid.err"
status=$?
set -e
[ "$status" -eq 2 ]
grep -F "успешно обработано — 2; отклонено — 3" "$TMP_DIR/invalid.out" >/dev/null

printf '# only comments\n\n' >"$TMP_DIR/empty.txt"
set +e
"$TMP_DIR/course_project" --file "$TMP_DIR/empty.txt" >"$TMP_DIR/empty.out" 2>"$TMP_DIR/empty.err"
status=$?
set -e
[ "$status" -eq 1 ]
grep -F "файл пуст" "$TMP_DIR/empty.err" >/dev/null

set +e
"$TMP_DIR/course_project" --file "$TMP_DIR/does-not-exist.txt" >"$TMP_DIR/missing.out" 2>"$TMP_DIR/missing.err"
status=$?
set -e
[ "$status" -eq 1 ]
grep -F "Ошибка открытия входного файла" "$TMP_DIR/missing.err" >/dev/null

"$TMP_DIR/course_project" --help >"$TMP_DIR/help.out"
grep -F -- "--mode MODE" "$TMP_DIR/help.out" >/dev/null

echo "KT3 tests: OK"
