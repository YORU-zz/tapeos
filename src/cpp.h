/* cpp.h - CPP (C preprocessor) shared header.
   CPP is the preprocessor that used to live inside
   CC (the old cc05.c..cc08.c), split out as its
   own command on 2026-12-17: CC now reads only
   preprocessed text, and CPP turns C source into
   that text (see docs/programs/cpp.md).  The
   source is written in the subset CC compiles, so
   CPP itself is built by CC after a CPP pass.

   Kept slim like cc.h: constants, the platform
   layer and the globals.  Function declarations
   live at the top of each cppNN.c. */
#define MAXMACRO 96
#define CPP_POOL_MAX 4096
#define CPP_MAXINC 4

/* platform layer (cpphost.c / cppplat.c) */
int pf_read_open(char *name);
int pf_read_getc(void);
void pf_read_close(void);
void pf_read_save(int slot);
void pf_read_restore(int slot);
int pf_write_open(char *name);
void pf_write_putc(int c);
int pf_write_close(void);
void pf_con_putc(int c);

/* globals: defined once in cpp00.c */
extern int nmacro;
extern int macro_name[MAXMACRO];
extern int macro_body[MAXMACRO];
extern int macro_nparam[MAXMACRO];
extern int macro_param[MAXMACRO * 4];
extern int cond_depth;
extern int cond_active[32];
extern int cond_taken[32];
extern int cond_else[32];
extern int in_comment;
extern char line_buf[512];
extern char inc_dir[64];
extern char exp_buf[1024];
extern char arg_buf[4][256];
extern char *if_ptr;
extern int pool_len;
extern int err_count;
/* current input position, for error messages */
extern char cpp_cur_file[64];
extern int cpp_cur_line;
/* output sink: 0 = console (stdout), 1 = file */
extern int cpp_out_file;
extern unsigned int cpp_out_len;
/* -I include prefixes, in order */
extern int cpp_ninc;
extern char cpp_inc[CPP_MAXINC][64];

int cpp_main(int argc, char **argv);
