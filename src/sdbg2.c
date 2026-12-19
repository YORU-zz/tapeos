/* sdbg2.c - SDBG commands (see sdbg.h). */
#include "sdbg.h"

static void do_examine(int addr, int count)
{
    int i;
    int j;
    for (i = 0; i < count; i += 16) {
        print_addr(addr + i);
        tio_printf(":");
        for (j = 0; j < 16 && i + j < count; j++)
            tio_printf(" %02X",
                   __cc_peek(addr + i + j));
        tio_printf("  ");
        for (j = 0; j < 16 && i + j < count; j++) {
            int c;
            c = __cc_peek(addr + i + j);
            tio_putc(c >= 32 && c < 127 ? c : '.');
        }
        tio_printf("\r\n");
    }
}

static void help(void)
{
    tio_printf("l            list symbols\r\n");
    tio_printf("x ADDR [N]   examine N bytes\r\n");
    tio_printf("p ADDR B...  poke hex bytes\r\n");
    tio_printf("b [ADDR]     set/list breakpoint\r\n");
    tio_printf("d ADDR       delete breakpoint\r\n");
    tio_printf("r [ADDR]     run (default entry)\r\n");
    tio_printf("c            continue from break\r\n");
    tio_printf("load F [A]   load program\r\n");
    tio_printf("sym F        load symbol map\r\n");
    tio_printf("q            quit\r\n");
    tio_printf("ADDR is hex or SYMBOL[+OFF]\r\n");
}

void command(char *line)
{
    char *tok[10];
    int ntok;
    char *p;
    int addr;
    int i;
    ntok = 0;
    p = line;
    while (*p != 0 && ntok < 10) {
        while (*p == ' ' || *p == '\t' ||
               *p == '\r' || *p == '\n')
            p++;
        if (*p == 0)
            break;
        tok[ntok++] = p;
        while (*p != 0 && *p != ' ' &&
               *p != '\t' && *p != '\r' &&
               *p != '\n')
            p++;
        if (*p != 0)
            *p++ = 0;
    }
    if (ntok == 0)
        return;
    if (strcmp(tok[0], "q") == 0 ||
        strcmp(tok[0], "quit") == 0) {
        quitflag = 1;
    } else if (strcmp(tok[0], "?") == 0 ||
               strcmp(tok[0], "help") == 0) {
        help();
    } else if (strcmp(tok[0], "l") == 0) {
        for (i = 0; i < nsym; i++)
            tio_printf("%04X %s\r\n", syms[i].addr,
                   syms[i].name);
    } else if (strcmp(tok[0], "x") == 0 &&
               ntok >= 2 && resolve(tok[1], &addr)) {
        int count;
        count = 16;
        if (ntok >= 3)
            hexval(tok[2], &count);
        do_examine(addr, count);
    } else if (strcmp(tok[0], "p") == 0 &&
               ntok >= 3 && resolve(tok[1], &addr)) {
        for (i = 2; i < ntok; i++) {
            int v;
            if (hexval(tok[i], &v))
                __cc_poke(addr + i - 2, v);
        }
        do_examine(addr, ntok - 2);
    } else if (strcmp(tok[0], "b") == 0) {
        if (ntok == 1) {
            for (i = 0; i < nbp; i++) {
                tio_printf("%s ", bps[i].armed ?
                       "ARMED " : "DISARM");
                print_addr(bps[i].addr);
                tio_printf("\r\n");
            }
        } else if (resolve(tok[1], &addr)) {
            for (i = 0; i < nbp; i++)
                if (bps[i].addr == addr)
                    break;
            if (i == nbp && nbp < MAXBP) {
                bps[nbp].addr = addr;
                bps[nbp].orig = __cc_peek(addr);
                nbp++;
            }
            if (i < nbp)
                bps[i].armed = 1;
            tio_printf("BREAKPOINT ");
            print_addr(addr);
            tio_printf("\r\n");
        } else
            tio_printf("BAD ADDRESS\r\n");
    } else if (strcmp(tok[0], "d") == 0 &&
               ntok >= 2 && resolve(tok[1], &addr)) {
        for (i = 0; i < nbp; i++)
            if (bps[i].addr == addr)
                bps[i].armed = 0;
        tio_printf("DELETED ");
        print_addr(addr);
        tio_printf("\r\n");
    } else if (strcmp(tok[0], "r") == 0) {
        addr = entry;
        if (ntok >= 2 && !resolve(tok[1], &addr)) {
            tio_printf("BAD ADDRESS\r\n");
            return;
        }
        do_run(addr);
    } else if (strcmp(tok[0], "c") == 0) {
        do_cont();
    } else if (strcmp(tok[0], "load") == 0 &&
               ntok >= 2) {
        addr = loadaddr;
        if (ntok >= 3)
            hexval(tok[2], &addr);
        if (load_prog(tok[1], addr) != 0)
            tio_printf("LOAD FAIL\r\n");
    } else if (strcmp(tok[0], "sym") == 0 &&
               ntok >= 2) {
        if (load_map(tok[1]) != 0)
            tio_printf("SYM FAIL\r\n");
    } else {
        tio_printf("? COMMAND (try ?)\r\n");
    }
}

int main(int argc, char **argv)
{
    int i;
    char *script;
    char *prog;
    char *map;
    char line[160];
    script = 0;
    prog = 0;
    map = 0;
    nsym = 0;
    nbp = 0;
    loadaddr = 0xC000;
    entry = 0xC000;
    have_hit = 0;
    quitflag = 0;
    for (i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-V") == 0 ||
            strcmp(argv[i], "--version") == 0) {
            tio_printf("SDBG 1.0\r\n");
            return 0;
        }
        if (strcmp(argv[i], "-c") == 0 &&
            i + 1 < argc) {
            script = argv[++i];
            continue;
        }
        if (strcmp(argv[i], "-l") == 0 &&
            i + 1 < argc) {
            hexval(argv[++i], &loadaddr);
            entry = loadaddr;
            continue;
        }
        if (prog == 0)
            prog = argv[i];
        else if (map == 0)
            map = argv[i];
        else {
            tio_printf("USAGE: SDBG [-l ADDR] "
                    "[-c CMDS] [PROG [MAP]]\r\n");
            return 2;
        }
    }
    build_stubs();
    install_vector();
    if (prog != 0 && load_prog(prog, loadaddr) != 0) {
        restore_vector();
        return 2;
    }
    if (map != 0 && load_map(map) != 0) {
        restore_vector();
        return 2;
    }
    if (script != 0) {
        char *p;
        char *semi;
        p = script;
        while (!quitflag && *p != 0) {
            semi = 0;
            {
                int k;
                for (k = 0; p[k] != 0; k++)
                    if (p[k] == ';') {
                        semi = p + k;
                        break;
                    }
            }
            if (semi != 0)
                *semi = 0;
            strncpy(line, p, 159);
            line[159] = 0;
            command(line);
            if (semi == 0)
                break;
            p = semi + 1;
        }
    } else {
        while (!quitflag) {
            tio_printf("SDBG> ");
            tio_getline(line, 128);
            command(line);
        }
    }
    disarm_bps();
    restore_vector();
    return 0;
}
