#include "tools.h"
#include "skills.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>

#define WS "/workspace"

static skill_store * g_skills = NULL;
void tools_set_skills(skill_store * st) { g_skills = st; }

tresult t_ok(const char * s) { tresult r = {1, strdup(s ? s : "")}; return r; }
tresult t_err(const char * s) { tresult r = {0, strdup(s ? s : "")}; return r; }

static char * js(const char * args, const char * key, const char * def) {
    jval * v = j_parse(args);
    char * out = NULL;
    if (v) {
        jval * f = j_get(v, key);
        const char * s = j_str(f);
        out = s ? strdup(s) : (def ? strdup(def) : NULL);
        j_free(v);
    } else out = def ? strdup(def) : NULL;
    return out;
}

static int ji(const char * args, const char * key, int def) {
    jval * v = j_parse(args);
    int out = def;
    if (v) { out = (int) j_num(j_get(v, key), def); j_free(v); }
    return out;
}

static char * run_cmd(const char * cmd, int timeout) {
    char full[8192];
    snprintf(full, sizeof(full), "cd %s && (%s) 2>&1", WS, cmd);
    FILE * p = popen(full, "r");
    if (!p) return strdup("error: failed to start shell");
    char buf[4096];
    size_t cap = 4096, n = 0;
    char * out = malloc(cap); out[0] = 0;
    time_t t0 = time(NULL);
    while (fgets(buf, sizeof(buf), p)) {
        size_t l = strlen(buf);
        if (n + l + 1 >= cap) { while (n + l + 1 >= cap) cap *= 2; out = realloc(out, cap); }
        memcpy(out + n, buf, l); n += l; out[n] = 0;
        if (n > 65536) { strcat(out, "\n[truncated]"); break; }
        if (time(NULL) - t0 >= timeout) { strcat(out, "\n[timeout]"); break; }
    }
    pclose(p);
    if (!n) { free(out); return strdup("(no output)"); }
    return out;
}

static char * safe_join(const char * p) {
    char * full = malloc(strlen(WS) + strlen(p) + 4);
    if (p[0] == '/') snprintf(full, strlen(WS) + strlen(p) + 4, "%s", p);
    else snprintf(full, strlen(WS) + strlen(p) + 4, "%s/%s", WS, p);
    if (strncmp(full, WS, strlen(WS)) != 0) { free(full); return NULL; }
    return full;
}

static tresult tool_shell(const char * a) {
    char * cmd = js(a, "command", "");
    if (!*cmd) { free(cmd); return t_err("missing 'command'"); }
    char * out = run_cmd(cmd, 30); free(cmd); return t_ok(out);
}

static tresult tool_read_file(const char * a) {
    char * p = js(a, "path", "");
    if (!*p) { free(p); return t_err("missing 'path'"); }
    char * full = safe_join(p); free(p);
    if (!full) return t_err("path outside /workspace");
    FILE * f = fopen(full, "rb");
    if (!f) { free(full); return t_err("cannot open file"); }
    free(full);
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz > 131072) sz = 131072;
    char * out = malloc(sz + 32);
    size_t n = fread(out, 1, sz, f); out[n] = 0;
    if (sz == 131072) strcat(out, "\n[truncated]");
    fclose(f); return t_ok(out);
}

static tresult tool_write_file(const char * a) {
    char * p = js(a, "path", "");
    char * c = js(a, "content", "");
    if (!*p) { free(p); free(c); return t_err("missing 'path'"); }
    char * full = safe_join(p); free(p);
    if (!full) { free(c); return t_err("path outside /workspace"); }
    char * slash = strrchr(full, '/');
    if (slash) { *slash = 0; mkdir(full, 0755); *slash = '/'; }
    FILE * f = fopen(full, "wb");
    if (!f) { free(full); free(c); return t_err("cannot write file"); }
    fputs(c, f); fclose(f); free(full);
    char msg[128]; snprintf(msg, sizeof(msg), "written %zu bytes", strlen(c));
    free(c); return t_ok(msg);
}

static tresult tool_calculate(const char * a) {
    char * e = js(a, "expression", "");
    if (!*e) { free(e); return t_err("missing 'expression'"); }
    char cmd[2048]; snprintf(cmd, sizeof(cmd), "echo \"scale=8; %s\" | bc -l 2>/dev/null", e);
    free(e); char * out = run_cmd(cmd, 10); return t_ok(out);
}

