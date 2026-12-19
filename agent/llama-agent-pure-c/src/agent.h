#ifndef AC_AGENT_H
#define AC_AGENT_H

#include "json.h"
#include "tools.h"
#include "skills.h"

typedef enum { EV_START, EV_THOUGHT, EV_TOOL, EV_OBS, EV_ANSWER, EV_ERROR, EV_DONE } evtype;

typedef struct {
    evtype type;
    int step;
    char * message;
    char * tool;
    char * args;
    char * observation;
    char * answer;
    int duration_ms;
} event;

typedef void (*event_cb)(const event * e, void * userdata);

typedef struct {
    const char * model_path;
    int n_ctx;
    int n_threads;
    int n_threads_batch;
    int max_steps;
    int n_predict;
    float temperature;
    int use_grammar;
    int verbose;
    event_cb on_event;
    void * userdata;
} agent_cfg;

typedef struct agent agent;

agent * agent_new(const agent_cfg * cfg, registry * reg);
void    agent_free(agent * a);
void    agent_set_skills(agent * a, skill_store * st);
void    agent_set_event_cb(agent * a, event_cb cb, void * userdata);
char *  agent_run(agent * a, const char * instruction, jval ** trajectory_out, int * steps_out, int * ms_out);

#endif
