#!/bin/sh
# Native test of the plugin logic (mock engine) and of the meta data stream
# built by the plugin. Needs a C compiler and python3; for the stream check set
# SAM2017_BIN to the folder with Sam2017_SeriousEditor.exe / Sam2017_Unrestricted.exe
# of 7 June 2019, SAM2017_BIN_2026 to the folder with the two exes of 19 November 2026 and
# SAM2017_BIN_2026B to the folder with the two exes of 27 November 2026.
set -e
cd "$(dirname "$0")"
cc -O2 -Wall -Wextra -Wno-unused-function -o test_ap test_ap.c -lm
./test_ap | tail -1
if [ -n "$SAM2017_BIN" ] && [ -n "$SAM2017_BIN_2026" ] && [ -n "$SAM2017_BIN_2026B" ]; then
  python3 ../tools/extract_stream.py ed "$SAM2017_BIN/Sam2017_SeriousEditor.exe" orig_stream_ed.bin
  python3 ../tools/extract_stream.py gm "$SAM2017_BIN/Sam2017_Unrestricted.exe" orig_stream_gm.bin
  python3 ../tools/extract_stream.py ed26 "$SAM2017_BIN_2026/Sam2017_SeriousEditor.exe" orig_stream_ed26.bin
  python3 ../tools/extract_stream.py gm26 "$SAM2017_BIN_2026/Sam2017_Unrestricted.exe" orig_stream_gm26.bin
  python3 ../tools/extract_stream.py ed26b "$SAM2017_BIN_2026B/Sam2017_SeriousEditor.exe" orig_stream_ed26b.bin
  python3 ../tools/extract_stream.py gm26b "$SAM2017_BIN_2026B/Sam2017_Unrestricted.exe" orig_stream_gm26b.bin
  i=0
  for w in ed gm ed26 gm26 ed26b gm26b; do          # the order of layouts.inc
    ./test_ap orig_stream_$w.bin new_stream_$w.bin $i > /dev/null
    python3 check_stream.py $w new_stream_$w.bin | tail -1
    i=$((i + 1))
  done
fi
