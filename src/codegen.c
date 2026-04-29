#include "codegen.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void emit_runtime(StrBuf *out) {
    sb_append(out,
"#include <math.h>\n"
"#include <stdbool.h>\n"
"#include <stdio.h>\n"
"#include <stdlib.h>\n"
"#include <string.h>\n\n"
"typedef struct SObj SObj;\n"
"typedef struct SClass SClass;\n\n"
"typedef enum { SV_NULL, SV_NUM, SV_BOOL, SV_STR, SV_OBJ, SV_PTR } SVType;\n"
"typedef struct {\n"
"    SVType t;\n"
"    union {\n"
"        double num;\n"
"        int b;\n"
"        char *s;\n"
"        SObj *obj;\n"
"        void *ptr;\n"
"    } as;\n"
"} SV;\n\n"
"typedef SV (*MethodFn)(SObj *self, int argc, SV *argv);\n"
"typedef void (*InitFn)(SObj *self);\n\n"
"typedef struct {\n"
"    const char *name;\n"
"    MethodFn fn;\n"
"} SMethod;\n\n"
"struct SClass {\n"
"    const char *name;\n"
"    SClass *parent;\n"
"    const SMethod *methods;\n"
"    int method_count;\n"
"    InitFn init;\n"
"};\n\n"
"typedef struct SField {\n"
"    char *name;\n"
"    SV value;\n"
"    bool is_const;\n"
"    struct SField *next;\n"
"} SField;\n\n"
"struct SObj {\n"
"    SClass *cls;\n"
"    SField *fields;\n"
"};\n\n"
"static SV sv_null(void) { SV v; v.t = SV_NULL; return v; }\n"
"static SV sv_num(double x) { SV v; v.t = SV_NUM; v.as.num = x; return v; }\n"
"static SV sv_bool(int b) { SV v; v.t = SV_BOOL; v.as.b = !!b; return v; }\n"
"static SV sv_str(const char *s) { SV v; v.t = SV_STR; v.as.s = strdup(s); return v; }\n"
"static SV sv_ptr(void *p) { SV v; v.t = SV_PTR; v.as.ptr = p; return v; }\n"
"static SV sv_from_obj(SObj *o) { SV v; v.t = SV_OBJ; v.as.obj = o; return v; }\n\n"
"static double sv_to_num(SV v) {\n"
"    if (v.t == SV_NUM) return v.as.num;\n"
"    if (v.t == SV_BOOL) return (double)v.as.b;\n"
"    if (v.t == SV_NULL) return 0.0;\n"
"    return 0.0;\n"
"}\n\n"
"typedef struct SAllocRec {\n"
"    void *ptr;\n"
"    size_t size;\n"
"    bool freed;\n"
"    struct SAllocRec *next;\n"
"} SAllocRec;\n\n"
"static SAllocRec *g_allocs = NULL;\n\n"
"static SAllocRec *sc_find_alloc(void *ptr) {\n"
"    for (SAllocRec *r = g_allocs; r; r = r->next) {\n"
"        if (r->ptr == ptr) return r;\n"
"    }\n"
"    return NULL;\n"
"}\n\n"
"static SV sv_builtin_memalloc(int argc, SV *argv) {\n"
"    if (argc != 1) {\n"
"        fprintf(stderr, \"Runtime error: memalloc expects exactly 1 argument\\n\");\n"
"        exit(1);\n"
"    }\n"
"    size_t n = (size_t)sv_to_num(argv[0]);\n"
"    if (n == 0) n = 1;\n"
"    void *p = calloc(1, n);\n"
"    if (!p) {\n"
"        fprintf(stderr, \"Runtime error: memalloc failed for %zu bytes\\n\", n);\n"
"        exit(1);\n"
"    }\n"
"    SAllocRec *r = (SAllocRec *)calloc(1, sizeof(SAllocRec));\n"
"    if (!r) {\n"
"        fprintf(stderr, \"Runtime error: allocator bookkeeping failed\\n\");\n"
"        exit(1);\n"
"    }\n"
"    r->ptr = p;\n"
"    r->size = n;\n"
"    r->freed = false;\n"
"    r->next = g_allocs;\n"
"    g_allocs = r;\n"
"    return sv_ptr(p);\n"
"}\n\n"
"static SV sv_builtin_memfree(int argc, SV *argv) {\n"
"    if (argc != 1) {\n"
"        fprintf(stderr, \"Runtime error: memfree expects exactly 1 argument\\n\");\n"
"        exit(1);\n"
"    }\n"
"    if (argv[0].t != SV_PTR) {\n"
"        fprintf(stderr, \"Runtime error: memfree expects a pointer value\\n\");\n"
"        exit(1);\n"
"    }\n"
"    if (!argv[0].as.ptr) return sv_null();\n"
"    SAllocRec *r = sc_find_alloc(argv[0].as.ptr);\n"
"    if (!r) {\n"
"        fprintf(stderr, \"Runtime error: memfree on untracked pointer %p\\n\", argv[0].as.ptr);\n"
"        exit(1);\n"
"    }\n"
"    if (r->freed) {\n"
"        fprintf(stderr, \"Runtime error: double free detected for pointer %p\\n\", argv[0].as.ptr);\n"
"        exit(1);\n"
"    }\n"
"    free(r->ptr);\n"
"    r->freed = true;\n"
"    return sv_null();\n"
"}\n\n"
"static void sc_mem_report_leaks(void) {\n"
"    size_t leaks = 0;\n"
"    size_t bytes = 0;\n"
"    for (SAllocRec *r = g_allocs; r; r = r->next) {\n"
"        if (!r->freed) {\n"
"            leaks++;\n"
"            bytes += r->size;\n"
"            free(r->ptr);\n"
"            r->freed = true;\n"
"        }\n"
"    }\n"
"    if (leaks > 0) {\n"
"        fprintf(stderr, \"[Subjective C] leaked allocations: %zu block(s), %zu byte(s). Auto-freed at shutdown.\\n\", leaks, bytes);\n"
"    }\n"
"}\n\n"
"static bool sv_truthy(SV v) {\n"
"    switch (v.t) {\n"
"        case SV_NULL: return false;\n"
"        case SV_BOOL: return v.as.b != 0;\n"
"        case SV_NUM: return v.as.num != 0.0;\n"
"        case SV_STR: return v.as.s && v.as.s[0] != '\\0';\n"
"        case SV_OBJ: return v.as.obj != NULL;\n"
"        case SV_PTR: return v.as.ptr != NULL;\n"
"    }\n"
"    return false;\n"
"}\n\n"
"static void sv_print(SV v) {\n"
"    switch (v.t) {\n"
"        case SV_NULL: printf(\"null\"); break;\n"
"        case SV_NUM: printf(\"%g\", v.as.num); break;\n"
"        case SV_BOOL: printf(v.as.b ? \"true\" : \"false\"); break;\n"
"        case SV_STR: printf(\"%s\", v.as.s ? v.as.s : \"\"); break;\n"
"        case SV_OBJ: printf(\"<%s object>\", v.as.obj && v.as.obj->cls ? v.as.obj->cls->name : \"object\"); break;\n"
"        case SV_PTR: printf(\"<ptr:%p>\", v.as.ptr); break;\n"
"    }\n"
"}\n\n"
"static SV sv_builtin_print(int argc, SV *argv) {\n"
"    for (int i = 0; i < argc; i++) {\n"
"        if (i) printf(\" \");\n"
"        sv_print(argv[i]);\n"
"    }\n"
"    printf(\"\\n\");\n"
"    return sv_null();\n"
"}\n\n"
"static SV sv_add(SV a, SV b) {\n"
"    if (a.t == SV_STR || b.t == SV_STR) {\n"
"        char buf[1024];\n"
"        char left[512];\n"
"        char right[512];\n"
"        if (a.t == SV_STR) snprintf(left, sizeof(left), \"%s\", a.as.s ? a.as.s : \"\");\n"
"        else snprintf(left, sizeof(left), \"%g\", sv_to_num(a));\n"
"        if (b.t == SV_STR) snprintf(right, sizeof(right), \"%s\", b.as.s ? b.as.s : \"\");\n"
"        else snprintf(right, sizeof(right), \"%g\", sv_to_num(b));\n"
"        snprintf(buf, sizeof(buf), \"%s%s\", left, right);\n"
"        return sv_str(buf);\n"
"    }\n"
"    return sv_num(sv_to_num(a) + sv_to_num(b));\n"
"}\n"
"static SV sv_sub(SV a, SV b) { return sv_num(sv_to_num(a) - sv_to_num(b)); }\n"
"static SV sv_mul(SV a, SV b) { return sv_num(sv_to_num(a) * sv_to_num(b)); }\n"
"static SV sv_div(SV a, SV b) { return sv_num(sv_to_num(a) / sv_to_num(b)); }\n"
"static SV sv_mod(SV a, SV b) { return sv_num(fmod(sv_to_num(a), sv_to_num(b))); }\n"
"static SV sv_neg(SV a) { return sv_num(-sv_to_num(a)); }\n"
"static SV sv_not(SV a) { return sv_bool(!sv_truthy(a)); }\n"
"static SV sv_eq(SV a, SV b) {\n"
"    if (a.t != b.t) return sv_bool(0);\n"
"    switch (a.t) {\n"
"        case SV_NULL: return sv_bool(1);\n"
"        case SV_NUM: return sv_bool(a.as.num == b.as.num);\n"
"        case SV_BOOL: return sv_bool(a.as.b == b.as.b);\n"
"        case SV_STR: return sv_bool(strcmp(a.as.s ? a.as.s : \"\", b.as.s ? b.as.s : \"\") == 0);\n"
"        case SV_OBJ: return sv_bool(a.as.obj == b.as.obj);\n"
"        case SV_PTR: return sv_bool(a.as.ptr == b.as.ptr);\n"
"    }\n"
"    return sv_bool(0);\n"
"}\n"
"static SV sv_lt(SV a, SV b) { return sv_bool(sv_to_num(a) < sv_to_num(b)); }\n"
"static SV sv_gt(SV a, SV b) { return sv_bool(sv_to_num(a) > sv_to_num(b)); }\n\n"
"static SField *sv_find_field(SObj *obj, const char *name) {\n"
"    for (SField *f = obj->fields; f; f = f->next) {\n"
"        if (strcmp(f->name, name) == 0) return f;\n"
"    }\n"
"    return NULL;\n"
"}\n\n"
"static void sv_define_attr(SV objv, const char *name, SV value, bool is_const) {\n"
"    if (objv.t != SV_OBJ || !objv.as.obj) return;\n"
"    SObj *obj = objv.as.obj;\n"
"    SField *f = sv_find_field(obj, name);\n"
"    if (f) {\n"
"        f->value = value;\n"
"        f->is_const = is_const;\n"
"        return;\n"
"    }\n"
"    f = (SField *)calloc(1, sizeof(SField));\n"
"    f->name = strdup(name);\n"
"    f->value = value;\n"
"    f->is_const = is_const;\n"
"    f->next = obj->fields;\n"
"    obj->fields = f;\n"
"}\n\n"
"static void sv_set_attr(SV objv, const char *name, SV value) {\n"
"    if (objv.t != SV_OBJ || !objv.as.obj) return;\n"
"    SObj *obj = objv.as.obj;\n"
"    SField *f = sv_find_field(obj, name);\n"
"    if (!f) {\n"
"        sv_define_attr(objv, name, value, false);\n"
"        return;\n"
"    }\n"
"    if (f->is_const) {\n"
"        fprintf(stderr, \"Runtime error: cannot mutate val field '%s'\\n\", name);\n"
"        exit(1);\n"
"    }\n"
"    f->value = value;\n"
"}\n\n"
"static SV sv_get_attr(SV objv, const char *name) {\n"
"    if (objv.t != SV_OBJ || !objv.as.obj) return sv_null();\n"
"    SField *f = sv_find_field(objv.as.obj, name);\n"
"    if (!f) return sv_null();\n"
"    return f->value;\n"
"}\n\n"
"static const SMethod *sv_find_method(SClass *cls, const char *name) {\n"
"    for (SClass *c = cls; c; c = c->parent) {\n"
"        for (int i = 0; i < c->method_count; i++) {\n"
"            if (strcmp(c->methods[i].name, name) == 0) return &c->methods[i];\n"
"        }\n"
"    }\n"
"    return NULL;\n"
"}\n\n"
"static void sv_run_init_chain(SObj *obj, SClass *cls) {\n"
"    if (!cls) return;\n"
"    sv_run_init_chain(obj, cls->parent);\n"
"    if (cls->init) cls->init(obj);\n"
"}\n\n"
"static SV sv_new_object(SClass *cls) {\n"
"    SObj *obj = (SObj *)calloc(1, sizeof(SObj));\n"
"    obj->cls = cls;\n"
"    obj->fields = NULL;\n"
"    sv_run_init_chain(obj, cls);\n"
"    return sv_from_obj(obj);\n"
"}\n\n"
"static SV sv_call_method(SV objv, const char *name, int argc, SV *argv) {\n"
"    if (objv.t != SV_OBJ || !objv.as.obj) {\n"
"        fprintf(stderr, \"Runtime error: method call on non-object\\n\");\n"
"        exit(1);\n"
"    }\n"
"    const SMethod *m = sv_find_method(objv.as.obj->cls, name);\n"
"    if (!m) {\n"
"        fprintf(stderr, \"Runtime error: method '%s' not found on class '%s'\\n\",\n"
"                name, objv.as.obj->cls ? objv.as.obj->cls->name : \"<unknown>\");\n"
"        exit(1);\n"
"    }\n"
"    return m->fn(objv.as.obj, argc, argv);\n"
"}\n\n");
}

