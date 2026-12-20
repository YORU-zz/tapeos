/* tforth7.c - Tiny Forth primitive names (second half;
 * separate TU: CC relocation cap) */
#include "tforth.h"
char *prim_names2[] = {
    "CELL+", "CHAR+", "CHARS", "MOVE", "FILL",
    "ERASE", "COUNT", "2@", "2!", "ALIGN",
    "ALIGNED", ".", "U.", ".S", "EMIT",
    "CR", "SPACE", "SPACES", "TYPE", "KEY",
    "ACCEPT", ".R", "U.R", ">R", "R>",
    "R@", "2>R", "2R>", "2R@", "EXECUTE",
    "BYE", "ABORT", "WORDS", "BASE", "HEX",
    "DECIMAL", ">BODY", "EVALUATE", "UNUSED", "PEEK",
    "POKE", "PEEK16", "POKE16", "ARGC", "ARG",
    "WITHIN", "EXIT", "S>D", "D+", "D-",
    "I", "J", "?", "DUMP", "MS",
    "RANDOM", "SRAND", "INCLUDED", "SEE", "QUIT",
    "CLEAR"
};
