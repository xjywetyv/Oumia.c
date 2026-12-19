#define _GNU_SOURCE
#include "agent.h"
#include "ui/oumia_page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>

#define PORT 8082
#define BACKLOG 16

static registry g_reg;
static agent_cfg g_cfg;
static agent * g_agent = NULL;
static skill_store g_skills;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_req = 0, g_tool_calls = 0, g_tokens = 0, g_total_ms = 0;

typedef struct { int fd; } client;

static void send_all(int fd, const char * s, size_t n) {
    size_t off = 0;
    while (off < n) {
        ssize_t k = send(fd, s + off, n - off, MSG_NOSIGNAL);
        if (k <= 0) break;
        off += k;
    }
}

static void http_resp(int fd, int code, const char * ctype, const char * body) {
    char hdr[512];
    const char * reason = code == 200 ? "OK" : code == 400 ? "Bad Request" : "Internal Server Error";
    int n = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n",
        code, reason, ctype, strlen(body));
    send_all(fd, hdr, n);
    send_all(fd, body, strlen(body));
}

static void resp_json(int fd, int code, const char * json) {
    http_resp(fd, code, "application/json", json);
}

static void handle_skills(int fd, const char * method, const char * path, const char * body) {
    if (!strcmp(method, "GET") && !strcmp(path, "/v1/skills")) {
        char * j = skills_list_json(&g_skills);
        resp_json(fd, 200, j); free(j); return;
    }
    if (!strcmp(method, "POST") && !strcmp(path, "/v1/skills/install")) {
        jval * o = body ? j_parse(body) : NULL;
        const char * name = o ? j_str(j_get(o, "name")) : NULL;
        const char * content = o ? j_str(j_get(o, "content")) : NULL;
        if (!name || !content) { resp_json(fd, 400, "{\"ok\":false,\"msg\":\"name and content required\"}"); if(o)j_free(o); return; }
        skill_result r = skills_install(&g_skills, name, content);
        agent_set_skills(g_agent, &g_skills);
        jval * res = j_new_obj(); j_obj_set(res, "ok", j_new_bool(r.ok)); j_obj_set(res, "msg", j_new_str(r.msg ? r.msg : ""));
        char * out = j_dump(res, 0); resp_json(fd, r.ok ? 200 : 400, out); free(out); j_free(res);
        free(r.msg); j_free(o); return;
    }
    if (!strcmp(method, "POST") && !strcmp(path, "/v1/skills/remove")) {
        jval * o = body ? j_parse(body) : NULL;
        const char * name = o ? j_str(j_get(o, "name")) : NULL;
        if (!name) { resp_json(fd, 400, "{\"ok\":false,\"msg\":\"name required\"}"); if(o)j_free(o); return; }
        skill_result r = skills_remove(&g_skills, name);
        agent_set_skills(g_agent, &g_skills);
        jval * res = j_new_obj(); j_obj_set(res, "ok", j_new_bool(r.ok)); j_obj_set(res, "msg", j_new_str(r.msg ? r.msg : ""));
        char * out = j_dump(res, 0); resp_json(fd, r.ok ? 200 : 400, out); free(out); j_free(res);
        free(r.msg); j_free(o); return;
    }
    if (!strcmp(method, "GET") && strncmp(path, "/v1/skills/", 11) == 0) {
        const char * name = path + 11;
        char * b = skills_get_body(&g_skills, name);
        if (!b) { resp_json(fd, 404, "{\"error\":\"skill not found\"}"); return; }
        jval * res = j_new_obj(); j_obj_set(res, "name", j_new_str(name)); j_obj_set(res, "body", j_new_str(b));
        char * out = j_dump(res, 0); resp_json(fd, 200, out); free(out); j_free(res); free(b); return;
    }
    resp_json(fd, 404, "{\"error\":\"not found\"}");
}

static void serve_dashboard(int fd) {
    char * buf = NULL; size_t sz = 0;
    FILE * mem = open_memstream(&buf, &sz);
    if (!mem) { http_resp(fd, 500, "text/plain", "render failed"); return; }
    oumia_page_render(mem);
    fclose(mem);
    if (!buf) { http_resp(fd, 500, "text/plain", "render failed"); return; }
    char hdr[256];
    int n = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n",
        sz);
    send_all(fd, hdr, n);
    send_all(fd, buf, sz);
    free(buf);
}

static const char * ev_name(evtype t) {
    switch (t) {
        case EV_START: return "start"; case EV_THOUGHT: return "thought";
        case EV_TOOL: return "tool_call"; case EV_OBS: return "observation";
        case EV_ANSWER: return "answer"; case EV_ERROR: return "error";
        case EV_DONE: return "done"; default: return "unknown";
    }
}

