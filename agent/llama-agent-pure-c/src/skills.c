#define _GNU_SOURCE
#include "skills.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

static char * xstrdup(const char * s) { return s ? strdup(s) : NULL; }

static char * trim(char * s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char * e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

int skill_name_valid(const char * name) {
    if (!name || !*name) return 0;
    const char * p = name;
    if (!islower((unsigned char)*p) && !isdigit((unsigned char)*p)) return 0;
    int prev_dash = 0;
    for (; *p; p++) {
        if (islower((unsigned char)*p) || isdigit((unsigned char)*p)) { prev_dash = 0; }
        else if (*p == '-') { if (prev_dash) return 0; prev_dash = 1; }
        else return 0;
    }
    return !prev_dash;
}

static char * unquote(char * v) {
    v = trim(v);
    size_t n = strlen(v);
    if (n >= 2 && ((v[0] == '"' && v[n-1] == '"') || (v[0] == '\'' && v[n-1] == '\''))) {
        v[n-1] = 0; return v + 1;
    }
    return v;
}

static void parse_frontmatter(const char * content, dskill * sk) {
    sk->description = NULL; sk->when_to_use = NULL;
    sk->disable_model_invocation = 0; sk->user_invocable = 1;
    sk->body = NULL; sk->valid = 0;

    const char * first = content;
    while (*first && (*first == '\n' || *first == '\r')) first++;
    if (strncmp(first, "---", 3) != 0) return;
    const char * nl = strchr(first, '\n');
    if (!nl) return;
    const char * fm = nl + 1;
    const char * end = strstr(fm, "\n---");
    if (!end) return;
    size_t fm_len = (size_t)(end - fm);
    sk->body = xstrdup(end + 4);
    char * fmcopy = malloc(fm_len + 1);
    memcpy(fmcopy, fm, fm_len); fmcopy[fm_len] = 0;

    char * save = NULL;
    char * line = strtok_r(fmcopy, "\n", &save);
    while (line) {
        char * t = trim(line);
        if (*t && *t != '#') {
            char * colon = strchr(t, ':');
            if (colon) {
                *colon = 0;
                char * key = trim(t);
                char * val = unquote(colon + 1);
                if (!strcmp(key, "name")) {
                    if (skill_name_valid(val)) snprintf(sk->name, sizeof(sk->name), "%s", val);
                } else if (!strcmp(key, "description")) {
                    free(sk->description); sk->description = xstrdup(val);
                } else if (!strcmp(key, "whenToUse")) {
                    free(sk->when_to_use); sk->when_to_use = xstrdup(val);
                } else if (!strcmp(key, "disable-model-invocation")) {
                    sk->disable_model_invocation = (!strcmp(val, "true") || !strcmp(val, "yes"));
                } else if (!strcmp(key, "user-invocable")) {
                    sk->user_invocable = !(!strcmp(val, "false") || !strcmp(val, "no"));
                }
            }
        }
        line = strtok_r(NULL, "\n", &save);
    }
    free(fmcopy);
    if (sk->name[0] && sk->description && *sk->description) sk->valid = 1;
}

static char * read_file(const char * path) {
    FILE * f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    char * b = malloc((size_t)sz + 1);
    size_t k = fread(b, 1, (size_t)sz, f); b[k] = 0;
    fclose(f); return b;
}

static void free_skill(dskill * sk) {
    free(sk->description); free(sk->when_to_use); free(sk->body); free(sk->path);
    memset(sk, 0, sizeof(*sk));
}

static int load_one(skill_store * st, const char * path) {
    char * content = read_file(path);
    if (!content) return 0;
    dskill tmp; memset(&tmp, 0, sizeof(tmp));
    parse_frontmatter(content, &tmp);
    free(content);
    if (!tmp.valid) { free_skill(&tmp); return 0; }
    if (st->n >= 64) { free_skill(&tmp); return 0; }
    for (int i = 0; i < st->n; i++)
        if (!strcmp(st->items[i].name, tmp.name)) { free_skill(&tmp); return 0; }
    tmp.path = xstrdup(path);
    st->items[st->n++] = tmp;
    return 1;
}

void skills_refresh(skill_store * st) {
    for (int i = 0; i < st->n; i++) free_skill(&st->items[i]);
    st->n = 0;
    if (!st->dir) return;
    DIR * d = opendir(st->dir);
    if (!d) return;
    struct dirent * de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char path[2048];
        snprintf(path, sizeof(path), "%s/%s", st->dir, de->d_name);
        struct stat s;
        if (stat(path, &s) != 0) continue;
        if (S_ISDIR(s.st_mode)) {
            char sp[2048];
            snprintf(sp, sizeof(sp), "%s/SKILL.md", path);
            load_one(st, sp);
        } else if (S_ISREG(s.st_mode)) {
            size_t ln = strlen(de->d_name);
            if (ln > 3 && !strcmp(de->d_name + ln - 3, ".md")) load_one(st, path);
        }
    }
    closedir(d);
}