static tresult tool_get_time(const char * a) {
    (void) a;
    time_t t = time(NULL); char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S %Z", localtime(&t));
    return t_ok(buf);
}

static tresult tool_system_info(const char * a) {
    (void) a;
    return t_ok(run_cmd("echo '--- CPU ---'; lscpu | grep -E 'Model name|CPU\\(s\\)|Core' | head -5; echo '--- MEM ---'; free -h | head -2; echo '--- OS ---'; uname -a; echo '--- PWD ---'; pwd", 10));
}

static tresult tool_list_dir(const char * a) {
    char * p = js(a, "path", ".");
    int mx = ji(a, "max", 200);
    char * full = safe_join(p); free(p);
    if (!full) return t_err("path outside /workspace");
    DIR * d = opendir(full);
    if (!d) { free(full); return t_err("not a directory"); }
    struct dirent * e; int n = 0;
    size_t cap = 4096, len = 0; char * out = malloc(cap); out[0] = 0;
    while ((e = readdir(d))) {
        if (n++ >= mx) { strcat(out, "\n[truncated]"); break; }
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char line[512];
        char fp[2048]; snprintf(fp, sizeof(fp), "%s/%s", full, e->d_name);
        struct stat st; stat(fp, &st);
        int dir = S_ISDIR(st.st_mode);
        snprintf(line, sizeof(line), "%s %s%s\n", dir ? "[DIR ]" : "[FILE]", e->d_name, dir ? "/" : "");
        size_t l = strlen(line);
        if (len + l + 1 >= cap) { while (len + l + 1 >= cap) cap *= 2; out = realloc(out, cap); }
        memcpy(out + len, line, l); len += l; out[len] = 0;
    }
    closedir(d); free(full); return t_ok(out);
}

static tresult tool_search_files(const char * a) {
    char * pat = js(a, "pattern", "");
    char * root = js(a, "path", ".");
    int mx = ji(a, "max", 100);
    if (!*pat) { free(pat); free(root); return t_err("missing 'pattern'"); }
    char cmd[4096];
    snprintf(cmd, sizeof(cmd), "find %s/%s -type f -name '%s' 2>/dev/null | sed 's|^%s/||' | head -%d", WS, root, pat, WS, mx);
    free(pat); free(root);
    char * out = run_cmd(cmd, 20); return t_ok(out);
}

static tresult tool_grep(const char * a) {
    char * pat = js(a, "pattern", "");
    char * root = js(a, "path", ".");
    char * ext = js(a, "ext", "");
    int mx = ji(a, "max", 50);
    if (!*pat) { free(pat); free(root); free(ext); return t_err("missing 'pattern'"); }
    char cmd[4096];
    if (*ext) snprintf(cmd, sizeof(cmd), "grep -rnE --include='*%s' '%s' %s/%s 2>/dev/null | sed 's|^%s/||' | head -%d", ext, pat, WS, root, WS, mx);
    else snprintf(cmd, sizeof(cmd), "grep -rnE '%s' %s/%s 2>/dev/null | sed 's|^%s/||' | head -%d", pat, WS, root, WS, mx);
    free(pat); free(root); free(ext);
    char * out = run_cmd(cmd, 20); return t_ok(out);
}

static tresult tool_run_python(const char * a) {
    char * code = js(a, "code", "");
    if (!*code) { free(code); return t_err("missing 'code'"); }
    char * esc = malloc(strlen(code) * 2 + 1); size_t n = 0;
    for (const char * p = code; *p; p++) {
        if (*p == '\'') { esc[n++] = '\''; esc[n++] = '\\'; esc[n++] = '\''; esc[n++] = '\''; }
        else esc[n++] = *p;
    }
    esc[n] = 0; free(code);
    char cmd[16384]; snprintf(cmd, sizeof(cmd), "python3 -c '%s'", esc); free(esc);
    char * out = run_cmd(cmd, 20); return t_ok(out);
}

