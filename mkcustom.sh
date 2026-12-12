python3 tools/mkd88.py build/bootstub.bin images/custom1.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles.py images/custom1.d88 --fs1 \
    build/tapeos-x1.tosr TOSBODY 0x2000 \
    build/shell-front.bin SHELL 0x4000 \
    build/gtledit-x1.bin GTLEDIT 0xe180 \
    build/epool.bin EPOOL 0xd000 \
    build/scmcore.bin SCMCORE 0x9000 \
    \
    build/mdb.bin MDB 0x4000 \
    build/mdbovl.bin MDBOVL 0x8000 \
    build/sced.bin SCED 0x4000 \
    src/misaki8.fnt MISAKI8 0 \
    src/INDEX.MD INDEX.MD 0 \
    src/GUIDE.MD GUIDE.MD 0 \
    src/REF.MD REF.MD 0 \
    src/JIS.MD JIS.MD 0 \
    src/KANJI.MD KANJI.MD 0 \
    \
    ;
python3 tools/mkd88.py build/bootstub.bin images/custom2.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles.py images/custom2.d88 --fs1 \
    build/tapeos-x1.tosr TOSBODY 0x2000 \
    build/shell-front.bin SHELL 0x4000 \
    build/gtledit-x1.bin GTLEDIT 0xe180 \
    build/epool.bin EPOOL 0xd000 \
    build/scmcore.bin SCMCORE 0x9000 \
    \
    build/sced.bin SCED 0x4000 \
    \
    build/edas.bin EDAS 0x4000 \
    build/edis.bin EDIS 0x9000 \
    \
    ;
python3 tools/mkd88.py build/bootstub.bin images/custom3.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles.py images/custom3.d88 --fs1 \
    build/tapeos-x1.tosr TOSBODY 0x2000 \
    build/shell-front.bin SHELL 0x4000 \
    build/gtledit-x1.bin GTLEDIT 0xe180 \
    build/epool.bin EPOOL 0xd000 \
    build/scmcore.bin SCMCORE 0x9000 \
    \
    build/sced.bin SCED 0x4000 \
    \
    build/newasm.bin NEWASM 0x4000 \
    build/disasm.bin DISASM 0x4000 \
    \
    ;
python3 tools/mkd88.py build/bootstub.bin images/custom4.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles.py images/custom4.d88 --fs1 \
    build/tapeos-x1.tosr TOSBODY 0x2000 \
    build/shell-front.bin SHELL 0x4000 \
    build/gtledit-x1.bin GTLEDIT 0xe180 \
    build/epool.bin EPOOL 0xd000 \
    build/scmcore.bin SCMCORE 0x9000 \
    \
    build/scc.bin SCC 0x4000 \
    build/sci.bin SCI 0x4000 \
    build/sciovl.bin SCIOVL 0xC800 \
    build/sciovl2.bin SCIOVL2 0xC800 \
    build/sciovl3.bin SCIOVL3 0xC800 \
    src/fib.c FIB.C 0x8000 \
    src/calc.c CALC.C 0x8000 \
    \
    build/yahbi-x1.tosr TOSBODY 0x2000 \
    build/yahbi_sa.bin YAHBI 0x4000 \
    src/fib.bas FIB 0x8000 \
    src/guess.bas GUESS 0x8000 \
    \
    ;
python3 tools/mkd88.py build/bootstub.bin images/custom5.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles.py images/custom5.d88 --fs1 \
    build/calc.bin CALC 0x4000 \
    src/SAMPLE SAMPLE 0 \
    src/SAMPLE.CSV SAMPLE.CSV 0 \
    \
    ;
