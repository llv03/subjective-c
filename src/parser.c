#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;
    bool is_const;
    int scope_depth;
} LocalVar;

typedef struct {
    LocalVar *items;
    int len;
    int cap;
} LocalVec;

typedef struct {
    TokenVec toks;
    int pos;
    bool had_error;
    const char *file_name;

    ClassVec classes;
    FuncVec funcs;
    GlobalVec globals;
    StrBuf structs_out;

    int unique_id;

    LocalVec locals;
    int scope_depth;
} Parser;

static void sv_push(StrVec *v, char *s) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 16;
        v->items = (char **)realloc(v->items, (size_t)v->cap * sizeof(char *));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = s;
}

static void fv_push(FieldVec *v, FieldInit f) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = (FieldInit *)realloc(v->items, (size_t)v->cap * sizeof(FieldInit));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = f;
}

static void funv_push(FuncVec *v, FuncDecl f) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = (FuncDecl *)realloc(v->items, (size_t)v->cap * sizeof(FuncDecl));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = f;
}

static void cv_push(ClassVec *v, ClassDecl c) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = (ClassDecl *)realloc(v->items, (size_t)v->cap * sizeof(ClassDecl));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = c;
}

static void gv_push(GlobalVec *v, GlobalDecl g) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = (GlobalDecl *)realloc(v->items, (size_t)v->cap * sizeof(GlobalDecl));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = g;
}

static void lv_push(LocalVec *v, LocalVar l) {
    if (v->len + 1 > v->cap) {
        v->cap = v->cap ? v->cap * 2 : 16;
        v->items = (LocalVar *)realloc(v->items, (size_t)v->cap * sizeof(LocalVar));
        if (!v->items) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
    }
    v->items[v->len++] = l;
}

static Token *peek(Parser *p) {
    return &p->toks.items[p->pos];
}

static Token *prev_tok(Parser *p) {
    return &p->toks.items[p->pos - 1];
}

static bool is_at_end(Parser *p) {
    return peek(p)->type == TOK_EOF;
}

static bool match_text(Parser *p, const char *txt) {
    if (strcmp(peek(p)->text, txt) == 0) {
        p->pos++;
        return true;
    }
    return false;
}

static bool match_type(Parser *p, TokType t) {
    if (peek(p)->type == t) {
        p->pos++;
        return true;
    }
    return false;
}

static Token *consume_text(Parser *p, const char *txt, const char *msg) {
    if (strcmp(peek(p)->text, txt) == 0) {
        p->pos++;
        return prev_tok(p);
    }
    fprintf(stderr, "%s:%d:%d error: %s (found '%s')\n",
            p->file_name,
            peek(p)->line,
            peek(p)->col,
            msg,
            peek(p)->text);
    p->had_error = true;
    if (!is_at_end(p)) {
        p->pos++;
    }
    return peek(p);
}

static Token *consume_type(Parser *p, TokType t, const char *msg) {
    if (peek(p)->type == t) {
        p->pos++;
        return prev_tok(p);
    }
    fprintf(stderr, "%s:%d:%d error: %s (found '%s')\n",
            p->file_name,
            peek(p)->line,
            peek(p)->col,
            msg,
            peek(p)->text);
    p->had_error = true;
    if (!is_at_end(p)) {
        p->pos++;
    }
    return peek(p);
}

static int precedence(const char *op) {
    if (strcmp(op, "||") == 0) return 1;
    if (strcmp(op, "&&") == 0) return 2;
    if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) return 3;
    if (strcmp(op, "<") == 0 || strcmp(op, ">") == 0 || strcmp(op, "<=") == 0 || strcmp(op, ">=") == 0) return 4;
    if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0) return 5;
    if (strcmp(op, "*") == 0 || strcmp(op, "/") == 0 || strcmp(op, "%") == 0) return 6;
    return -1;
}

static char *parse_expr(Parser *p);
static char *parse_statement(Parser *p);

static char *join_args(StrVec *args) {
    if (args->len == 0) {
        return xstrdup("NULL");
    }
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "(SV[]){");
    for (int i = 0; i < args->len; i++) {
        if (i) sb_append(&sb, ", ");
        sb_append(&sb, args->items[i]);
    }
    sb_append(&sb, "}");
    return sb_take(&sb);
}

