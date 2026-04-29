#include "lexer.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void tv_push(TokenVec *v, Token t) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 256;
        v->items = (Token *)realloc(v->items, (size_t)v->cap * sizeof(Token));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = t;
}

static bool is_keyword(const char *s) {
    static const char *kw[] = {
        "class", "extends", "func", "var", "val", "return", "if", "else", "while",
        "new", "self", "struct", "true", "false", "null", "c"
    };
    for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); i++) {
        if (strcmp(kw[i], s) == 0) {
            return true;
        }
    }
    return false;
}

TokenVec lex_source(const char *src) {
    TokenVec v = {0};
    int line = 1;
    int col = 1;
    size_t i = 0;
    while (src[i]) {
        char c = src[i];
        if (c == ' ' || c == '\t' || c == '\r') {
            i++;
            col++;
            continue;
        }
        if (c == '\n') {
            i++;
            line++;
            col = 1;
            continue;
        }
        if (c == '/' && src[i + 1] == '/') {
            i += 2;
            col += 2;
            while (src[i] && src[i] != '\n') {
                i++;
                col++;
            }
            continue;
        }
        if (c == '/' && src[i + 1] == '*') {
            i += 2;
            col += 2;
            while (src[i] && !(src[i] == '*' && src[i + 1] == '/')) {
                if (src[i] == '\n') {
                    line++;
                    col = 1;
                    i++;
                } else {
                    i++;
                    col++;
                }
            }
            if (src[i]) {
                i += 2;
                col += 2;
            }
            continue;
        }
        if (isalpha((unsigned char)c) || c == '_') {
            size_t start = i;
            int ccol = col;
            while (isalnum((unsigned char)src[i]) || src[i] == '_') {
                i++;
                col++;
            }
            char *txt = xsubstr(src, start, i);
            Token t = {is_keyword(txt) ? TOK_KEYWORD : TOK_IDENT, txt, line, ccol};
            tv_push(&v, t);
            continue;
        }
        if (isdigit((unsigned char)c)) {
            size_t start = i;
            int ccol = col;
            while (isdigit((unsigned char)src[i])) {
                i++;
                col++;
            }
            if (src[i] == '.') {
                i++;
                col++;
                while (isdigit((unsigned char)src[i])) {
                    i++;
                    col++;
                }
            }
            tv_push(&v, (Token){TOK_NUMBER, xsubstr(src, start, i), line, ccol});
            continue;
        }
        if (c == '"') {
            size_t start = i;
            int ccol = col;
            i++;
            col++;
            while (src[i] && src[i] != '"') {
                if (src[i] == '\\' && src[i + 1]) {
                    i += 2;
                    col += 2;
                } else {
                    if (src[i] == '\n') {
                        line++;
                        col = 1;
                        i++;
                    } else {
                        i++;
                        col++;
                    }
                }
            }
            if (src[i] == '"') {
                i++;
                col++;
            }
            tv_push(&v, (Token){TOK_STRING, xsubstr(src, start, i), line, ccol});
            continue;
        }

        int ccol = col;
        if ((c == '=' && src[i + 1] == '=') ||
            (c == '!' && src[i + 1] == '=') ||
            (c == '<' && src[i + 1] == '=') ||
            (c == '>' && src[i + 1] == '=') ||
            (c == '&' && src[i + 1] == '&') ||
            (c == '|' && src[i + 1] == '|') ||
            (c == '-' && src[i + 1] == '>')) {
            tv_push(&v, (Token){TOK_SYMBOL, xsubstr(src, i, i + 2), line, ccol});
            i += 2;
            col += 2;
            continue;
        }

        char one[2] = {c, '\0'};
        tv_push(&v, (Token){TOK_SYMBOL, xstrdup(one), line, ccol});
        i++;
        col++;
    }
    tv_push(&v, (Token){TOK_EOF, xstrdup("<eof>"), line, col});
    return v;
}
