#!/bin/sh
# Builds the test harness for each program and build, all from harness.c (written for the editor of 7 June 2019):
#   harness          Sam2017_SeriousEditor.exe of 7 June 2019
#   harness26        Sam2017_SeriousEditor.exe of 19 November 2026   (addresses of addr_2026.txt)
#   harness_game     Sam2017_Unrestricted.exe of 7 June 2019          (addr_game2019.txt, HARNESS_GAME)
#   harness_game26   Sam2017_Unrestricted.exe of 19 November 2026     (addr_2026.txt then addr_game2026.txt, HARNESS_GAME)
#   harness26b       Sam2017_SeriousEditor.exe of 27 November 2026    (harness26.c with addr_2026b.txt)
#   harness_game26b  Sam2017_Unrestricted.exe of 27 November 2026     (harness_game26.c with addr_game2026b.txt)
# The address maps come from Sam2017_MoreConsoleCommandsSED's harness (the same functions of the program).
set -e
cd "$(dirname "$0")"
# one source: harness.c with harness_base.inc in place (its addresses are mapped too)
python3 -c "
s = open('harness.c').read()
open('harness19.c', 'w').write(s.replace('#include \"harness_base.inc\"', open('harness_base.inc').read()))"
python3 apply_map.py addr_2026.txt harness19.c harness26.c
python3 apply_map.py addr_game2019.txt harness19.c harness_game.c
python3 apply_map.py addr_game2026.txt harness26.c harness_game26.c
python3 apply_map.py addr_2026b.txt harness26.c harness26b.c
python3 apply_map.py addr_game2026b.txt harness_game26.c harness_game26b.c
gcc -O1 -Wall -Wno-unused-function -o harness harness19.c -lm
gcc -O1 -Wall -Wno-unused-function -o harness26 harness26.c -lm
gcc -O1 -Wall -Wno-unused-function -DHARNESS_GAME -o harness_game harness_game.c -lm
gcc -O1 -Wall -Wno-unused-function -DHARNESS_GAME -o harness_game26 harness_game26.c -lm
gcc -O1 -Wall -Wno-unused-function -o harness26b harness26b.c -lm
gcc -O1 -Wall -Wno-unused-function -DHARNESS_GAME -o harness_game26b harness_game26b.c -lm
