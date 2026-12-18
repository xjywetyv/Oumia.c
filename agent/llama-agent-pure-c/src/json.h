#ifndef AC_JSON_H
#define AC_JSON_H

#include <stddef.h>

typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } jtype;

typedef struct jval jval;
struct jval {
    jtype type;
    union {
        int b;
        double num;
        char * str;
        struct { jval ** items; size_t n, cap; } arr;
        struct { char ** keys; jval ** vals; size_t n, cap; } obj;
    } u;
};

jval * j_parse(const char * s);
jval * j_parse_n(const char * s, size_t n);
void   j_free(jval * v);
char * j_dump(const jval * v, int pretty);

jval * j_new_null(void);
jval * j_new_bool(int b);
jval * j_new_num(double n);
jval * j_new_str(const char * s);
jval * j_new_arr(void);
jval * j_new_obj(void);
void   j_arr_push(jval * a, jval * v);
void   j_obj_set(jval * o, const char * k, jval * v);

jval * j_get(const jval * v, const char * key);
jval * j_at(const jval * v, size_t i);
const char * j_str(const jval * v);
double j_num(const jval * v, double def);
int    j_bool(const jval * v, int def);
size_t j_len(const jval * v);
int    j_has(const jval * v, const char * key);
const char * j_key(const jval * v, size_t i);

#endif