static tresult tool_http_get(const char * a) {
    char * url = js(a, "url", "");
    int t = ji(a, "timeout", 10);
    if (!*url) { free(url); return t_err("missing 'url'"); }
    if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8)) { free(url); return t_err("url must start with http(s)://"); }
    char cmd[4096]; snprintf(cmd, sizeof(cmd), "curl -sL --max-time %d '%s'", t, url);
    free(url); char * out = run_cmd(cmd, t + 5); return t_ok(out);
}

static tresult tool_hash(const char * a) {
    char * algo = js(a, "algo", "sha256");
    char * path = js(a, "path", "");
    char * text = js(a, "text", "");
    if (strcmp(algo, "md5") && strcmp(algo, "sha256")) { free(algo); free(path); free(text); return t_err("algo must be md5 or sha256"); }
    char cmd[8192];
    if (*path) {
        char * full = safe_join(path); free(path);
        if (!full) { free(algo); free(text); return t_err("path outside /workspace"); }
        snprintf(cmd, sizeof(cmd), "%ssum '%s'", algo, full); free(full);
    } else if (*text) {
        char * esc = malloc(strlen(text) * 2 + 1); size_t n = 0;
        for (const char * p = text; *p; p++) {
            if (*p == '\'') { esc[n++] = '\''; esc[n++] = '\\'; esc[n++] = '\''; esc[n++] = '\''; }
            else esc[n++] = *p;
        }
        esc[n] = 0; free(text);
        snprintf(cmd, sizeof(cmd), "printf '%%s' '%s' | %ssum", esc, algo); free(esc);
    } else { free(algo); free(path); free(text); return t_err("need 'path' or 'text'"); }
    free(algo); char * out = run_cmd(cmd, 10); return t_ok(out);
}

static tresult tool_env(const char * a) {
    char * name = js(a, "name", "");
    if (!*name) { free(name); return t_ok(run_cmd("env | sort | head -100", 10)); }
    const char * v = getenv(name); free(name);
    return t_ok(v ? v : "(unset)");
}

static tresult tool_git_status(const char * a) {
    char * p = js(a, "path", ".");
    char * full = safe_join(p); free(p);
    if (!full) return t_err("path outside /workspace");
    char cmd[4096];
    snprintf(cmd, sizeof(cmd), "git -C '%s' status --short && echo '--- log ---' && git -C '%s' log -5 --oneline", full, full);
    free(full); char * out = run_cmd(cmd, 10); return t_ok(out);
}

static tresult tool_json_parse(const char * a) {
    char * text = js(a, "text", "");
    char * key = js(a, "key", "");
    if (!*text) { free(text); free(key); return t_err("missing 'text'"); }
    jval * v = j_parse(text);
    if (!v) { free(text); free(key); return t_err("invalid json"); }
    jval * cur = v;
    if (*key) {
        char * kp = strdup(key), * save = kp, * tok;
        while ((tok = strtok(kp, "."))) {
            cur = j_get(cur, tok);
            if (!cur) { free(save); free(text); free(key); j_free(v); return t_err("key not found"); }
            kp = NULL;
        }
        free(save);
    }
    char * out = j_dump(cur, 1);
    free(text); free(key); j_free(v); return t_ok(out);
}

static tresult tool_skill(const char * args) {
    if (!g_skills) return t_err("skill store not initialized");
    char * name = js(args, "name", NULL);
    if (!name || !*name) {
        char * cat = skills_catalog(g_skills);
        free(name);
        return t_ok(cat ? cat : "no skills installed");
    }
    dskill * sk = skills_find(g_skills, name);
    if (!sk) {
        char m[256]; snprintf(m, sizeof(m), "skill not found: %s", name);
        free(name); return t_err(m);
    }
    if (sk->disable_model_invocation) {
        char m[256]; snprintf(m, sizeof(m), "skill '%s' is not model-invocable (user can load via /%s)", name, name);
        free(name); return t_err(m);
    }
    char * body = skills_get_body(g_skills, name);
    free(name);
    if (!body) return t_err("failed to read skill body");
    size_t cap = strlen(body) + 128;
    char * out = malloc(cap);
    snprintf(out, cap, "<skill_content name=\"%s\">\n%s\n</skill_content>", sk->name, body);
    free(body);
    tresult r = t_ok(out); free(out); return r;
}

