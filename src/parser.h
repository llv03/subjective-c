#ifndef SUBJECTIVE_C_PARSER_H
#define SUBJECTIVE_C_PARSER_H

#include <stdbool.h>

#include "common.h"
#include "lexer.h"

typedef struct {
    char **items;
    int len;
    int cap;
} StrVec;

typedef struct {
    char *name;
    char *expr;
    bool is_const;
} FieldInit;

typedef struct {
    FieldInit *items;
    int len;
    int cap;
} FieldVec;

typedef struct {
    char *name;
    StrVec params;
    char *body_c;
} FuncDecl;

typedef struct {
    FuncDecl *items;
    int len;
    int cap;
} FuncVec;

typedef struct {
    char *name;
    char *parent;
    FieldVec fields;
    FuncVec methods;
} ClassDecl;

typedef struct {
    ClassDecl *items;
    int len;
    int cap;
} ClassVec;

typedef struct {
    char *name;
    char *init_expr;
    bool is_const;
} GlobalDecl;

typedef struct {
    GlobalDecl *items;
    int len;
    int cap;
} GlobalVec;

typedef struct {
    ClassVec classes;
    FuncVec funcs;
    GlobalVec globals;
    StrBuf structs_out;
    bool had_error;
} Program;

bool parse_tokens(TokenVec toks, const char *file_name, Program *out_program);

#endif
