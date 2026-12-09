python3 tools/mkd88.py build/bootstub.bin images/$1 0x2000 0x2000 full tp=1c ;
python3 tools/putfiles.py images/$1 --fs1 \
    build/tapeos-x1.tosr TOSBODY 0x2000 \
    build/help.bin HELP 0x4000 \
    build/scmcore.bin SCMCORE 0x9000 \
    build/edas.bin EDAS 0x4000 \
    build/edasr.bin EDASR 0x4000 \
    build/edis.bin EDIS 0x9000 \
    build/newasm.bin NEWASM 0x4000 \
    build/scc.bin SCC 0x4000 \
    src/fib.c FIB.C 0x8000 \
    src/calc.c CALC.C 0x8000 \
    src/game.c GAME.C 0x8000 \
    src/scm.c SCM.C 0x8000 \
    build/calc.bin CALC 0x4000 \
    src/SAMPLE SAMPLE 0 \
    src/SAMPLE.CSV SAMPLE.CSV 0 \
    src/KNJDAT.CSV KNJDAT.CSV 0 \
    build/sced.bin SCED 0x4000 \
    build/mced.bin MCED 0x4000 \
    build/mdb.bin MDB 0x4000 \
    src/INDEX.MD INDEX.MD 0 \
    src/GUIDE.MD GUIDE.MD 0 \
    src/REF.MD REF.MD 0 \
    src/JIS.MD JIS.MD 0 \
    build/del.bin DEL 0x4000 \
    build/fcopy.bin FCOPY 0x4000 \
    build/fdir.bin FDIR 0x4000 \
    build/fnew.bin FNEW 0x4000 \
    build/extdemo.bin EXTDEMO 0x8000 \
    ; 
cp images/$1 ~/.config/retroarch/downloads/ ;

