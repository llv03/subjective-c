#ifndef SUBJECTIVE_C_LEXER_H
#define SUBJECTIVE_C_LEXER_H

#include "common.h"

typedef enum {
    TOK_EOF,
    TOK_IDENT,
    TOK_NUMBER,
    TOK_STRING,
    TOK_SYMBOL,
    TOK_KEYWORD
} TokType;

typedef struct {
    TokType type;
    char *text;
    int line;
    int col;
} Token;

typedef struct {
    Token *items;
    int len;
    int cap;
} TokenVec;

TokenVec lex_source(const char *src);

#endif