static char *make_binop(const char *op, const char *a, const char *b) {
    if (strcmp(op, "+") == 0) return fmt_alloc("sv_add(%s, %s)", a, b);
    if (strcmp(op, "-") == 0) return fmt_alloc("sv_sub(%s, %s)", a, b);
    if (strcmp(op, "*") == 0) return fmt_alloc("sv_mul(%s, %s)", a, b);
    if (strcmp(op, "/") == 0) return fmt_alloc("sv_div(%s, %s)", a, b);
    if (strcmp(op, "%") == 0) return fmt_alloc("sv_mod(%s, %s)", a, b);
    if (strcmp(op, "==") == 0) return fmt_alloc("sv_eq(%s, %s)", a, b);
    if (strcmp(op, "!=") == 0) return fmt_alloc("sv_not(sv_eq(%s, %s))", a, b);
    if (strcmp(op, "<") == 0) return fmt_alloc("sv_lt(%s, %s)", a, b);
    if (strcmp(op, ">") == 0) return fmt_alloc("sv_gt(%s, %s)", a, b);
    if (strcmp(op, "<=") == 0) return fmt_alloc("sv_not(sv_gt(%s, %s))", a, b);
    if (strcmp(op, ">=") == 0) return fmt_alloc("sv_not(sv_lt(%s, %s))", a, b);
    if (strcmp(op, "&&") == 0) return fmt_alloc("sv_bool(sv_truthy(%s) && sv_truthy(%s))", a, b);
    if (strcmp(op, "||") == 0) return fmt_alloc("sv_bool(sv_truthy(%s) || sv_truthy(%s))", a, b);
    return xstrdup("sv_null()");
}

static char *parse_primary(Parser *p) {
    if (match_type(p, TOK_NUMBER)) {
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "sv_num(%s)", prev_tok(p)->text);
        return sb_take(&sb);
    }
    if (match_type(p, TOK_STRING)) {
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "sv_str(%s)", prev_tok(p)->text);
        return sb_take(&sb);
    }
    if (match_text(p, "true")) return xstrdup("sv_bool(1)");
    if (match_text(p, "false")) return xstrdup("sv_bool(0)");
    if (match_text(p, "null")) return xstrdup("sv_null()");

    if (match_text(p, "new")) {
        Token *cls = consume_type(p, TOK_IDENT, "Expected class name after new");
        consume_text(p, "(", "Expected '(' after class name");
        consume_text(p, ")", "Only empty constructor call is supported now");
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "sv_new_object(&CLASS_%s)", cls->text);
        return sb_take(&sb);
    }

    if (match_text(p, "(")) {
        char *e = parse_expr(p);
        consume_text(p, ")", "Expected ')' after expression");
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "(%s)", e);
        return sb_take(&sb);
    }

    if (match_type(p, TOK_IDENT) || match_text(p, "self")) {
        Token *id = prev_tok(p);
        char *expr = NULL;

        if (strcmp(id->text, "self") == 0) {
            expr = xstrdup("sv_from_obj(self)");
        } else if (match_text(p, "(")) {
            StrVec args = {0};
            if (!match_text(p, ")")) {
                do {
                    sv_push(&args, parse_expr(p));
                } while (match_text(p, ","));
                consume_text(p, ")", "Expected ')' after call arguments");
            }
            char *arr = join_args(&args);
            if (strcmp(id->text, "print") == 0) {
                StrBuf sb;
                sb_init(&sb);
                sb_appendf(&sb, "sv_builtin_print(%d, %s)", args.len, arr);
                expr = sb_take(&sb);
            } else if (strcmp(id->text, "memalloc") == 0) {
                StrBuf sb;
                sb_init(&sb);
                sb_appendf(&sb, "sv_builtin_memalloc(%d, %s)", args.len, arr);
                expr = sb_take(&sb);
            } else if (strcmp(id->text, "memfree") == 0) {
                StrBuf sb;
                sb_init(&sb);
                sb_appendf(&sb, "sv_builtin_memfree(%d, %s)", args.len, arr);
                expr = sb_take(&sb);
            } else {
                StrBuf sb;
                sb_init(&sb);
                sb_appendf(&sb, "fn_%s(%d, %s)", id->text, args.len, arr);
                expr = sb_take(&sb);
            }
        } else {
            expr = xstrdup(id->text);
        }

        while (true) {
            if (match_text(p, ".")) {
                Token *name = consume_type(p, TOK_IDENT, "Expected member name after '.'");
                if (match_text(p, "(")) {
                    StrVec args = {0};
                    if (!match_text(p, ")")) {
                        do {
                            sv_push(&args, parse_expr(p));
                        } while (match_text(p, ","));
                        consume_text(p, ")", "Expected ')' after method args");
                    }
                    char *arr = join_args(&args);
                    StrBuf sb;
                    sb_init(&sb);
                    sb_appendf(&sb, "sv_call_method(%s, \"%s\", %d, %s)", expr, name->text, args.len, arr);
                    expr = sb_take(&sb);
                } else {
                    StrBuf sb;
                    sb_init(&sb);
                    sb_appendf(&sb, "sv_get_attr(%s, \"%s\")", expr, name->text);
                    expr = sb_take(&sb);
                }
                continue;
            }
            break;
        }
        return expr;
    }

    fprintf(stderr, "%s:%d:%d error: Expected expression, found '%s'\n",
            p->file_name,
            peek(p)->line,
            peek(p)->col,
            peek(p)->text);
    p->had_error = true;
    if (!is_at_end(p)) {
        p->pos++;
    }
    return xstrdup("sv_null()");
}

