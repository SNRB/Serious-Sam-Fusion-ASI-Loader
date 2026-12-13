#!/bin/sh
# Runs every mode of the six harnesses against the exes in $1 (default /mnt/user-data/uploads) with the built plugin:
# Sam2017_SeriousEditorOLD.exe / Sam2017_UnrestrictedOLD.exe (7 June 2019), Sam2017_SeriousEditor.exe /
# Sam2017_Unrestricted.exe (19 November 2026), Sam2017_SeriousEditor_1.exe / Sam2017_Unrestricted_1.exe (27 November 2026).
U=${1:-/mnt/user-data/uploads}
P=../src/out/Sam2017_SS4Vehicles.asi
cd "$(dirname "$0")"
fail=0
for h in "harness Sam2017_SeriousEditorOLD.exe" "harness26 Sam2017_SeriousEditor.exe" "harness26b Sam2017_SeriousEditor_1.exe" \
         "harness_game Sam2017_UnrestrictedOLD.exe" "harness_game26 Sam2017_Unrestricted.exe" \
         "harness_game26b Sam2017_Unrestricted_1.exe"; do
    set -- $h
    for m in full cookie late twice conflict relied member otherexe wrongbuild; do
        out=$(timeout 600 ./$1 $U/$2 $P $m 2>&1)
        last=$(printf '%s\n' "$out" | tail -n 1)
        case "$last" in
            *": 0 failure(s)") printf '%-15s %-10s ok   (%s checks)\n' $1 $m $(printf '%s\n' "$out" | grep -c '^  ok ') ;;
            *) printf '%-15s %-10s FAIL %s\n' $1 $m "$last"; printf '%s\n' "$out" | grep -E 'FAIL|CRASH|TRAP' | head -5; fail=1 ;;
        esac
    done
done
exit $fail