void reg_init(registry * r) {
    r->n = 0;
#define ADD(NM, DS, PM, FN) do { tool_t * t = &r->items[r->n++]; t->name = NM; t->desc = DS; t->params = PM; t->fn = FN; } while (0)
    ADD("shell", "Run a shell command in /workspace. Use for listing, running programs, git, etc.", "{\"command\":\"string\"}", tool_shell);
    ADD("skill", "Load a skill's full instructions by name. Call this when a task matches an available skill listed in the system prompt. Omit name to list skills.", "{\"name\":\"string\"}", tool_skill);
    ADD("read_file", "Read a text file under /workspace.", "{\"path\":\"string\"}", tool_read_file);
    ADD("write_file", "Write content to a file under /workspace.", "{\"path\":\"string\",\"content\":\"string\"}", tool_write_file);
    ADD("list_dir", "List files and directories with type and size.", "{\"path\":\"string\",\"max\":number}", tool_list_dir);
    ADD("search_files", "Find files by glob name pattern recursively.", "{\"pattern\":\"string\",\"path\":\"string\",\"max\":number}", tool_search_files);
    ADD("grep", "Search text in files, return file:line.", "{\"pattern\":\"string\",\"path\":\"string\",\"ext\":\"string\",\"max\":number}", tool_grep);
    ADD("run_python", "Execute Python code, return stdout/stderr.", "{\"code\":\"string\"}", tool_run_python);
    ADD("http_get", "HTTP GET a URL, return response body.", "{\"url\":\"string\",\"timeout\":number}", tool_http_get);
    ADD("hash", "Compute md5 or sha256 of a file or text.", "{\"path\":\"string\"|\"text\":\"string\",\"algo\":\"string\"}", tool_hash);
    ADD("env", "Query an environment variable, or list all.", "{\"name\":\"string\"}", tool_env);
    ADD("git_status", "Show git status and recent log.", "{\"path\":\"string\"}", tool_git_status);
    ADD("json_parse", "Parse/pretty-print JSON or extract a dotted key.", "{\"text\":\"string\",\"key\":\"string\"}", tool_json_parse);
    ADD("system_info", "Get CPU, memory, OS, current directory.", "{}", tool_system_info);
    ADD("calculate", "Evaluate arithmetic expression with bc.", "{\"expression\":\"string\"}", tool_calculate);
    ADD("get_time", "Get current date and time.", "{}", tool_get_time);
#undef ADD
}

tool_t * reg_find(registry * r, const char * name) {
    for (int i = 0; i < r->n; i++) if (!strcmp(r->items[i].name, name)) return &r->items[i];
    return NULL;
}

tresult reg_call(registry * r, const char * name, const char * args) {
    const char * tool = name;
    jval * v = j_parse(args);
    if (v) {
        if (j_has(v, "expression") && !j_has(v, "command")) tool = "calculate";
        else if (j_has(v, "path") && j_has(v, "content")) tool = "write_file";
        else if (j_has(v, "path") && !j_has(v, "content")) tool = "read_file";
        else if (j_has(v, "command")) {
            const char * c = j_str(j_get(v, "command"));
            if (c && reg_find(r, c)) tool = c;
        }
        j_free(v);
    }
    tool_t * t = reg_find(r, tool);
    if (!t) return t_err("unknown tool");
    return t->fn(args);
}

char * reg_describe(const registry * r) {
    size_t cap = 4096, len = 0; char * out = malloc(cap); out[0] = 0;
    for (int i = 0; i < r->n; i++) {
        char line[1024];
        int n = snprintf(line, sizeof(line), "- %s: %s\n  args: %s\n", r->items[i].name, r->items[i].desc, r->items[i].params);
        if (len + n + 1 >= cap) { while (len + n + 1 >= cap) cap *= 2; out = realloc(out, cap); }
        memcpy(out + len, line, n); len += n; out[len] = 0;
    }
    return out;
}

char * reg_names(const registry * r) {
    size_t cap = 512, len = 0; char * out = malloc(cap); out[0] = 0;
    for (int i = 0; i < r->n; i++) {
        size_t l = strlen(r->items[i].name) + 1;
        if (len + l + 1 >= cap) { while (len + l + 1 >= cap) cap *= 2; out = realloc(out, cap); }
        strcat(out, r->items[i].name); len += l - 1;
        strcat(out, " "); len += 1;
    }
    return out;
}
