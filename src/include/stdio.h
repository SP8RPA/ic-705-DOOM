/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
#ifndef _IC_STDIO_H
#define _IC_STDIO_H
#include <stddef.h>
#include <stdarg.h>
typedef struct ic_file FILE;
extern FILE *stdin, *stdout, *stderr;
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 512
#define FILENAME_MAX 260
int printf(const char *f, ...);
int fprintf(FILE *s, const char *f, ...);
int sprintf(char *b, const char *f, ...);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int vfprintf(FILE *s, const char *f, va_list ap);
int vprintf(const char *f, va_list ap);
int vsprintf(char *b, const char *f, va_list ap);
int sscanf(const char *s, const char *f, ...);
int puts(const char *s);
int putchar(int c);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
#define putc fputc
char *fgets(char *b, int n, FILE *f);
int fgetc(FILE *f);
#define getc fgetc
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
size_t fread(void *p, size_t sz, size_t n, FILE *f);
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f);
int fseek(FILE *f, long off, int wh);
long ftell(FILE *f);
int fflush(FILE *f);
int feof(FILE *f);
int ferror(FILE *f);
int remove(const char *p);
int rename(const char *a, const char *b);
void setbuf(FILE *f, char *b);
int setvbuf(FILE *f, char *b, int m, size_t s);
#define _IONBF 2
#endif