static char *parse_unary(Parser *p) {
    if (match_text(p, "-")) {
        char *e = parse_unary(p);
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "sv_neg(%s)", e);
        return sb_take(&sb);
    }
    if (match_text(p, "!")) {
        char *e = parse_unary(p);
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "sv_not(%s)", e);
        return sb_take(&sb);
    }
    return parse_primary(p);
}

static char *parse_binary_prec(Parser *p, int min_prec) {
    char *left = parse_unary(p);
    while (peek(p)->type == TOK_SYMBOL) {
        const char *op = peek(p)->text;
        int prec = precedence(op);
        if (prec < min_prec) {
            break;
        }
        p->pos++;
        char *right = parse_binary_prec(p, prec + 1);
        left = make_binop(op, left, right);
    }
    return left;
}

static char *parse_expr(Parser *p) {
    return parse_binary_prec(p, 1);
}

static const LocalVar *find_local(Parser *p, const char *name) {
    for (int i = p->locals.len - 1; i >= 0; i--) {
        if (strcmp(p->locals.items[i].name, name) == 0) {
            return &p->locals.items[i];
        }
    }
    return NULL;
}

static void drop_scope(Parser *p, int scope_depth) {
    while (p->locals.len > 0 && p->locals.items[p->locals.len - 1].scope_depth >= scope_depth) {
        p->locals.len--;
    }
}

static char *parse_block(Parser *p) {
    consume_text(p, "{", "Expected '{' to start block");
    p->scope_depth++;
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "{\n");
    while (!is_at_end(p) && strcmp(peek(p)->text, "}") != 0) {
        char *st = parse_statement(p);
        sb_append(&sb, st);
    }
    consume_text(p, "}", "Expected '}' to end block");
    drop_scope(p, p->scope_depth);
    p->scope_depth--;
    sb_append(&sb, "}\n");
    return sb_take(&sb);
}

static char *parse_raw_c_block(Parser *p) {
    consume_text(p, "{", "Expected '{' after c keyword");
    int depth = 1;
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "{\n");
    while (!is_at_end(p) && depth > 0) {
        Token *t = peek(p);
        p->pos++;
        if (strcmp(t->text, "{") == 0) {
            depth++;
            sb_append(&sb, "{\n");
            continue;
        }
        if (strcmp(t->text, "}") == 0) {
            depth--;
            if (depth == 0) {
                break;
            }
            sb_append(&sb, "}\n");
            continue;
        }
        sb_append(&sb, t->text);
        if (strcmp(t->text, ";") == 0) {
            sb_append(&sb, "\n");
        } else {
            sb_append(&sb, " ");
        }
    }
    sb_append(&sb, "}\n");
    return sb_take(&sb);
}

static bool parse_lvalue(Parser *p, StrVec *parts) {
    int save = p->pos;
    if (!(peek(p)->type == TOK_IDENT || strcmp(peek(p)->text, "self") == 0)) {
        return false;
    }
    p->pos++;
    sv_push(parts, xstrdup(prev_tok(p)->text));
    while (match_text(p, ".")) {
        Token *m = consume_type(p, TOK_IDENT, "Expected member name in assignment target");
        sv_push(parts, xstrdup(m->text));
    }
    if (!match_text(p, "=")) {
        p->pos = save;
        parts->len = 0;
        return false;
    }
    return true;
}

