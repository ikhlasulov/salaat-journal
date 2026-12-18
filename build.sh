#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

ENGINE_DLL="${ENGINE_DLL:-../salaattime-engine/build/SalaatTime.dll}"
if [[ ! -f "$ENGINE_DLL" ]]; then
    echo "SalaatTime.dll not found at $ENGINE_DLL." >&2
    echo "Build it with ../salaattime-engine/build.sh first or pass ENGINE_DLL=..." >&2
    exit 1
fi

make -j"$(nproc)" ENGINE_DLL="$ENGINE_DLL" all test-dll
echo
echo "Application: dist/SalaatJournal.exe + dist/SalaatTime.dll"
echo "Tests:       build/test_journal.exe"
