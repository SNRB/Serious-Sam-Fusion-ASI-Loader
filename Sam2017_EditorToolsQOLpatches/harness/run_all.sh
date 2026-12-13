#!/bin/sh
# Runs every mode of the three harnesses:
#   run_all.sh <editor of 7 June 2019> <editor of 19 November 2026> <editor of 27 November 2026> <plugin .asi>
cd "$(dirname "$0")"
OLD=${1:-Sam2017_SeriousEditorOLD.exe}; NEW=${2:-Sam2017_SeriousEditor.exe}; NEW2=${3:-Sam2017_SeriousEditor_1.exe}
ASI=${4:-../src/out/Sam2017_EditorToolsQOLpatches.asi}
fail=0
for h in "harness $OLD" "harness26 $NEW" "harness26b $NEW2"; do
    set -- $h
    for m in full baseline order late twice conflict conflictb relied reliedb noplace game wrongbuild; do
        out=$(timeout 600 ./$1 "$2" "$ASI" $m 2>&1)
        r=$?
        n=$(printf '%s\n' "$out" | grep -c '^  ok ')
        f=$(printf '%s\n' "$out" | grep -c '^  FAIL ')
        printf '%-10s %-11s exit %d, %3d ok, %d FAIL\n' "$1" "$m" $r $n $f
        [ $r -eq 0 ] && [ $f -eq 0 ] || { fail=1; printf '%s\n' "$out" | grep -E 'FAIL|CRASH|TRAP' | head -5; }
    done
done
exit $fail
