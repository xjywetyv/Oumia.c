#include "agent.h"
#include "llama.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct llama_model            llama_model_t;
typedef struct llama_context          llama_context_t;
typedef struct llama_vocab            llama_vocab_t;
typedef struct llama_sampler          llama_sampler_t;
typedef struct llama_model_params     llama_model_params_t;
typedef struct llama_context_params   llama_context_params_t;
typedef struct llama_sampler_chain_params llama_sampler_chain_params_t;

struct agent {
    agent_cfg cfg;
    registry * reg;
    llama_model_t * model;
    llama_context_t * ctx;
    const llama_vocab_t * vocab;
    char * grammar;
    char * history;
    jval * steps;
    int n_gen_total;
    int n_prompt_total;
    llama_token * sys_tok;
    int n_sys;
    int sys_valid;
    skill_store * skills;
};

static int64_t now_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t) ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void emit(agent * a, evtype t, int step, const char * msg,
                 const char * tool, const char * args, const char * obs,
                 const char * ans, int dur) {
    if (!a->cfg.on_event) return;
    event e; memset(&e, 0, sizeof(e));
    e.type = t; e.step = step; e.duration_ms = dur;
    e.message  = msg  ? strdup(msg)  : NULL;
    e.tool     = tool ? strdup(tool) : NULL;
    e.args     = args ? strdup(args) : NULL;
    e.observation = obs ? strdup(obs) : NULL;
    e.answer   = ans  ? strdup(ans)  : NULL;
    a->cfg.on_event(&e, a->cfg.userdata);
    free(e.message); free(e.tool); free(e.args); free(e.observation); free(e.answer);
}

static char * build_grammar(const registry * r) {
    char enum_buf[2048] = {0};
    for (int i = 0; i < r->n; i++) {
        if (i) strcat(enum_buf, " | ");
        strcat(enum_buf, "\"\\\"");
        strcat(enum_buf, r->items[i].name);
        strcat(enum_buf, "\\\"\"");
    }
    if (!*enum_buf) strcat(enum_buf, "\"\\\"none\\\"\"");
    const char * tmpl =
        "root  ::= \"{\" qthought \":\" string (toolpart | answerpart) \"}\"\n"
        "qthought ::= \"\\\"thought\\\"\"\n"
        "toolpart ::= \",\" qargs \":\" object \",\" qtool \":\" (TOOL_ENUM)\n"
        "qtool ::= \"\\\"tool\\\"\"\n"
        "qargs ::= \"\\\"args\\\"\"\n"
        "answerpart ::= \",\" qanswer \":\" string\n"
        "qanswer ::= \"\\\"answer\\\"\"\n"
        "string ::= \"\\\"\" char* \"\\\"\"\n"
        "char ::= [^\"\\\\\\x7F\\x00-\\x1F] | [\\\\] ([\"\\\\bfnrt] | \"u\" [0-9a-fA-F] [0-9a-fA-F] [0-9a-fA-F] [0-9a-fA-F])\n"
        "object ::= \"{\" (pair (\",\" pair)*)? \"}\"\n"
        "pair ::= string \":\" value\n"
        "value ::= string | number | object | array | \"true\" | \"false\" | \"null\"\n"
        "array ::= \"[\" (value (\",\" value)*)? \"]\"\n"
        "number ::= \"-\"? [0-9]+ (\".\" [0-9]+)? ([eE] [+-]? [0-9]+)?\n";
    char * g = malloc(strlen(tmpl) + strlen(enum_buf) + 16);
    char * pos = strstr(tmpl, "TOOL_ENUM");
    size_t before = pos - tmpl;
    memcpy(g, tmpl, before);
    memcpy(g + before, enum_buf, strlen(enum_buf));
    strcpy(g + before + strlen(enum_buf), pos + strlen("TOOL_ENUM"));
    return g;
}

