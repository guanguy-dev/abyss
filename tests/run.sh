#!/bin/sh
# run.sh — every test is a program plus the exact output it must produce.
cd "$(dirname "$0")/.."
LIB=build/libabyss.abi
pass=0; fail=0

for t in tests/*.ab; do
    name=$(basename "$t" .ab)
    exp="tests/$name.expected"
    [ -f "$exp" ] || continue
    if [ -f "${t%.ab}.lib" ]; then args="-l $LIB"; else args=""; fi
    out=$(./abyss run "$t" $args 2>/dev/null)
    if [ "$out" = "$(cat "$exp")" ]; then
        pass=$((pass+1)); printf '  ok   %s\n' "$name"
    else
        fail=$((fail+1)); printf '  FAIL %s\n' "$name"
        printf '    got: %s\n' "$(printf '%s' "$out" | head -c 200)"
        printf '    want:%s\n' "$(printf '%s' "$(cat "$exp")" | head -c 200)"
    fi
done
printf '\n%d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