static void emit_body_with_default_return(StrBuf *out, const char *body_with_braces) {
    const char *inner = body_with_braces;
    if (strncmp(inner, "{\n", 2) == 0) {
        inner += 2;
    }
    size_t n = strlen(inner);
    if (n >= 2 && inner[n - 2] == '}' && inner[n - 1] == '\n') {
        sb_reserve(out, n + 64);
        memcpy(out->data + out->len, inner, n - 2);
        out->len += n - 2;
        out->data[out->len] = '\0';
        sb_append(out, "    return sv_null();\n");
        sb_append(out, "}\n");
    } else {
        sb_append(out, inner);
        sb_append(out, "    return sv_null();\n");
    }
}

void emit_program(const Program *p, const char *out_path) {
    StrBuf out;
    sb_init(&out);

    emit_runtime(&out);
    sb_append(&out, p->structs_out.data ? p->structs_out.data : "");

    for (int i = 0; i < p->globals.len; i++) {
        sb_appendf(&out, "static SV %s;\n", p->globals.items[i].name);
    }
    sb_append(&out, "\n");

    for (int i = 0; i < p->funcs.len; i++) {
        sb_appendf(&out, "static SV fn_%s(int argc, SV *argv);\n", p->funcs.items[i].name);
    }

    for (int c = 0; c < p->classes.len; c++) {
        const ClassDecl *cl = &p->classes.items[c];
        sb_appendf(&out, "static SClass CLASS_%s;\n", cl->name);
        for (int m = 0; m < cl->methods.len; m++) {
            sb_appendf(&out, "static SV m_%s_%s(SObj *self, int argc, SV *argv);\n", cl->name, cl->methods.items[m].name);
        }
        sb_appendf(&out, "static void init_%s(SObj *self);\n", cl->name);
    }

    sb_append(&out, "\nstatic void sc_init_globals(void) {\n");
    for (int i = 0; i < p->globals.len; i++) {
        sb_appendf(&out, "    %s = %s;\n", p->globals.items[i].name, p->globals.items[i].init_expr);
    }
    sb_append(&out, "}\n\n");

    for (int i = 0; i < p->funcs.len; i++) {
        const FuncDecl *f = &p->funcs.items[i];
        sb_appendf(&out, "static SV fn_%s(int argc, SV *argv) ", f->name);
        sb_append(&out, "{\n");
        sb_append(&out, "    (void)argc;\n    (void)argv;\n");
        for (int j = 0; j < f->params.len; j++) {
            sb_appendf(&out, "    SV %s = (argc > %d) ? argv[%d] : sv_null();\n", f->params.items[j], j, j);
        }
        emit_body_with_default_return(&out, f->body_c);
        sb_append(&out, "\n");
    }

    for (int c = 0; c < p->classes.len; c++) {
        const ClassDecl *cl = &p->classes.items[c];

        sb_appendf(&out, "static void init_%s(SObj *self) {\n", cl->name);
        for (int f = 0; f < cl->fields.len; f++) {
            const FieldInit *fi = &cl->fields.items[f];
            sb_appendf(&out,
                       "    sv_define_attr(sv_from_obj(self), \"%s\", %s, %s);\n",
                       fi->name,
                       fi->expr,
                       fi->is_const ? "true" : "false");
        }
        sb_append(&out, "}\n\n");

        for (int m = 0; m < cl->methods.len; m++) {
            const FuncDecl *md = &cl->methods.items[m];
            sb_appendf(&out, "static SV m_%s_%s(SObj *self, int argc, SV *argv) {\n", cl->name, md->name);
            sb_append(&out, "    (void)argc;\n    (void)argv;\n");
            int start = 0;
            if (md->params.len > 0 && strcmp(md->params.items[0], "self") == 0) {
                start = 1;
            }
            for (int j = start; j < md->params.len; j++) {
                int arg_index = j - start;
                sb_appendf(&out, "    SV %s = (argc > %d) ? argv[%d] : sv_null();\n", md->params.items[j], arg_index, arg_index);
            }
            emit_body_with_default_return(&out, md->body_c);
            sb_append(&out, "\n");
        }

        sb_appendf(&out, "static const SMethod METHODS_%s[] = {\n", cl->name);
        for (int m = 0; m < cl->methods.len; m++) {
            sb_appendf(&out, "    {\"%s\", m_%s_%s},\n", cl->methods.items[m].name, cl->name, cl->methods.items[m].name);
        }
        sb_append(&out, "};\n");

        sb_appendf(&out,
                   "static SClass CLASS_%s = {\n"
                   "    .name = \"%s\",\n"
                   "    .parent = NULL,\n"
                   "    .methods = METHODS_%s,\n"
                   "    .method_count = %d,\n"
                   "    .init = init_%s\n"
                   "};\n\n",
                   cl->name,
                   cl->name,
                   cl->name,
                   cl->methods.len,
                   cl->name);
    }

    sb_append(&out, "static void sc_link_classes(void) {\n");
    for (int c = 0; c < p->classes.len; c++) {
        const ClassDecl *cl = &p->classes.items[c];
        if (cl->parent) {
            sb_appendf(&out, "    CLASS_%s.parent = &CLASS_%s;\n", cl->name, cl->parent);
        }
    }
    sb_append(&out, "}\n\n");

    bool has_main = false;
    for (int i = 0; i < p->funcs.len; i++) {
        if (strcmp(p->funcs.items[i].name, "main") == 0) {
            has_main = true;
            break;
        }
    }

    sb_append(&out,
              "int main(void) {\n"
              "    sc_link_classes();\n"
              "    sc_init_globals();\n");
    if (has_main) {
        sb_append(&out,
                  "    SV ret = fn_main(0, NULL);\n"
                  "    sc_mem_report_leaks();\n"
                  "    return (int)sv_to_num(ret);\n"
                  "}\n");
    } else {
        sb_append(&out, "    sc_mem_report_leaks();\n    return 0;\n}\n");
    }

    FILE *f = fopen(out_path, "wb");
    if (!f) {
        fprintf(stderr, "Could not open output file: %s\n", out_path);
        exit(1);
    }
    fwrite(out.data, 1, out.len, f);
    fclose(f);
}
