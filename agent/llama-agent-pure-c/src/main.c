#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(const char * p) {
    printf("Usage:\n"
           "  %s -m <model.gguf> [options] \"instruction\"\n"
           "  %s -m <model.gguf> [options] -i\n\n"
           "Options:\n"
           "  -m, --model PATH     GGUF model (required)\n"
           "  -t, --threads N      generation threads (default 4)\n"
           "  -c, --ctx N          context size (default 4096)\n"
           "  --max-steps N        max tool steps (default 8)\n"
           "  --temp F             temperature (default 0.2)\n"
           "  --no-grammar         disable GBNF grammar\n"
           "  -q, --quiet          quiet mode\n"
           "  -i, --interactive    interactive mode\n"
           "  -h, --help           help\n\n"
           "Pure C build | SIMD-accelerated JSON scanner | zero C++ deps\n", p, p);
}

static void on_event(const event * e, void * ud) {
    (void) ud;
    switch (e->type) {
        case EV_START:   printf("\033[36m任务: \033[0m%s\n", e->message ? e->message : ""); break;
        case EV_THOUGHT: printf("\033[33m💭 思考: \033[0m%s\n", e->message ? e->message : ""); break;
        case EV_TOOL:    printf("\033[34m🔧 调用: \033[0m%s(%s)\n", e->tool ? e->tool : "", e->args ? e->args : ""); break;
        case EV_OBS:     printf("\033[36m📋 结果: \033[0m%.600s\n", e->observation ? e->observation : ""); break;
        case EV_ANSWER:  printf("\033[32m✅ 答案: \033[0m%s\n", e->answer ? e->answer : ""); break;
        case EV_ERROR:   printf("\033[31m✗ %s\033[0m\n", e->message ? e->message : ""); break;
        default: break;
    }
}

int main(int argc, char ** argv) {
    agent_cfg cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.n_ctx = 4096; cfg.n_threads = 4; cfg.n_threads_batch = 4;
    cfg.max_steps = 8; cfg.n_predict = 512; cfg.temperature = 0.2f;
    cfg.use_grammar = 1; cfg.verbose = 1; cfg.on_event = on_event;
    const char * instruction = NULL; int interactive = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-m") || !strcmp(argv[i], "--model")) { if (++i < argc) cfg.model_path = argv[i]; }
        else if (!strcmp(argv[i], "-t") || !strcmp(argv[i], "--threads")) { if (++i < argc) cfg.n_threads = cfg.n_threads_batch = atoi(argv[i]); }
        else if (!strcmp(argv[i], "-c") || !strcmp(argv[i], "--ctx")) { if (++i < argc) cfg.n_ctx = atoi(argv[i]); }
        else if (!strcmp(argv[i], "--max-steps")) { if (++i < argc) cfg.max_steps = atoi(argv[i]); }
        else if (!strcmp(argv[i], "--temp")) { if (++i < argc) cfg.temperature = (float) atof(argv[i]); }
        else if (!strcmp(argv[i], "--no-grammar")) cfg.use_grammar = 0;
        else if (!strcmp(argv[i], "-q") || !strcmp(argv[i], "--quiet")) { cfg.verbose = 0; cfg.on_event = NULL; }
        else if (!strcmp(argv[i], "-i") || !strcmp(argv[i], "--interactive")) interactive = 1;
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) { usage(argv[0]); return 0; }
        else if (argv[i][0] != '-' && !instruction) instruction = argv[i];
    }

    if (!cfg.model_path) { fprintf(stderr, "error: missing -m <model>\n"); usage(argv[0]); return 1; }
    if (!interactive && !instruction) { fprintf(stderr, "error: missing instruction\n"); usage(argv[0]); return 1; }

    registry reg; reg_init(&reg);
    skill_store skills;
    const char * skill_dir = getenv("DSH_SKILLS_DIR");
    skills_init(&skills, skill_dir ? skill_dir : "./skills");
    agent * a = agent_new(&cfg, &reg);
    agent_set_skills(a, &skills);
    if (!a) return 1;

    if (interactive) {
        printf("\033[36mAgent 交互模式 (输入 exit 退出)\033[0m\n");
        char line[8192];
        while (1) {
            printf("\033[1m> \033[0m"); fflush(stdout);
            if (!fgets(line, sizeof(line), stdin)) break;
            size_t l = strlen(line); if (l && line[l-1] == '\n') line[l-1] = 0;
            if (!strcmp(line, "exit") || !strcmp(line, "quit")) break;
            if (!*line) continue;
            char * ans = agent_run(a, line, NULL, NULL, NULL);
            free(ans);
        }
    } else {
        char * ans = agent_run(a, instruction, NULL, NULL, NULL);
        free(ans);
    }
    agent_free(a);
    skills_free(&skills);
    return 0;
}