static char * build_system(agent * a) {
    char * desc = reg_describe(a->reg);
    size_t cap = 8192 + strlen(desc);
    char * ss = malloc(cap); ss[0] = 0;
    snprintf(ss, cap,
           "You are an AI agent. Execute tasks by CALLING TOOLS, never by guessing.\n"
           "If the task needs information you cannot know (files, system, computation, time), "
           "call a tool FIRST; answer only AFTER an observation gives you the facts.\n"
           "Reply with exactly ONE JSON object, no markdown, no extra text.\n\n"
           "Tools:\n%s\n"
           "Format (exact key order):\n"
           "- call: {\"thought\":\"<why>\",\"args\":{<params>},\"tool\":\"<name>\"}\n"
           "- done: {\"thought\":\"<why>\",\"answer\":\"<final answer>\"}\n"
           "Match tool to args:\n"
           "- command/list -> shell {\"command\":\"...\"}\n"
           "- arithmetic -> calculate {\"expression\":\"...\"}\n"
           "- open file -> read_file {\"path\":\"...\"}\n"
           "- save file -> write_file {\"path\":\"...\",\"content\":\"...\"}\n"
           "- time -> get_time {}\n\n"
           "Example:\n"
           "User: what time is it?\n"
           "Assistant: {\"thought\":\"Run date.\",\"args\":{\"command\":\"date\"},\"tool\":\"shell\"}\n"
           "Observation: Fri Dec 18 10:00:00 UTC 2026\n"
           "Assistant: {\"thought\":\"Got time.\",\"answer\":\"The time is Fri Dec 18 10:00:00 UTC 2026.\"}\n\n", desc);
    free(desc);
    if (a->skills) {
        char * cat = skills_catalog(a->skills);
        if (cat) {
            size_t need = strlen(ss) + strlen(cat) + 1;
            if (need > cap) { cap = need; ss = realloc(ss, cap); }
            strcat(ss, cat);
            free(cat);
        }
    }
    return ss;
}

static char * build_dynamic(const char * instruction, const char * history) {
    size_t cap = 2048 + strlen(instruction) * 2 + (history ? strlen(history) : 0);
    char * ss = malloc(cap);
    int n = snprintf(ss, cap, "TASK: %s\n\n", instruction);
    if (history && history[0]) snprintf(ss + n, cap - n, "HISTORY:\n%s\n", history);
    strcat(ss, "Now output the single next JSON object:");
    return ss;
}

static void tokenize_list(const llama_vocab_t * v, const char * text, llama_token ** toks, int * n) {
    int cap = 8192;
    *toks = malloc(cap * sizeof(llama_token));
    int k = llama_tokenize(v, text, (int32_t) strlen(text), *toks, cap, true, true);
    if (k < 0) { *toks = realloc(*toks, (-k) * sizeof(llama_token)); k = llama_tokenize(v, text, (int32_t) strlen(text), *toks, -k, true, true); }
    if (k < 0) k = 0;
    *n = k;
}

static int piece_to_str(const llama_vocab_t * v, llama_token t, char * out, size_t cap) {
    char buf[16];
    int n = llama_token_to_piece(v, t, buf, sizeof(buf), 0, false);
    if (n < 0) {
        char * tmp = malloc(-n);
        n = llama_token_to_piece(v, t, tmp, -n, 0, false);
        size_t k = (size_t) n < cap - 1 ? (size_t) n : cap - 1;
        memcpy(out, tmp, k); out[k] = 0; free(tmp); return (int) k;
    }
    size_t k = (size_t) n < cap - 1 ? (size_t) n : cap - 1;
    memcpy(out, buf, k); out[k] = 0; return (int) k;
}

static int is_complete(const char * s) {
    if (!s || s[0] != '{') return 0;
    jval * v = j_parse(s);
    if (!v) return 0;
    int ok = 0;
    if (j_has(v, "thought")) {
        if (j_has(v, "tool")) {
            const char * t = j_str(j_get(v, "tool"));
            jval * args = j_get(v, "args");
            ok = t && *t && args && args->type == J_OBJ;
        } else if (j_has(v, "answer")) {
            const char * ans = j_str(j_get(v, "answer"));
            ok = ans && strlen(ans) >= 2;
        }
    }
    j_free(v); return ok;
}

