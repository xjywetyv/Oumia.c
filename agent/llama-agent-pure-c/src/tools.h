#ifndef AC_TOOLS_H
#define AC_TOOLS_H

#include "json.h"
#include "skills.h"

typedef struct { int ok; char * out; } tresult;

typedef tresult (*tool_fn)(const char * args_json);

typedef struct {
    const char * name;
    const char * desc;
    const char * params;
    tool_fn fn;
} tool_t;

#define MAX_TOOLS 32

typedef struct {
    tool_t items[MAX_TOOLS];
    int n;
} registry;

void tools_set_skills(skill_store * st);
void reg_init(registry * r);
tool_t * reg_find(registry * r, const char * name);
tresult  reg_call(registry * r, const char * name, const char * args);
char *   reg_describe(const registry * r);
char *   reg_names(const registry * r);

tresult t_ok(const char * s);
tresult t_err(const char * s);

#endif