static char *parse_statement(Parser *p) {
    if (strcmp(peek(p)->text, "{") == 0) {
        return parse_block(p);
    }

    if (match_text(p, "if")) {
        consume_text(p, "(", "Expected '(' after if");
        char *cond = parse_expr(p);
        consume_text(p, ")", "Expected ')' after if condition");
        char *then_block = parse_statement(p);
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "if (sv_truthy(%s)) %s", cond, then_block);
        if (match_text(p, "else")) {
            char *else_block = parse_statement(p);
            sb_appendf(&sb, "else %s", else_block);
        }
        return sb_take(&sb);
    }

    if (match_text(p, "while")) {
        consume_text(p, "(", "Expected '(' after while");
        char *cond = parse_expr(p);
        consume_text(p, ")", "Expected ')' after while condition");
        char *body = parse_statement(p);
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "while (sv_truthy(%s)) %s", cond, body);
        return sb_take(&sb);
    }

    if (match_text(p, "return")) {
        if (match_text(p, ";")) {
            return xstrdup("return sv_null();\n");
        }
        char *e = parse_expr(p);
        consume_text(p, ";", "Expected ';' after return value");
        StrBuf sb;
        sb_init(&sb);
        sb_appendf(&sb, "return %s;\n", e);
        return sb_take(&sb);
    }

    if (match_text(p, "c")) {
        return parse_raw_c_block(p);
    }

    if (match_text(p, "var") || match_text(p, "val")) {
        bool is_const = strcmp(prev_tok(p)->text, "val") == 0;
        Token *name = consume_type(p, TOK_IDENT, "Expected variable name");
        consume_text(p, "=", "Variables require initializer");
        char *e = parse_expr(p);
        consume_text(p, ";", "Expected ';' after variable declaration");
        lv_push(&p->locals, (LocalVar){xstrdup(name->text), is_const, p->scope_depth});
        StrBuf sb;
        sb_init(&sb);
        if (is_const) {
            sb_appendf(&sb, "const SV %s = %s;\n", name->text, e);
        } else {
            sb_appendf(&sb, "SV %s = %s;\n", name->text, e);
        }
        return sb_take(&sb);
    }

    StrVec parts = {0};
    int save = p->pos;
    if (parse_lvalue(p, &parts)) {
        char *rhs = parse_expr(p);
        consume_text(p, ";", "Expected ';' after assignment");

        if (parts.len == 1) {
            const LocalVar *lv = find_local(p, parts.items[0]);
            if (lv && lv->is_const) {
                fprintf(stderr, "%s:%d:%d error: cannot assign to val '%s'\n",
                        p->file_name,
                        peek(p)->line,
                        peek(p)->col,
                        parts.items[0]);
                p->had_error = true;
            }
            StrBuf sb;
            sb_init(&sb);
            sb_appendf(&sb, "%s = %s;\n", parts.items[0], rhs);
            return sb_take(&sb);
        }

        StrBuf sb;
        sb_init(&sb);
        int tmp_id = p->unique_id++;
        if (strcmp(parts.items[0], "self") == 0) {
            sb_appendf(&sb, "SV __obj_%d = sv_from_obj(self);\n", tmp_id);
        } else {
            sb_appendf(&sb, "SV __obj_%d = %s;\n", tmp_id, parts.items[0]);
        }
        for (int i = 1; i < parts.len - 1; i++) {
            sb_appendf(&sb, "__obj_%d = sv_get_attr(__obj_%d, \"%s\");\n", tmp_id, tmp_id, parts.items[i]);
        }
        sb_appendf(&sb, "sv_set_attr(__obj_%d, \"%s\", %s);\n", tmp_id, parts.items[parts.len - 1], rhs);
        return sb_take(&sb);
    }
    p->pos = save;

    char *e = parse_expr(p);
    consume_text(p, ";", "Expected ';' after expression statement");
    StrBuf sb;
    sb_init(&sb);
    sb_appendf(&sb, "(void)%s;\n", e);
    return sb_take(&sb);
}

static StrVec parse_params(Parser *p) {
    StrVec params = {0};
    consume_text(p, "(", "Expected '(' for parameter list");
    if (!match_text(p, ")")) {
        do {
            if (peek(p)->type == TOK_IDENT || strcmp(peek(p)->text, "self") == 0) {
                Token *name = peek(p);
                p->pos++;
                sv_push(&params, xstrdup(name->text));
            } else {
                consume_type(p, TOK_IDENT, "Expected parameter name");
            }
        } while (match_text(p, ","));
        consume_text(p, ")", "Expected ')' after parameter list");
    }
    return params;
}

static FuncDecl parse_func_decl(Parser *p, bool method_context) {
    consume_text(p, "func", "Expected 'func'");
    Token *name = consume_type(p, TOK_IDENT, "Expected function name");
    StrVec params = parse_params(p);

    p->locals.len = 0;
    p->scope_depth = 0;

    bool skip_first_self = false;
    if (method_context && params.len > 0 && strcmp(params.items[0], "self") == 0) {
        skip_first_self = true;
    }

    for (int i = skip_first_self ? 1 : 0; i < params.len; i++) {
        lv_push(&p->locals, (LocalVar){xstrdup(params.items[i]), false, 1});
    }

    char *body = parse_block(p);

    FuncDecl fd = {xstrdup(name->text), params, body};
    return fd;
}

