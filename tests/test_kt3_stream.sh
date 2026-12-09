#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
cd "$ROOT"
${CC:-gcc} -std=c99 -Wall -Wextra -Wpedantic main.c -lm -o "$TMP/course_project"
"$TMP/course_project" --file kt3_measurements.txt --mode compact >"$TMP/valid"
grep -F "8.25" "$TMP/valid" >/dev/null
grep -F "45.35" "$TMP/valid" >/dev/null
grep -F "61.50" "$TMP/valid" >/dev/null
grep -F "обработано=3, отклонено=0" "$TMP/valid" >/dev/null
grep -F "количество=3" "$TMP/valid" >/dev/null
set +e
"$TMP/course_project" --file kt3_measurements_invalid.txt >"$TMP/invalid" 2>"$TMP/errors"
rc=$?
set -e
[ "$rc" -eq 2 ]
grep -F "обработано=2, отклонено=3" "$TMP/invalid" >/dev/null
printf '1.0\n3.30\n4.0\n' | "$TMP/course_project" --file - >"$TMP/stdin"
grep -F "обработано=3, отклонено=0" "$TMP/stdin" >/dev/null
printf '1.0\n3.30\n4.0\n' | "$TMP/course_project" --file >"$TMP/stdin_no_path"
grep -F "обработано=3, отклонено=0" "$TMP/stdin_no_path" >/dev/null
printf '1\n4.0\n4\n' | "$TMP/course_project" >"$TMP/menu"
grep -F "Q = 61.50" "$TMP/menu" >/dev/null
printf '3\n1.2\n3.8\n4\n' | "$TMP/course_project" >"$TMP/settings"
grep -F "Параметры контроля обновлены" "$TMP/settings" >/dev/null
printf '# comments only\n\n' >"$TMP/empty"
set +e
"$TMP/course_project" --file "$TMP/empty" >"$TMP/eout" 2>"$TMP/eerr"
rc=$?
set -e
[ "$rc" -eq 1 ]
set +e
"$TMP/course_project" --file "$TMP/missing" >/dev/null 2>"$TMP/merr"
rc=$?
set -e
[ "$rc" -eq 1 ]
"$TMP/course_project" --file kt3_measurements.txt --low 1.2 --high 3.8 >"$TMP/bounds"
grep -F "CONTROL=1" "$TMP/bounds" >/dev/null
echo "Course project tests: OK"
