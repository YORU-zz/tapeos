/* cfiler.h - CFILER: C implementation of the
 * FILER file manager (docs/programs/cfiler.md),
 * coexisting with the TSCM script FILER.SCM.
 * cfiler.c is the UI, cfiler2.c the file layer.
 * Child programs run through the returning-exec
 * library (src/rexec.h), the piece whose absence
 * kept the C version waiting. */
#ifndef CFILER_H
#define CFILER_H

#define CF_MAXENT 256
#define CF_PATHMAX 128

/* media kinds (cf_media) */
#define CF_NONE 0       /* unreadable / absent */
#define CF_LEGACY 1     /* pre-FS1 flat, no index */
#define CF_FS1 2        /* FS1 ver.0, free index */
#define CF_FS2 3        /* FS2 hierarchy */
#define CF_RO 4         /* unknown flags: read only */

/* entry table, filled by cf_list */
extern char cf_names[CF_MAXENT][17];
extern int cf_recs[CF_MAXENT];
extern char cf_loadpg[CF_MAXENT];
extern char cf_isdir[CF_MAXENT];
extern int cf_nn;       /* entries listed */
extern int cf_trunc;    /* more entries existed */

/* cfiler2.c */
int cf_media(int drv);
int cf_list(int drv, char *path);
int cf_copy(int drv, char *src, char *dst);
int cf_rename(int drv, char *oldp, char *newp);
int cf_delete(int drv, char *path);

#endif
