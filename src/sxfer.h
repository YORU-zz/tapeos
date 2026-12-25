/* sxfer.h - shared face of SXFER TUs. */
#ifndef SXFER_H
#define SXFER_H
#ifdef SXFER_HOST_TEST
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#else
#include "string.h"
#endif
#define SOH 1
#define STX 2
#define EOT 4
#define ACK 6
#define NAK 21
#define CAN 24
#define ZPAD 42
#define ZDLE 24
#define ZBIN 65
#define ZHEX 66
#define ZBIN32 67
#define ZCRCE 104
#define ZCRCG 105
#define ZCRCQ 106
#define ZCRCW 107
extern int verbose;
extern char buf[1024];
extern char namebuf[64];
void out_s(char *s);
void prog(char *s);
int ser_get(int ticks);
int ser_put(int c);
int ser_present(void);
void ser_flush_in(void);
int crc16(char *p, int n, int crc);
long crc32_upd(long crc, int c);
int xf_open(char *name, int mode);
int xf_getc(void);
int xf_putc(int c);
int xf_close(void);
long xf_size(char *name);
int xf_skip(char *name, long pos);
void local_name(char *dst, char *src);
int xmodem_send(char *name, int onek);
int xmodem_recv(char *name);
int ymodem_send(int argc, char **argv, int base);
int ymodem_recv(void);
int zmodem_send(int argc, char **argv, int base);
int zmodem_recv(void);
int kermit_send(int argc, char **argv, int base);
int kermit_recv(void);
#endif
