#ifndef AC_SKILLS_H
#define AC_SKILLS_H

#include "json.h"

#define SKILL_NAME_MAX 128

typedef struct {
    char name[SKILL_NAME_MAX];
    char * description;
    char * when_to_use;
    char * body;
    char * path;
    int disable_model_invocation;
    int user_invocable;
    int valid;
} dskill;

typedef struct {
    dskill items[64];
    int n;
    char * dir;
} skill_store;

void    skills_init(skill_store * st, const char * dir);
void    skills_free(skill_store * st);
void    skills_refresh(skill_store * st);
dskill *skills_find(skill_store * st, const char * name);
char *  skills_list_json(skill_store * st);
char *  skills_catalog(skill_store * st);
char *  skills_get_body(skill_store * st, const char * name);

typedef struct { int ok; char * msg; } skill_result;
skill_result skills_install(skill_store * st, const char * name, const char * content);
skill_result skills_remove(skill_store * st, const char * name);

int skill_name_valid(const char * name);

#endif
