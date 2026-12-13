#!/bin/sh
# Checks the Sam2017 plugins against each other: run_probe.sh <folder with the .asi files> [<exes folder>]
# For each build: each plugin alone (what it changes in the program), then all of them together in alphabetical order
# and in the reverse order (each one loaded before and after every other one). Uses the test loader of
# _PortTools/probe (built with its build.sh if it is not there). The exes: Sam2017_SeriousEditorOLD.exe /
# Sam2017_UnrestrictedOLD.exe (7 June 2019), Sam2017_SeriousEditor.exe / Sam2017_Unrestricted.exe (19 November 2026),
# Sam2017_SeriousEditor_1.exe / Sam2017_Unrestricted_1.exe (27 November 2026).
# Sam2017_MoreConsoleCommandsSED changes three more places in the editors later, when its asi_ns_bSignatures is set to
# 0 in the console; probe takes them from its log line and counts them as its changes too.
D=$(realpath "${1:?folder with the .asi files}")
U=${2:-/mnt/user-data/uploads}
cd "$(dirname "$0")"
P=../../_PortTools/probe
[ -x $P/probe ] || sh $P/build.sh || exit 2
out=$(mktemp)
for exe in Sam2017_SeriousEditorOLD.exe Sam2017_SeriousEditor.exe Sam2017_SeriousEditor_1.exe \
           Sam2017_UnrestrictedOLD.exe Sam2017_Unrestricted.exe Sam2017_Unrestricted_1.exe; do
    list=$(ls "$D"/*.asi | sort)
    for p in $list; do $P/probe $U/$exe $p 2>&1 | grep "^CHANGED" | sed "s/^/$exe /"; done >> $out
    for order in forward reverse; do
        l=$list; [ $order = reverse ] && l=$(echo "$list" | sort -r)
        printf '%-30s together, %-8s %s\n' $exe $order "$($P/probe $U/$exe $l 2>&1 | grep '^PLUGIN' | awk '{print $3}' | sort | uniq -c | tr -s ' ' | tr '\n' ' ')"
    done
done
python3 - $out <<'PY'
import sys, collections
ch = collections.defaultdict(set)
for l in open(sys.argv[1]):
    exe, _, plugin, rva, n = l.split()
    ch[exe].add((int(rva, 16), int(n), plugin))
bad = 0
for exe in sorted(ch):
    r = sorted(ch[exe])
    near = [(a, b) for i, a in enumerate(r) for b in r[i + 1:i + 8] if b[0] <= a[0] + a[1] + 32 and a[2] != b[2]]
    print('%-30s %d changed ranges of %d plugins; overlapping or within 32 bytes: %s' % (exe, len(r), len({x[2] for x in r}),
          ', '.join('%s %#x / %s %#x' % (a[2], a[0], b[2], b[0]) for a, b in near) or 'none'))
    bad |= bool(near)
sys.exit(bad)
PY
s=$?
rm -f $out
exit $s
