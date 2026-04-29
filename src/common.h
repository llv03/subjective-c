#ifndef SUBJECTIVE_C_COMMON_H
#define SUBJECTIVE_C_COMMON_H

#include <stddef.h>

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_reserve(StrBuf *sb, size_t extra);
void sb_append(StrBuf *sb, const char *s);
void sb_appendf(StrBuf *sb, const char *fmt, ...);
char *sb_take(StrBuf *sb);

char *xstrdup(const char *s);
char *xsubstr(const char *src, size_t start, size_t end);
char *fmt_alloc(const char *fmt, ...);
char *read_file_all(const char *path);

#endif
