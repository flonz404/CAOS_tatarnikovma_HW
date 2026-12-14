#!/bin/sh
cd "$(dirname "$0")" || exit 1
compiler=${CC:-gcc}
mkdir -p build/bin || exit 1
for role in server client observer; do
    "$compiler" -std=c11 -Wall -Wextra -Wpedantic "src/$role.c" src/hotel.c -o "build/bin/hotel_$role" || exit 1
done
python3 tests/run_tests.py