static void parse_struct_passthrough(Parser *p) {
    consume_text(p, "struct", "Expected struct");
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "struct ");

    int depth = 0;
    while (!is_at_end(p)) {
        Token *t = peek(p);
        p->pos++;
        if (strcmp(t->text, "{") == 0) {
            depth++;
        } else if (strcmp(t->text, "}") == 0) {
            depth--;
        }
        sb_append(&sb, t->text);
        if (strcmp(t->text, ";") == 0 && depth <= 0) {
            sb_append(&sb, "\n");
            break;
        }
        sb_append(&sb, " ");
    }
    sb_append(&p->structs_out, sb.data);
}

static void parse_class_decl(Parser *p) {
    consume_text(p, "class", "Expected class");
    Token *name = consume_type(p, TOK_IDENT, "Expected class name");

    char *parent = NULL;
    if (match_text(p, "extends")) {
        Token *pn = consume_type(p, TOK_IDENT, "Expected parent class name");
        parent = xstrdup(pn->text);
    }

    consume_text(p, "{", "Expected '{' after class header");

    ClassDecl c = {0};
    c.name = xstrdup(name->text);
    c.parent = parent;

    while (!is_at_end(p) && strcmp(peek(p)->text, "}") != 0) {
        if (strcmp(peek(p)->text, "var") == 0 || strcmp(peek(p)->text, "val") == 0) {
            bool is_const = match_text(p, "val");
            if (!is_const) {
                consume_text(p, "var", "Expected var");
            }
            Token *fname = consume_type(p, TOK_IDENT, "Expected field name");
            consume_text(p, "=", "Class field needs initializer");
            char *expr = parse_expr(p);
            consume_text(p, ";", "Expected ';' after field");
            fv_push(&c.fields, (FieldInit){xstrdup(fname->text), expr, is_const});
            continue;
        }
        if (strcmp(peek(p)->text, "func") == 0) {
            FuncDecl m = parse_func_decl(p, true);
            funv_push(&c.methods, m);
            continue;
        }

        fprintf(stderr, "%s:%d:%d error: only var/val/func allowed inside class\n",
                p->file_name,
                peek(p)->line,
                peek(p)->col);
        p->had_error = true;
        p->pos++;
    }

    consume_text(p, "}", "Expected '}' after class body");
    cv_push(&p->classes, c);
}

static void parse_global_var(Parser *p, bool is_const) {
    if (is_const) {
        consume_text(p, "val", "Expected val");
    } else {
        consume_text(p, "var", "Expected var");
    }
    Token *name = consume_type(p, TOK_IDENT, "Expected global variable name");
    consume_text(p, "=", "Global requires initializer");
    char *e = parse_expr(p);
    consume_text(p, ";", "Expected ';' after global declaration");
    gv_push(&p->globals, (GlobalDecl){xstrdup(name->text), e, is_const});
}

static void parse_program(Parser *p) {
    while (!is_at_end(p)) {
        if (strcmp(peek(p)->text, "class") == 0) {
            parse_class_decl(p);
            continue;
        }
        if (strcmp(peek(p)->text, "func") == 0) {
            FuncDecl f = parse_func_decl(p, false);
            funv_push(&p->funcs, f);
            continue;
        }
        if (strcmp(peek(p)->text, "struct") == 0) {
            parse_struct_passthrough(p);
            continue;
        }
        if (strcmp(peek(p)->text, "var") == 0) {
            parse_global_var(p, false);
            continue;
        }
        if (strcmp(peek(p)->text, "val") == 0) {
            parse_global_var(p, true);
            continue;
        }
        if (peek(p)->type == TOK_EOF) {
            break;
        }

        fprintf(stderr, "%s:%d:%d error: unexpected token at top-level: '%s'\n",
                p->file_name,
                peek(p)->line,
                peek(p)->col,
                peek(p)->text);
        p->had_error = true;
        p->pos++;
    }
}

bool parse_tokens(TokenVec toks, const char *file_name, Program *out_program) {
    Parser p = {0};
    p.file_name = file_name;
    p.toks = toks;
    sb_init(&p.structs_out);

    parse_program(&p);

    out_program->classes = p.classes;
    out_program->funcs = p.funcs;
    out_program->globals = p.globals;
    out_program->structs_out = p.structs_out;
    out_program->had_error = p.had_error;

    return !p.had_error;
}
