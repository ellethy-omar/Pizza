#!/usr/bin/env bash
# Test runner (owner: M1; Phase 2 task T1.5).
#
#   bash tests/run_tests.sh [./pizza] [--update]
#
# Suites (a missing or empty folder is skipped):
#   tests/lexer/NAME.pz     token dump must equal NAME.tokens;
#                           exit status must be 1 for err_*.pz, else 0
#   tests/valid/*.pz        must compile with no errors (exit 0)
#   tests/invalid/*.pz      must fail (exit 1)
#   tests/syntax/NAME.pz    lexical + syntax error lines of the report must
#                           equal NAME.expected exactly; exit 1
#   tests/semantic/NAME.pz  semantic error + warning lines must equal
#                           NAME.expected exactly; exit 1 if the file expects
#                           a "Semantic error" line, else 0
#   tests/quads/NAME.pz     quadruples (written with -o) must equal NAME.quads
#                           exactly; exit 0
#   cli                     usage and I/O errors
#
# --update rewrites the .tokens, .expected and .quads golden files from the current
# output instead of comparing. Review the git diff before committing it.

BIN=./pizza
UPDATE=0
for arg in "$@"; do
    case "$arg" in
        --update) UPDATE=1 ;;
        *)        BIN=$arg ;;
    esac
done

DIR=$(cd "$(dirname "$0")" && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

total_pass=0
total_fail=0
pass=0
fail=0
summary=""

ok()  { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); echo "FAIL: $1"; }

# end_suite NAME: record and reset the counters of the suite just run
end_suite() {
    if [ $((pass + fail)) -gt 0 ]; then
        summary+=$(printf '  %-9s passed %3d, failed %3d' "$1" "$pass" "$fail")$'\n'
    fi
    total_pass=$((total_pass + pass))
    total_fail=$((total_fail + fail))
    pass=0
    fail=0
}

# compare NAME EXPECTED_FILE ACTUAL_FILE: diff, or rewrite with --update
compare() {
    if [ "$UPDATE" -eq 1 ]; then
        cp "$3" "$2"
        ok
    elif [ ! -f "$2" ]; then
        bad "$1 (missing $(basename "$2"))"
    elif ! diff -u "$2" "$3" > /dev/null; then
        bad "$1 (output differs)"
        diff -u "$2" "$3" | head -20
    else
        ok
    fi
}

LEXSYN='^(Lexical error|Syntax error) at line '
SEMWARN='^(Semantic error|Warning) at line '

shopt -s nullglob

# ---- lexer: token stream ------------------------------------------------
for src in "$DIR"/lexer/*.pz; do
    name=$(basename "$src" .pz)
    expected="$DIR/lexer/$name.tokens"

    if [ ! -f "$expected" ]; then
        bad "lexer/$name (missing $name.tokens)"
        continue
    fi

    actual=$("$BIN" --tokens "$src" 2>&1); status=$?
    want=0; case "$name" in err_*) want=1 ;; esac

    if [ "$status" -ne "$want" ]; then
        bad "lexer/$name (exit $status, expected $want)"
    elif [ "$UPDATE" -eq 1 ]; then
        printf '%s\n' "$actual" > "$expected"
        ok
    elif ! diff -u "$expected" <(printf '%s\n' "$actual") > /dev/null; then
        bad "lexer/$name (token stream differs)"
        diff -u "$expected" <(printf '%s\n' "$actual") | head -20
    else
        ok
    fi
done
end_suite lexer

# ---- valid / invalid: exit status only ----------------------------------
for src in "$DIR"/valid/*.pz; do
    "$BIN" "$src" > /dev/null 2>&1; status=$?
    if [ "$status" -eq 0 ]; then ok; else bad "valid/$(basename "$src") (exit $status, expected 0)"; fi
done
end_suite valid

for src in "$DIR"/invalid/*.pz; do
    "$BIN" "$src" > /dev/null 2>&1; status=$?
    if [ "$status" -eq 1 ]; then ok; else bad "invalid/$(basename "$src") (exit $status, expected 1)"; fi
done
end_suite invalid

# ---- syntax: exact lexical and syntax error lines -----------------------
for src in "$DIR"/syntax/*.pz; do
    name=$(basename "$src" .pz)
    "$BIN" "$src" > "$TMP/report" 2> /dev/null; status=$?
    grep -E "$LEXSYN" "$TMP/report" > "$TMP/actual"
    if [ "$status" -ne 1 ]; then
        bad "syntax/$name (exit $status, expected 1)"
    else
        compare "syntax/$name" "$DIR/syntax/$name.expected" "$TMP/actual"
    fi
done
end_suite syntax

# ---- semantic: exact semantic error and warning lines -------------------
for src in "$DIR"/semantic/*.pz; do
    name=$(basename "$src" .pz)
    expected="$DIR/semantic/$name.expected"
    "$BIN" "$src" > "$TMP/report" 2> /dev/null; status=$?
    grep -E "$SEMWARN" "$TMP/report" > "$TMP/actual"
    if grep -qE "$LEXSYN" "$TMP/report"; then
        bad "semantic/$name (has lexical or syntax errors; move it to tests/syntax)"
        continue
    fi
    if [ "$UPDATE" -eq 1 ]; then
        compare "semantic/$name" "$expected" "$TMP/actual"
        continue
    fi
    want=0
    if [ -f "$expected" ] && grep -q '^Semantic error' "$expected"; then want=1; fi
    if [ "$status" -ne "$want" ]; then
        bad "semantic/$name (exit $status, expected $want)"
    else
        compare "semantic/$name" "$expected" "$TMP/actual"
    fi
done
end_suite semantic

# ---- quads: exact quadruples --------------------------------------------
for src in "$DIR"/quads/*.pz; do
    name=$(basename "$src" .pz)
    "$BIN" -o "$TMP/actual" "$src" > /dev/null 2>&1; status=$?
    if [ "$status" -ne 0 ]; then
        bad "quads/$name (exit $status, expected 0)"
    else
        compare "quads/$name" "$DIR/quads/$name.quads" "$TMP/actual"
    fi
done
end_suite quads

# ---- cli: usage and I/O errors exit 2 -----------------------------------
expect() {
    want=$1; shift
    "$BIN" "$@" > /dev/null 2>&1; s=$?
    if [ "$s" -eq "$want" ]; then ok; else bad "cli: pizza $* (exit $s, expected $want)"; fi
}

expect 2
expect 2 --tokens
expect 2 "$DIR/lexer/does_not_exist.pz"
expect 2 --tokens "$DIR/lexer/does_not_exist.pz"
expect 2 "$DIR/lexer/demo.pz" "$DIR/lexer/demo.pz"
expect 2 -o
expect 2 --no-such-option "$DIR/lexer/demo.pz"
expect 2 --tokens -o "$TMP/q" "$DIR/lexer/demo.pz"
expect 2 -o "$TMP/no/such/dir/q" "$DIR/lexer/demo.pz"
expect 0 --help

# -o must never erase the program, however its path is written
cp "$DIR/valid/m2_literals.pz" "$TMP/program.pz"
ln -s program.pz "$TMP/link.pz"
for out in program.pz ./program.pz link.pz; do
    expect 2 -o "$TMP/$out" "$TMP/program.pz"
    if cmp -s "$DIR/valid/m2_literals.pz" "$TMP/program.pz"; then ok
    else bad "cli: -o $out changed the source file"; fi
done
end_suite cli

printf '%s' "$summary"
echo "passed: $total_pass, failed: $total_fail"
[ "$total_fail" -eq 0 ]
