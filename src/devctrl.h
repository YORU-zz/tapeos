/* devctrl.h - shared DEVCTRL declarations. */
void out_s(char *s);
void out_line(char *s);
void out_nl(void);
void out_num(int v);
void banner(void);
void usage(void);
void list_devices(void);
extern int verbose;
extern char devname[16];
extern char argstr[128];
int eq_ci(char *a, char *b);
char *verb_prefix(char *rest);
int delegate(char *child);
int delegate_args(char *child, char *prefix,
                  int argc, char **argv, int from);
int build_args(char *prefix, int argc,
               char **argv, int from);
int err_sub(char *valid);
int do_pipe(int argc, char **argv, int sub);
int do_aux(int argc, char **argv, int sub);
int do_mml(int argc, char **argv, int sub);
int do_se(int argc, char **argv, int sub);
int do_pty(int argc, char **argv, int sub);
int do_cursor(int argc, char **argv, int sub);
int do_gfxdev(int argc, char **argv, int sub);