void skills_init(skill_store * st, const char * dir) {
    memset(st, 0, sizeof(*st));
    st->dir = xstrdup(dir ? dir : "./skills");
    skills_refresh(st);
}

void skills_free(skill_store * st) {
    skills_refresh(st);
    free(st->dir); st->dir = NULL;
}

dskill * skills_find(skill_store * st, const char * name) {
    for (int i = 0; i < st->n; i++)
        if (!strcmp(st->items[i].name, name)) return &st->items[i];
    return NULL;
}

char * skills_get_body(skill_store * st, const char * name) {
    dskill * sk = skills_find(st, name);
    if (!sk) return NULL;
    char * content = read_file(sk->path);
    if (!content) return xstrdup(sk->body ? sk->body : "");
    free(content);
    return xstrdup(sk->body ? sk->body : "");
}

char * skills_list_json(skill_store * st) {
    jval * arr = j_new_arr();
    for (int i = 0; i < st->n; i++) {
        dskill * sk = &st->items[i];
        jval * o = j_new_obj();
        j_obj_set(o, "name", j_new_str(sk->name));
        j_obj_set(o, "description", j_new_str(sk->description ? sk->description : ""));
        if (sk->when_to_use) j_obj_set(o, "whenToUse", j_new_str(sk->when_to_use));
        j_obj_set(o, "disableModelInvocation", j_new_bool(sk->disable_model_invocation));
        j_obj_set(o, "userInvocable", j_new_bool(sk->user_invocable));
        j_arr_push(arr, o);
    }
    char * out = j_dump(arr, 0);
    j_free(arr);
    return out;
}

char * skills_catalog(skill_store * st) {
    if (st->n == 0) return NULL;
    size_t cap = 4096;
    char * s = malloc(cap); s[0] = 0;
    size_t len = 0;
#define CAT(...) do { int n = snprintf(s+len, cap-len, __VA_ARGS__); if (n>0) len+=n; if (len>=cap){cap*=2;s=realloc(s,cap);} } while(0)
    CAT("\n\nAvailable skills (call the 'skill' tool with name to load full instructions):\n");
    for (int i = 0; i < st->n; i++) {
        dskill * sk = &st->items[i];
        if (sk->disable_model_invocation) continue;
        CAT("- %s: %s\n", sk->name, sk->description ? sk->description : "");
    }
#undef CAT
    return s;
}

skill_result skills_install(skill_store * st, const char * name, const char * content) {
    skill_result r = { 0, NULL };
    if (!skill_name_valid(name)) { r.msg = xstrdup("invalid name: must be lowercase kebab-case"); return r; }
    if (!content || !*content) { r.msg = xstrdup("empty content"); return r; }

    dskill tmp; memset(&tmp, 0, sizeof(tmp));
    parse_frontmatter(content, &tmp);
    if (!tmp.valid) {
        free_skill(&tmp);
        r.msg = xstrdup("invalid SKILL.md: need valid frontmatter with name and description");
        return r;
    }
    if (strcmp(tmp.name, name) != 0) {
        char m[512]; snprintf(m, sizeof(m), "name mismatch: frontmatter '%s' vs requested '%s'", tmp.name, name);
        free_skill(&tmp); r.msg = xstrdup(m); return r;
    }
    free_skill(&tmp);

    mkdir(st->dir, 0755);
    char dirp[2048];
    snprintf(dirp, sizeof(dirp), "%s/%s", st->dir, name);
    mkdir(dirp, 0755);
    char path[2048];
    snprintf(path, sizeof(path), "%s/SKILL.md", dirp);
    FILE * f = fopen(path, "wb");
    if (!f) { r.msg = xstrdup("failed to write skill file"); return r; }
    fwrite(content, 1, strlen(content), f);
    fclose(f);
    skills_refresh(st);
    r.ok = 1;
    r.msg = xstrdup("installed");
    return r;
}

skill_result skills_remove(skill_store * st, const char * name) {
    skill_result r = { 0, NULL };
    if (!skill_name_valid(name)) { r.msg = xstrdup("invalid name"); return r; }
    char dirp[2048];
    snprintf(dirp, sizeof(dirp), "%s/%s", st->dir, name);
    char flat[2048];
    snprintf(flat, sizeof(flat), "%s/%s.md", st->dir, name);
    struct stat s;
    if (stat(dirp, &s) == 0 && S_ISDIR(s.st_mode)) {
        char path[2048];
        snprintf(path, sizeof(path), "%s/SKILL.md", dirp);
        unlink(path); rmdir(dirp);
    } else if (stat(flat, &s) == 0) {
        unlink(flat);
    } else { r.msg = xstrdup("skill not found"); return r; }
    skills_refresh(st);
    r.ok = 1; r.msg = xstrdup("removed");
    return r;
}
