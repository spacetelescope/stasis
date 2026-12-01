#!/usr/bin/env bash

sourcedirs="src/lib"
symbols=$(grep -Ehor '^(\w+) [A-Za-z0-9_]+\(.*\).*\{$' "$sourcedirs" | sed -r -e 's/.* (.*)\(.*\).*/\1/')
test_sources=$(find tests -type f -name 'test_*.c' -print0 | xargs -0)

tested_count=0
untested_count=0
total_count=0
for symbol in $symbols; do
    ((total_count++))
    if ! grep "$symbol" $test_sources &>/dev/null; then
        echo "$symbol"
        ((untested_count++))
        continue
    fi
    ((tested_count++))
done

echo
echo "symbols  : $total_count"
echo "tested   : $tested_count"
echo "untested : $untested_count"