static char * event_json(const event * e, int * dur) {
    jval * j = j_new_obj();
    j_obj_set(j, "type", j_new_str(ev_name(e->type)));
    j_obj_set(j, "step", j_new_num(e->step));
    if (e->message)  j_obj_set(j, "message", j_new_str(e->message));
    if (e->tool)     j_obj_set(j, "tool", j_new_str(e->tool));
    if (e->args)     j_obj_set(j, "args", j_new_str(e->args));
    if (e->observation) j_obj_set(j, "observation", j_new_str(e->observation));
    if (e->answer)   j_obj_set(j, "answer", j_new_str(e->answer));
    *dur = e->duration_ms;
    if (e->duration_ms) j_obj_set(j, "duration_ms", j_new_num(e->duration_ms));
    char * out = j_dump(j, 0);
    j_free(j); return out;
}

static void on_event(const event * e, void * ud) {
    int fd = *(int *) ud;
    int dur = 0;
    char * j = event_json(e, &dur);
    char line[16384];
    int n = snprintf(line, sizeof(line), "data: %s\n\n", j);
    send_all(fd, line, n);
    if (e->type == EV_TOOL) g_tool_calls++;
    free(j);
}

static char * read_body(int fd, size_t clen) {
    if (clen == 0 || clen > 16 * 1024 * 1024) return NULL;
    char * b = malloc(clen + 1);
    size_t off = 0;
    while (off < clen) {
        ssize_t k = recv(fd, b + off, clen - off, 0);
        if (k <= 0) break;
        off += k;
    }
    b[off] = 0;
    return b;
}

static void handle_chat(int fd, const char * body, int stream) {
    jval * req = j_parse(body);
    if (!req) { http_resp(fd, 400, "application/json", "{\"error\":\"invalid json\"}"); return; }
    const char * instruction = NULL;
    jval * msgs = j_get(req, "messages");
    if (msgs && msgs->type == J_ARR) {
        for (size_t i = 0; i < j_len(msgs); i++) {
            jval * m = j_at(msgs, i);
            const char * role = j_str(j_get(m, "role"));
            if (role && !strcmp(role, "user")) { instruction = j_str(j_get(m, "content")); break; }
        }
    }
    if (!instruction) instruction = j_str(j_get(req, "prompt"));
    if (!instruction || !*instruction) { http_resp(fd, 400, "application/json", "{\"error\":\"no user message\"}"); j_free(req); return; }
    char * instruction_owned = strdup(instruction);
    j_free(req);
    instruction = instruction_owned;

    if (stream) {
        char hdr[256];
        int hn = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n");
        send_all(fd, hdr, hn);
    }

    pthread_mutex_lock(&g_lock);
    g_req++;
    agent_set_event_cb(g_agent, stream ? on_event : NULL, &fd);
    jval * traj = NULL; int steps = 0, ms = 0;
    char * answer = agent_run(g_agent, instruction, &traj, &steps, &ms);
    g_total_ms += ms;
    pthread_mutex_unlock(&g_lock);

    if (stream) {
        j_free(traj);
        jval * chunk = j_new_obj();
        j_obj_set(chunk, "id", j_new_str("chatcmpl-agent"));
        j_obj_set(chunk, "object", j_new_str("chat.completion.chunk"));
        jval * msg = j_new_obj(); j_obj_set(msg, "content", j_new_str(answer));
        jval * delta = j_new_obj(); j_obj_set(delta, "delta", msg); j_obj_set(delta, "finish_reason", j_new_str("stop"));
        jval * choices = j_new_arr(); j_arr_push(choices, delta); j_obj_set(chunk, "choices", choices);
        char * cj = j_dump(chunk, 0); j_free(chunk);
        char line[32768]; int n = snprintf(line, sizeof(line), "data: %s\n\n", cj); send_all(fd, line, n);
        send_all(fd, "data: [DONE]\n\n", 14);
        free(cj);
    } else {
        jval * resp = j_new_obj();
        j_obj_set(resp, "id", j_new_str("chatcmpl-agent"));
        j_obj_set(resp, "object", j_new_str("chat.completion"));
        jval * msg = j_new_obj(); j_obj_set(msg, "role", j_new_str("assistant")); j_obj_set(msg, "content", j_new_str(answer));
        jval * choice = j_new_obj(); j_obj_set(choice, "index", j_new_num(0)); j_obj_set(choice, "message", msg); j_obj_set(choice, "finish_reason", j_new_str("stop"));
        jval * choices = j_new_arr(); j_arr_push(choices, choice); j_obj_set(resp, "choices", choices);
        jval * agentj = j_new_obj();
        j_obj_set(agentj, "steps", j_new_num(steps)); j_obj_set(agentj, "total_ms", j_new_num(ms)); j_obj_set(agentj, "success", j_new_bool(1));
        j_obj_set(agentj, "trajectory", traj ? traj : j_new_arr());
        j_obj_set(resp, "agent", agentj);
        char * out = j_dump(resp, 0);
        http_resp(fd, 200, "application/json", out);
        free(out); j_free(resp);
    }
    free(answer);
    free(instruction_owned);
}

