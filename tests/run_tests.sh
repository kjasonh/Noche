#!/usr/bin/env bash
# Regression test runner for Noche.
#
# Usage: bash tests/run_tests.sh [path/to/noche]
#   The executable is taken from the first argument, then $NOCHE_BIN,
#   then defaults to build/noche.
#
# tests/ok/*.nch   must exit with 0 and print exactly the matching .expected
# tests/err/*.nch  must exit with 1 and print exactly the matching .expected
# (stdout and stderr are merged; carriage returns are ignored)

BIN="${1:-${NOCHE_BIN:-build/noche}}"
if [ ! -f "$BIN" ] && [ -f "$BIN.exe" ]; then BIN="$BIN.exe"; fi
if [ ! -f "$BIN" ]; then
    echo "error: executable not found: $BIN" >&2
    echo "usage: bash tests/run_tests.sh [path/to/noche]" >&2
    exit 2
fi
BIN="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"

cd "$(dirname "$0")/.." || exit 2

pass=0
fail=0

run_dir() {
    local dir="$1" want_code="$2" f name expected actual code
    for f in tests/"$dir"/*.nch; do
        [ -e "$f" ] || continue
        name="$dir/$(basename "$f" .nch)"
        if [ ! -f "${f%.nch}.expected" ]; then
            echo "FAIL  $name (missing .expected file)"
            fail=$((fail + 1))
            continue
        fi
        expected="$(tr -d '\r' < "${f%.nch}.expected")"
        actual="$("$BIN" "$f" 2>&1)"
        code=$?
        actual="$(printf '%s' "$actual" | tr -d '\r')"
        if [ "$code" -ne "$want_code" ]; then
            echo "FAIL  $name (exit code $code, expected $want_code)"
            fail=$((fail + 1))
        elif [ "$actual" != "$expected" ]; then
            echo "FAIL  $name (output differs)"
            diff <(printf '%s\n' "$expected") <(printf '%s\n' "$actual") | sed 's/^/        /'
            fail=$((fail + 1))
        else
            echo "PASS  $name"
            pass=$((pass + 1))
        fi
    done
}

run_dir ok 0
run_dir err 1

echo
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