static int generate(agent * a, const char * dyn_prompt, char ** out, int * n_prompt, int * n_gen) {
    llama_token * dyn = NULL; int ndyn = 0;
    tokenize_list(a->vocab, dyn_prompt, &dyn, &ndyn);
    if (ndyn <= 0) { free(dyn); return 0; }

    llama_memory_t mem = llama_get_memory(a->ctx);
    int64_t td0 = now_ms();
    int bs = a->cfg.n_threads_batch > 0 ? a->cfg.n_threads_batch : 256;
    int first = !a->sys_valid;

    if (first) {
        llama_memory_clear(mem, true);
        int64_t ts = now_ms();
        for (int i = 0; i < a->n_sys; i += bs) {
            int len = a->n_sys - i < bs ? a->n_sys - i : bs;
            llama_batch b = llama_batch_get_one(a->sys_tok + i, (int32_t) len);
            if (llama_decode(a->ctx, b) != 0) { free(dyn); return 0; }
        }
        a->sys_valid = 1;
        if (getenv("AGENT_PROF")) fprintf(stderr, "[prof] decode system %d tokens (cached): %lld ms\n", a->n_sys, (long long)(now_ms()-ts));
    } else {
        llama_memory_seq_rm(mem, 0, a->n_sys, -1);
    }

    for (int i = 0; i < ndyn; i += bs) {
        int len = ndyn - i < bs ? ndyn - i : bs;
        llama_batch b = llama_batch_get_one(dyn + i, (int32_t) len);
        if (llama_decode(a->ctx, b) != 0) { free(dyn); return 0; }
    }
    free(dyn);
    *n_prompt = ndyn;
    if (getenv("AGENT_PROF")) fprintf(stderr, "[prof] decode dynamic %d tokens: %lld ms\n", ndyn, (long long)(now_ms()-td0));

    llama_sampler_chain_params_t sp = llama_sampler_chain_default_params();
    sp.no_perf = true;
    llama_sampler_t * smpl = llama_sampler_chain_init(sp);
    if (a->cfg.use_grammar)
        llama_sampler_chain_add(smpl, llama_sampler_init_grammar(a->vocab, a->grammar, "root"));
    llama_sampler_chain_add(smpl, llama_sampler_init_top_k(40));
    llama_sampler_chain_add(smpl, llama_sampler_init_top_p(0.9f, 1));
    if (a->cfg.temperature > 0.0f)
        llama_sampler_chain_add(smpl, llama_sampler_init_temp(a->cfg.temperature));
    llama_sampler_chain_add(smpl, llama_sampler_init_dist(1234 + a->n_gen_total));

    size_t cap = 4096, len = 0;
    char * buf = malloc(cap); buf[0] = 0;
    int gen = 0;
    for (int i = 0; i < a->cfg.n_predict; i++) {
        llama_token id = llama_sampler_sample(smpl, a->ctx, -1);
        gen++;
        if (llama_vocab_is_eog(a->vocab, id)) break;
        char piece[256];
        int k = piece_to_str(a->vocab, id, piece, sizeof(piece));
        if (len + k + 1 >= cap) { while (len + k + 1 >= cap) cap *= 2; buf = realloc(buf, cap); }
        memcpy(buf + len, piece, k); len += k; buf[len] = 0;
        if (is_complete(buf)) break;
        llama_batch b = llama_batch_get_one(&id, 1);
        if (llama_decode(a->ctx, b) != 0) break;
    }
    llama_sampler_free(smpl);
    if (getenv("AGENT_PROF")) fprintf(stderr, "[prof] generate %d tokens: %lld ms\n", gen, (long long)(now_ms()-td0-gen*0));
    *n_gen = gen;
    if (!is_complete(buf)) { free(buf); return 0; }
    *out = buf;
    return 1;
}

agent * agent_new(const agent_cfg * cfg, registry * reg) {
    agent * a = calloc(1, sizeof(agent));
    a->cfg = *cfg; a->reg = reg;
    llama_model_params_t mp = llama_model_default_params();
    mp.n_gpu_layers = 0;
    a->model = llama_model_load_from_file(cfg->model_path, mp);
    if (!a->model) { fprintf(stderr, "failed to load model: %s\n", cfg->model_path); free(a); return NULL; }
    a->vocab = llama_model_get_vocab(a->model);
    llama_context_params_t cp = llama_context_default_params();
    cp.n_ctx = cfg->n_ctx; cp.n_threads = cfg->n_threads;
    cp.n_threads_batch = cfg->n_threads_batch;
    cp.flash_attn_type = LLAMA_FLASH_ATTN_TYPE_ENABLED;
    a->ctx = llama_init_from_model(a->model, cp);
    if (!a->ctx) { fprintf(stderr, "failed to create context\n"); llama_model_free(a->model); free(a); return NULL; }
    a->grammar = build_grammar(reg);
    a->steps = j_new_arr();
    char * sys = build_system(a);
    tokenize_list(a->vocab, sys, &a->sys_tok, &a->n_sys);
    free(sys);
    return a;
}

void agent_set_skills(agent * a, skill_store * st) {
    if (!a) return;
    a->skills = st;
    tools_set_skills(st);
    a->sys_valid = 0;
    char * sys = build_system(a);
    free(a->sys_tok);
    tokenize_list(a->vocab, sys, &a->sys_tok, &a->n_sys);
    free(sys);
}

