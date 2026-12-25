/* tlua11.c - Tiny Lua builtin registration */
#include "tlua.h"
#define B_PRINT 1
#define B_TYPE 2
#define B_TOSTRING 3
#define B_TONUMBER 4
#define B_PAIRS 5
#define B_IPAIRS 6
#define B_NEXT 7
#define B_SELECT 9
#define B_ERROR 10
#define B_ASSERT 11
#define B_PCALL 12
#define B_RAWGET 13
#define B_RAWSET 14
#define B_RAWEQUAL 15
#define B_LOADSTRING 16
#define B_STR_LEN 101
#define B_STR_SUB 102
#define B_STR_UPPER 103
#define B_STR_LOWER 104
#define B_STR_REP 105
#define B_STR_REVERSE 106
#define B_STR_BYTE 107
#define B_STR_CHAR 108
#define B_STR_FORMAT 109
#define B_STR_FIND 110
#define B_STR_GSUB 111
#define B_MATH_ABS 121
#define B_MATH_MAX 122
#define B_MATH_MIN 123
#define B_MATH_FLOOR 124
#define B_MATH_CEIL 125
#define B_MATH_SQRT 126
#define B_MATH_RANDOM 127
#define B_MATH_RANDOMSEED 128
#define B_MATH_FMOD 129
#define B_MATH_POW 130
#define B_TAB_INSERT 141
#define B_TAB_REMOVE 142
#define B_TAB_CONCAT 143
#define B_TAB_SORT 144
#define B_TAB_PACK 145
#define B_TAB_UNPACK 146
#define B_OS_EXIT 161
#define B_IO_WRITE 171
#define B_IO_READ 172

static void reg(char *name, int code)
{
    Val v;
    v.t = T_BUILTIN;
    v.n = code;
    v.s = "";
    set_var(name, &v);
}
static void reg_field(Val *tab, char *name, int code)
{
    Val k;
    Val v;
    k.t = T_STR;
    k.n = 0;
    k.s = pool_cstr(name);
    v.t = T_BUILTIN;
    v.n = code;
    v.s = "";
    table_set(tab, &k, &v);
}
static Val *new_lib(char *name)
{
    Val tab;
    tab.t = T_TABLE;
    tab.n = new_table();
    tab.s = "";
    set_var(name, &tab);
    return mk(tab.t, tab.n, tab.s);
}
void register_builtins(void)
{
    Val lib;
    Val v;
    reg("print", B_PRINT);
    reg("type", B_TYPE);
    reg("tostring", B_TOSTRING);
    reg("tonumber", B_TONUMBER);
    reg("pairs", B_PAIRS);
    reg("ipairs", B_IPAIRS);
    reg("next", B_NEXT);
    reg("select", B_SELECT);
    reg("error", B_ERROR);
    reg("assert", B_ASSERT);
    reg("pcall", B_PCALL);
    reg("rawget", B_RAWGET);
    reg("rawset", B_RAWSET);
    reg("rawequal", B_RAWEQUAL);
    reg("loadstring", B_LOADSTRING);
    reg("load", B_LOADSTRING);
    v.t = T_STR;
    v.n = 0;
    v.s = pool_cstr("Tiny Lua (Lua 5.x subset, integer)");
    set_var("_VERSION", &v);
    lib = *new_lib("string");
    reg_field(&lib, "len", B_STR_LEN);
    reg_field(&lib, "sub", B_STR_SUB);
    reg_field(&lib, "upper", B_STR_UPPER);
    reg_field(&lib, "lower", B_STR_LOWER);
    reg_field(&lib, "rep", B_STR_REP);
    reg_field(&lib, "reverse", B_STR_REVERSE);
    reg_field(&lib, "byte", B_STR_BYTE);
    reg_field(&lib, "char", B_STR_CHAR);
    reg_field(&lib, "format", B_STR_FORMAT);
    reg_field(&lib, "find", B_STR_FIND);
    reg_field(&lib, "gsub", B_STR_GSUB);
    lib = *new_lib("math");
    reg_field(&lib, "abs", B_MATH_ABS);
    reg_field(&lib, "max", B_MATH_MAX);
    reg_field(&lib, "min", B_MATH_MIN);
    reg_field(&lib, "floor", B_MATH_FLOOR);
    reg_field(&lib, "ceil", B_MATH_CEIL);
    reg_field(&lib, "sqrt", B_MATH_SQRT);
    reg_field(&lib, "random", B_MATH_RANDOM);
    reg_field(&lib, "randomseed", B_MATH_RANDOMSEED);
    reg_field(&lib, "fmod", B_MATH_FMOD);
    reg_field(&lib, "pow", B_MATH_POW);
    lib = *new_lib("table");
    reg_field(&lib, "insert", B_TAB_INSERT);
    reg_field(&lib, "remove", B_TAB_REMOVE);
    reg_field(&lib, "concat", B_TAB_CONCAT);
    reg_field(&lib, "sort", B_TAB_SORT);
    reg_field(&lib, "pack", B_TAB_PACK);
    reg_field(&lib, "unpack", B_TAB_UNPACK);
    lib = *new_lib("os");
    reg_field(&lib, "exit", B_OS_EXIT);
    lib = *new_lib("io");
    reg_field(&lib, "write", B_IO_WRITE);
    reg_field(&lib, "read", B_IO_READ);
}
