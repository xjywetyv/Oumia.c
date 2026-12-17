/*
 * Oumia RAG - 轻量 BM25 检索器（纯 C，零依赖，适配手机）
 * 用法: rag_search index.jsonl "查询文本" [topk]
 * 输出: 按相关度排序的知识块文本，供注入 prompt
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

#define MAX_LINE 65536
#define MAX_DOCS 4096
#define MAX_TOKENS 4096
#define K1 1.5f
#define B 0.75f

typedef struct {
    char id[512];
    char *text;
    /* 简化的词频：直接对 text 做子串匹配，避免 JSON 解析依赖 */
} Doc;

static Doc docs[MAX_DOCS];
static int ndocs = 0;
static double avgdl = 0;

/* 提取 JSON 字符串字段（简易实现，够用） */
static const char *json_str(const char *line, const char *key, char *out, size_t cap) {
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(line, pattern);
    if (!p) return NULL;
    p = strchr(p, ':');
    if (!p) return NULL;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') return NULL;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i < cap - 1) {
        if (*p == '\\' && p[1]) {
            p++;
            switch (*p) {
                case 'n': out[i++] = '\n'; break;
                case 't': out[i++] = '\t'; break;
                default:  out[i++] = *p; break;
            }
        } else {
            out[i++] = *p;
        }
        p++;
    }
    out[i] = '\0';
    return out;
}

/* 中文按 UTF-8 字节切词：用 2-gram 近似，英文按空格 */
static int tokenize(const char *s, char toks[][32], int maxt) {
    int n = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && n < maxt) {
        if (*p < 0x80) {
            if (isalnum(*p)) {
                int k = 0;
                while (*p && isalnum(*p) && k < 30) toks[n][k++] = tolower(*p++);
                toks[n][k] = '\0';
                if (k) n++;
            } else p++;
        } else {
            /* UTF-8 中文字符：取 3 字节为一个 token 近似 */
            int k = 0;
            while (*p && *p >= 0x80 && k < 3) toks[n][k++] = *p++;
            toks[n][k] = '\0';
            n++;
            /* 再加一个 2-gram 提升召回 */
            if (*p >= 0x80) {
                int k2 = 0;
                toks[n][k2++] = *(p-2);
                toks[n][k2++] = *(p-1);
                toks[n][k2++] = *p++;
                toks[n][k2] = '\0';
                n++;
            }
        }
    }
    return n;
}

static int count_term(const char *text, const char *tok) {
    int c = 0;
    const char *p = text;
    while ((p = strstr(p, tok)) != NULL) { c++; p += strlen(tok); }
    return c;
}

typedef struct { int idx; double score; } Result;

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "用法: rag_search <index.jsonl> <查询> [topk]\n");
        return 1;
    }
    const char *index_path = argv[1];
    const char *query = argv[2];
    int topk = argc > 3 ? atoi(argv[3]) : 3;

    FILE *fp = fopen(index_path, "r");
    if (!fp) { perror("打开索引失败"); return 1; }

    char line[MAX_LINE];
    double total_len = 0;
    while (fgets(line, sizeof(line), fp) && ndocs < MAX_DOCS) {
        char id[512] = {0}, text[MAX_LINE] = {0};
        if (strstr(line, "\"_meta\"")) continue;
        if (!json_str(line, "id", id, sizeof(id))) continue;
        if (!json_str(line, "text", text, sizeof(text))) continue;
        snprintf(docs[ndocs].id, sizeof(docs[ndocs].id), "%s", id);
        docs[ndocs].text = strdup(text);
        total_len += strlen(text) / 3.0;
        ndocs++;
    }
    fclose(fp);
    avgdl = total_len / (ndocs ? ndocs : 1);

    char qtoks[MAX_TOKENS][32];
    int nq = tokenize(query, qtoks, MAX_TOKENS);

    Result *res = calloc(ndocs, sizeof(Result));
    for (int d = 0; d < ndocs; d++) {
        double score = 0;
        double dl = strlen(docs[d].text) / 3.0;
        for (int i = 0; i < nq; i++) {
            int tf = count_term(docs[d].text, qtoks[i]);
            if (!tf) continue;
            /* 简化 IDF：用文档频率估算 */
            int df = 0;
            for (int j = 0; j < ndocs; j++)
                if (count_term(docs[j].text, qtoks[i])) df++;
            double idf = log(1.0 + (ndocs - df + 0.5) / (df + 0.5));
            double denom = tf + K1 * (1 - B + B * dl / avgdl);
            score += idf * (tf * (K1 + 1)) / denom;
        }
        res[d].idx = d;
        res[d].score = score;
    }

    /* 按分数降序排序（简单冒泡，文档数少够用） */
    for (int i = 0; i < ndocs; i++)
        for (int j = i + 1; j < ndocs; j++)
            if (res[j].score > res[i].score) {
                Result t = res[i]; res[i] = res[j]; res[j] = t;
            }

    int shown = 0;
    for (int i = 0; i < ndocs && shown < topk; i++) {
        if (res[i].score <= 0) break;
        printf("%s\n\n", docs[res[i].idx].text);
        shown++;
    }

    for (int i = 0; i < ndocs; i++) free(docs[i].text);
    free(res);
    return 0;
}