static void handle_client(void * arg) {
    client * c = (client *) arg;
    int fd = c->fd; free(c);
    char req[65536];
    size_t n = recv(fd, req, sizeof(req) - 1, 0);
    if (n <= 0) { close(fd); return; }
    req[n] = 0;
    char method[16], path[2048];
    sscanf(req, "%15s %2047s", method, path);

    if (!strcmp(method, "GET") && !strcmp(path, "/health")) {
        char b[512]; snprintf(b, sizeof(b), "{\"status\":\"ok\",\"runtime\":\"pure-c\",\"tools\":%d,\"model\":\"%s\"}", g_reg.n, g_cfg.model_path);
        http_resp(fd, 200, "application/json", b);
    } else if (!strcmp(method, "GET") && !strcmp(path, "/v1/tools")) {
        jval * arr = j_new_arr();
        for (int i = 0; i < g_reg.n; i++) { jval * t = j_new_obj(); j_obj_set(t, "name", j_new_str(g_reg.items[i].name)); j_obj_set(t, "description", j_new_str(g_reg.items[i].desc)); j_arr_push(arr, t); }
        jval * o = j_new_obj(); j_obj_set(o, "object", j_new_str("list")); j_obj_set(o, "data", arr);
        char * b = j_dump(o, 0); http_resp(fd, 200, "application/json", b); free(b); j_free(o);
    } else if (!strcmp(method, "GET") && !strcmp(path, "/api/stats")) {
        char b[512]; snprintf(b, sizeof(b), "{\"requests\":%d,\"tool_calls\":%d,\"total_ms\":%d,\"runtime\":\"pure-c\"}", g_req, g_tool_calls, g_total_ms);
        http_resp(fd, 200, "application/json", b);
    } else if (!strcmp(method, "GET") && (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)) {
        serve_dashboard(fd);
    } else if (strncmp(path, "/v1/skills", 10) == 0) {
        char * body = NULL;
        if (!strcmp(method, "POST")) {
            char * q = strstr(req, "\r\n\r\n");
            if (q) {
                size_t blen = n - (size_t)(q + 4 - req);
                if (blen > 0) { body = malloc(blen + 1); memcpy(body, q + 4, blen); body[blen] = 0; }
            }
        }
        handle_skills(fd, method, path, body);
        free(body);
    } else if (!strcmp(method, "POST") && !strcmp(path, "/v1/chat/completions")) {
        char * q = strstr(req, "\r\n\r\n");
        char * body = NULL;
        if (q) {
            size_t blen = n - (size_t)(q + 4 - req);
            if (blen > 0) { body = malloc(blen + 1); memcpy(body, q + 4, blen); body[blen] = 0; }
        }
        if (!body) { http_resp(fd, 400, "application/json", "{\"error\":\"missing body\"}"); }
        else {
            int stream = strstr(body, "\"stream\"") && strstr(body, "true");
            handle_chat(fd, body, stream);
            free(body);
        }
    } else if (!strcmp(method, "GET") && !strcmp(path, "/api/events")) {
        char hdr[256];
        int hn = snprintf(hdr, sizeof(hdr), "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n");
        send_all(fd, hdr, hn);
        char hb[64]; int hn2 = snprintf(hb, sizeof(hb), "data: {\"type\":\"start\",\"message\":\"connected\"}\n\n");
        send_all(fd, hb, hn2);
    } else {
        http_resp(fd, 404, "application/json", "{\"error\":\"not found\"}");
    }
    close(fd);
}

int main(int argc, char ** argv) {
    const char * model = "/workspace/models/qwen2.5-1.5b-q4_k_m.gguf";
    int port = PORT, threads = 4;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-m") && i + 1 < argc) model = argv[++i];
        else if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) threads = atoi(argv[++i]);
    }
    reg_init(&g_reg);
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.model_path = model; g_cfg.n_ctx = 4096;
    g_cfg.n_threads = threads; g_cfg.n_threads_batch = threads;
    g_cfg.max_steps = 8; g_cfg.n_predict = 512; g_cfg.temperature = 0.2f;
    g_cfg.use_grammar = 1; g_cfg.verbose = 0;

    printf("[*] pure-C Agent API loading model: %s\n", model);
    g_agent = agent_new(&g_cfg, &g_reg);
    if (!g_agent) return 1;

    const char * skill_dir = getenv("DSH_SKILLS_DIR");
    if (!skill_dir) skill_dir = "./skills";
    skills_init(&g_skills, skill_dir);
    agent_set_skills(g_agent, &g_skills);
    printf("[*] skills: %d (from %s)\n", g_skills.n, skill_dir);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1; setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr; memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY; addr.sin_port = htons(port);
    if (bind(srv, (struct sockaddr *) &addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    listen(srv, BACKLOG);
    printf("[✓] pure-C Agent API listening on http://0.0.0.0:%d\n", port);
    printf("[*] tools: %d | dashboard: http://localhost:%d/\n", g_reg.n, port);

    while (1) {
        struct sockaddr_in cli; socklen_t cl = sizeof(cli);
        int fd = accept(srv, (struct sockaddr *) &cli, &cl);
        if (fd < 0) continue;
        client * c = malloc(sizeof(client)); c->fd = fd;
        handle_client(c);
    }
    close(srv);
    return 0;
}
