#include "json.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#if defined(__x86_64__) || defined(__i386__)
#include <emmintrin.h>
#define AC_SIMD 1
#endif

typedef struct { const char * p; const char * end; } parser;

static void skip_ws(parser * ps) {
#ifdef AC_SIMD
    const __m128i sp = _mm_set1_epi8(' ');
    while (ps->p + 16 <= ps->end) {
        __m128i v = _mm_loadu_si128((const __m128i *) ps->p);
        __m128i eq = _mm_cmpeq_epi8(v, sp);
        unsigned m = (unsigned) _mm_movemask_epi8(eq);
        if (m == 0xFFFF) { ps->p += 16; continue; }
        unsigned z = _mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_and_si128(v, _mm_set1_epi8(-1)), _mm_set1_epi8(0)));
        (void) z;
        while (ps->p < ps->end && (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')) ps->p++;
        return;
    }
#endif
    while (ps->p < ps->end && (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')) ps->p++;
}

static jval * parse_val(parser * ps);

static char * parse_string(parser * ps) {
    if (ps->p >= ps->end || *ps->p != '"') return NULL;
    ps->p++;
    size_t cap = 32, n = 0;
    char * out = (char *) malloc(cap);
    while (ps->p < ps->end) {
        char c = *ps->p++;
        if (c == '"') { out[n] = 0; return out; }
        if (c == '\\' && ps->p < ps->end) {
            char e = *ps->p++;
            switch (e) {
                case 'n': c = '\n'; break; case 't': c = '\t'; break;
                case 'r': c = '\r'; break; case 'b': c = '\b'; break;
                case 'f': c = '\f'; break; case '/': c = '/'; break;
                case '"': c = '"'; break; case '\\': c = '\\'; break;
                case 'u': {
                    if (ps->p + 4 <= ps->end) {
                        unsigned cp = 0;
                        for (int i = 0; i < 4; i++) {
                            char h = *ps->p++;
                            cp = cp * 16 + (h >= '0' && h <= '9' ? h - '0' :
                                 h >= 'a' && h <= 'f' ? h - 'a' + 10 :
                                 h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0);
                        }
                        if (cp < 0x80) c = (char) cp;
                        else if (cp < 0x800) {
                            if (n + 2 >= cap) { cap *= 2; out = (char *) realloc(out, cap); }
                            out[n++] = (char)(0xC0 | (cp >> 6));
                            c = (char)(0x80 | (cp & 0x3F));
                        } else {
                            if (n + 3 >= cap) { cap *= 2; out = (char *) realloc(out, cap); }
                            out[n++] = (char)(0xE0 | (cp >> 12));
                            out[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                            c = (char)(0x80 | (cp & 0x3F));
                        }
                    }
                    break;
                }
                default: c = e; break;
            }
        }
        if (n + 1 >= cap) { cap *= 2; out = (char *) realloc(out, cap); }
        out[n++] = c;
    }
    free(out);
    return NULL;
}

static jval * parse_val(parser * ps) {
    skip_ws(ps);
    if (ps->p >= ps->end) return NULL;
    char c = *ps->p;
    if (c == '"') {
        char * s = parse_string(ps);
        if (!s) return NULL;
        jval * v = j_new_str(s); free(s); return v;
    }
    if (c == '{') {
        ps->p++;
        jval * o = j_new_obj();
        skip_ws(ps);
        if (ps->p < ps->end && *ps->p == '}') { ps->p++; return o; }
        while (ps->p < ps->end) {
            skip_ws(ps);
            char * k = parse_string(ps);
            if (!k) { j_free(o); return NULL; }
            skip_ws(ps);
            if (ps->p >= ps->end || *ps->p != ':') { free(k); j_free(o); return NULL; }
            ps->p++;
            jval * v = parse_val(ps);
            if (!v) { free(k); j_free(o); return NULL; }
            j_obj_set(o, k, v); free(k);
            skip_ws(ps);
            if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
            if (ps->p < ps->end && *ps->p == '}') { ps->p++; break; }
            j_free(o); return NULL;
        }
        return o;
    }
    if (c == '[') {
        ps->p++;
        jval * a = j_new_arr();
        skip_ws(ps);
        if (ps->p < ps->end && *ps->p == ']') { ps->p++; return a; }
        while (ps->p < ps->end) {
            jval * v = parse_val(ps);
            if (!v) { j_free(a); return NULL; }
            j_arr_push(a, v);
            skip_ws(ps);
            if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
            if (ps->p < ps->end && *ps->p == ']') { ps->p++; break; }
            j_free(a); return NULL;
        }
        return a;
    }
    if (c == 't' && ps->p + 4 <= ps->end && !strncmp(ps->p, "true", 4)) { ps->p += 4; return j_new_bool(1); }
    if (c == 'f' && ps->p + 5 <= ps->end && !strncmp(ps->p, "false", 5)) { ps->p += 5; return j_new_bool(0); }
    if (c == 'n' && ps->p + 4 <= ps->end && !strncmp(ps->p, "null", 4)) { ps->p += 4; return j_new_null(); }
    if (c == '-' || (c >= '0' && c <= '9')) {
        char * ep = NULL;
        double d = strtod(ps->p, &ep);
        if (ep == ps->p) return NULL;
        ps->p = ep;
        return j_new_num(d);
    }
    return NULL;
}

jval * j_parse_n(const char * s, size_t n) {
    parser ps = { s, s + n };
    jval * v = parse_val(&ps);
    return v;
}

jval * j_parse(const char * s) { return j_parse_n(s, strlen(s)); }

void j_free(jval * v) {
    if (!v) return;
    switch (v->type) {
        case J_STR: free(v->u.str); break;
        case J_ARR:
            for (size_t i = 0; i < v->u.arr.n; i++) j_free(v->u.arr.items[i]);
            free(v->u.arr.items); break;
        case J_OBJ:
            for (size_t i = 0; i < v->u.obj.n; i++) { free(v->u.obj.keys[i]); j_free(v->u.obj.vals[i]); }
            free(v->u.obj.keys); free(v->u.obj.vals); break;
        default: break;
    }
    free(v);
}

static void dump_buf(const jval * v, char ** buf, size_t * len, size_t * cap, int pretty, int depth);

static void put(char ** b, size_t * len, size_t * cap, const char * s, size_t n) {
    if (*len + n + 1 >= *cap) { while (*len + n + 1 >= *cap) *cap *= 2; *b = (char *) realloc(*b, *cap); }
    memcpy(*b + *len, s, n); *len += n; (*b)[*len] = 0;
}

static void put_indent(char ** b, size_t * len, size_t * cap, int pretty, int depth) {
    if (!pretty) return;
    put(b, len, cap, "\n", 1);
    for (int i = 0; i < depth; i++) put(b, len, cap, "  ", 2);
}

static void dump_str(const char * s, char ** b, size_t * len, size_t * cap) {
    put(b, len, cap, "\"", 1);
    for (const char * p = s; *p; p++) {
        switch (*p) {
            case '"': put(b, len, cap, "\\\"", 2); break;
            case '\\': put(b, len, cap, "\\\\", 2); break;
            case '\n': put(b, len, cap, "\\n", 2); break;
            case '\t': put(b, len, cap, "\\t", 2); break;
            case '\r': put(b, len, cap, "\\r", 2); break;
            default: put(b, len, cap, p, 1); break;
        }
    }
    put(b, len, cap, "\"", 1);
}

static void dump_buf(const jval * v, char ** b, size_t * len, size_t * cap, int pretty, int depth) {
    if (!v) { put(b, len, cap, "null", 4); return; }
    switch (v->type) {
        case J_NULL: put(b, len, cap, "null", 4); break;
        case J_BOOL: put(b, len, cap, v->u.b ? "true" : "false", v->u.b ? 4 : 5); break;
        case J_NUM: { char tmp[64]; int n = snprintf(tmp, sizeof(tmp), "%.10g", v->u.num); put(b, len, cap, tmp, n); break; }
        case J_STR: dump_str(v->u.str, b, len, cap); break;
        case J_ARR:
            put(b, len, cap, "[", 1);
            for (size_t i = 0; i < v->u.arr.n; i++) {
                if (i) put(b, len, cap, ",", 1);
                put_indent(b, len, cap, pretty, depth + 1);
                dump_buf(v->u.arr.items[i], b, len, cap, pretty, depth + 1);
            }
            if (v->u.arr.n) put_indent(b, len, cap, pretty, depth);
            put(b, len, cap, "]", 1);
            break;
        case J_OBJ:
            put(b, len, cap, "{", 1);
            for (size_t i = 0; i < v->u.obj.n; i++) {
                if (i) put(b, len, cap, ",", 1);
                put_indent(b, len, cap, pretty, depth + 1);
                dump_str(v->u.obj.keys[i], b, len, cap);
                put(b, len, cap, ":", 1);
                if (pretty) put(b, len, cap, " ", 1);
                dump_buf(v->u.obj.vals[i], b, len, cap, pretty, depth + 1);
            }
            if (v->u.obj.n) put_indent(b, len, cap, pretty, depth);
            put(b, len, cap, "}", 1);
            break;
    }
}

char * j_dump(const jval * v, int pretty) {
    size_t cap = 256, len = 0;
    char * b = (char *) malloc(cap); b[0] = 0;
    dump_buf(v, &b, &len, &cap, pretty, 0);
    return b;
}

jval * j_new_null(void) { jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_NULL; return v; }
jval * j_new_bool(int b) { jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_BOOL; v->u.b = b; return v; }
jval * j_new_num(double n) { jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_NUM; v->u.num = n; return v; }
jval * j_new_str(const char * s) {
    jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_STR;
    v->u.str = (char *) malloc(strlen(s) + 1); strcpy(v->u.str, s); return v;
}
jval * j_new_arr(void) { jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_ARR; return v; }
jval * j_new_obj(void) { jval * v = (jval *) calloc(1, sizeof(jval)); v->type = J_OBJ; return v; }

void j_arr_push(jval * a, jval * v) {
    if (!a || a->type != J_ARR) return;
    if (a->u.arr.n >= a->u.arr.cap) {
        a->u.arr.cap = a->u.arr.cap ? a->u.arr.cap * 2 : 8;
        a->u.arr.items = (jval **) realloc(a->u.arr.items, a->u.arr.cap * sizeof(jval *));
    }
    a->u.arr.items[a->u.arr.n++] = v;
}

void j_obj_set(jval * o, const char * k, jval * v) {
    if (!o || o->type != J_OBJ) return;
    for (size_t i = 0; i < o->u.obj.n; i++) {
        if (!strcmp(o->u.obj.keys[i], k)) { j_free(o->u.obj.vals[i]); o->u.obj.vals[i] = v; return; }
    }
    if (o->u.obj.n >= o->u.obj.cap) {
        o->u.obj.cap = o->u.obj.cap ? o->u.obj.cap * 2 : 8;
        o->u.obj.keys = (char **) realloc(o->u.obj.keys, o->u.obj.cap * sizeof(char *));
        o->u.obj.vals = (jval **) realloc(o->u.obj.vals, o->u.obj.cap * sizeof(jval *));
    }
    o->u.obj.keys[o->u.obj.n] = (char *) malloc(strlen(k) + 1);
    strcpy(o->u.obj.keys[o->u.obj.n], k);
    o->u.obj.vals[o->u.obj.n] = v;
    o->u.obj.n++;
}

jval * j_get(const jval * v, const char * key) {
    if (!v || v->type != J_OBJ) return NULL;
    for (size_t i = 0; i < v->u.obj.n; i++) if (!strcmp(v->u.obj.keys[i], key)) return v->u.obj.vals[i];
    return NULL;
}
jval * j_at(const jval * v, size_t i) {
    if (!v || v->type != J_ARR || i >= v->u.arr.n) return NULL;
    return v->u.arr.items[i];
}
const char * j_str(const jval * v) { return (v && v->type == J_STR) ? v->u.str : NULL; }
double j_num(const jval * v, double def) { return (v && v->type == J_NUM) ? v->u.num : def; }
int j_bool(const jval * v, int def) { return (v && v->type == J_BOOL) ? v->u.b : def; }
size_t j_len(const jval * v) {
    if (!v) return 0;
    if (v->type == J_ARR) return v->u.arr.n;
    if (v->type == J_OBJ) return v->u.obj.n;
    if (v->type == J_STR) return strlen(v->u.str);
    return 0;
}
int j_has(const jval * v, const char * key) { return j_get(v, key) != NULL; }
const char * j_key(const jval * v, size_t i) {
    return (v && v->type == J_OBJ && i < v->u.obj.n) ? v->u.obj.keys[i] : NULL;
}