void agent_set_event_cb(agent * a, event_cb cb, void * userdata) {
    if (!a) return;
    a->cfg.on_event = cb;
    a->cfg.userdata = userdata;
}

void agent_free(agent * a) {
    if (!a) return;
    j_free(a->steps); free(a->grammar); free(a->history); free(a->sys_tok);
    if (a->ctx) llama_free(a->ctx);
    if (a->model) llama_model_free(a->model);
    free(a);
}

char * agent_run(agent * a, const char * instruction, jval ** trajectory_out, int * steps_out, int * ms_out) {
    free(a->history); a->history = strdup("");
    j_free(a->steps); a->steps = j_new_arr();
    int64_t t0 = now_ms();
    char * final = NULL;
    emit(a, EV_START, 0, instruction, NULL, NULL, NULL, NULL, 0);

    for (int step = 1; step <= a->cfg.max_steps; step++) {
        int64_t ts = now_ms();
        char * prompt = build_dynamic(instruction, a->history);
        char * raw = NULL; int np = 0, ng = 0;
        if (!generate(a, prompt, &raw, &np, &ng)) {
            final = strdup("ERROR: failed to produce a valid action");
            emit(a, EV_ERROR, step, final, NULL, NULL, NULL, NULL, 0);
            free(prompt); break;
        }
        free(prompt);
        a->n_prompt_total += np; a->n_gen_total += ng;
        jval * j = j_parse(raw);
        jval * rec = j_new_obj();
        j_obj_set(rec, "step", j_new_num(step));
        if (!j) { free(raw); j_free(rec); final = strdup("ERROR: malformed output"); emit(a, EV_ERROR, step, final, NULL, NULL, NULL, NULL, 0); break; }
        const char * thought = j_str(j_get(j, "thought"));
        if (thought) j_obj_set(rec, "thought", j_new_str(thought));
        emit(a, EV_THOUGHT, step, thought ? thought : "", NULL, NULL, NULL, NULL, 0);

        if (j_has(j, "answer")) {
            const char * ans = j_str(j_get(j, "answer"));
            final = strdup(ans ? ans : "");
            j_obj_set(rec, "answer", j_new_str(ans ? ans : ""));
            j_obj_set(rec, "is_answer", j_new_bool(1));
            j_obj_set(rec, "duration_ms", j_new_num((int)(now_ms() - ts)));
            j_arr_push(a->steps, rec);
            emit(a, EV_ANSWER, step, final, NULL, NULL, NULL, final, (int)(now_ms() - ts));
            j_free(j); free(raw); break;
        }

        const char * tool = j_str(j_get(j, "tool"));
        jval * argsj = j_get(j, "args");
        char * args = j_dump(argsj, 0);
        j_obj_set(rec, "tool", j_new_str(tool ? tool : ""));
        j_obj_set(rec, "args", j_new_str(args));
        emit(a, EV_TOOL, step, tool, tool, args, NULL, NULL, 0);

        tresult res = reg_call(a->reg, tool ? tool : "", args);
        j_obj_set(rec, "observation", j_new_str(res.out));
        j_obj_set(rec, "duration_ms", j_new_num((int)(now_ms() - ts)));
        j_arr_push(a->steps, rec);
        emit(a, EV_OBS, step, res.out, NULL, NULL, res.out, NULL, (int)(now_ms() - ts));

        char line[8192];
        int n = snprintf(line, sizeof(line), "step %d: thought=%s\n  action=%s(%s)\n  observation=%.600s\n",
                         step, thought ? thought : "", tool ? tool : "", args, res.out);
        char * h = malloc(strlen(a->history) + n + 2);
        strcpy(h, a->history); strcat(h, line); free(a->history); a->history = h;
        free(args); free(res.out); j_free(j); free(raw);
    }

    if (!final) {
        final = strdup("ERROR: reached max steps without an answer");
        emit(a, EV_ERROR, a->cfg.max_steps, final, NULL, NULL, NULL, NULL, 0);
    }
    int total_ms = (int)(now_ms() - t0);
    if (steps_out) *steps_out = (int) j_len(a->steps);
    if (ms_out) *ms_out = total_ms;
    int step_count = (int) j_len(a->steps);
    if (trajectory_out) {
        *trajectory_out = a->steps;
        a->steps = j_new_arr();
    }
    emit(a, EV_DONE, step_count, final, NULL, NULL, NULL, final, total_ms);
    return final;
}
