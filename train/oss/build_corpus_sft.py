import ast
import json
import os
import random
import re
import sys

import pandas as pd

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "codemax2"))
import build_codemax2 as B

CORPUS = os.path.join(HERE, "corpus")
BASE = os.path.join(HERE, "unified-4b.jsonl")
DST = os.path.join(HERE, "corpus-4b.jsonl")
SYSTEM = B.LOCK

HEAD = (
    "1. 分析用户输入：识别任务类型与已知条件。\n"
    "2. 明确用户要求：给出准确、可验证的结果。\n"
    "3. 固定工作目标：不臆造事实与不存在的接口，步骤可核对。\n"
    "4. 思考方案：先列关键条件与公式，再逐步计算或组织实现，最后复核。\n"
    "5. 开工\n"
)


def clean(text):
    text = re.sub(r"```[a-zA-Z0-9_+-]*\s*\n", "", text)
    text = text.replace("```", "")
    text = text.replace("**", "")
    text = re.sub(r"\n{3,}", "\n\n", text)
    return text.strip()


def est_tok(s):
    cn = len([c for c in s if "\u4e00" <= c <= "\u9fff"])
    return int(cn * 1.4 + (len(s) - cn) / 3.5)


def ok_answer(a, limit=1200):
    if "```" in a or "**" in a or len(a) > limit or len(a) < 80:
        return False
    return est_tok(a) < 950


def effibench_rows(n):
    df = pd.read_parquet(os.path.join(CORPUS, "effibench-00.parquet"),
                         columns=["title", "description", "solutions", "time_limit_nanos"])
    out = []
    for _, r in df.iterrows():
        desc = re.sub(r"\s+", " ", clean(str(r["description"]))).strip()
        if len(desc) < 100:
            continue
        brief = desc[:190].rsplit(" ", 1)[0] + "..."
        sols = r["solutions"]
        best = None
        for lang in ("cpp", "python3"):
            if lang not in sols:
                continue
            s = sols[lang]
            code = clean(str(s.get("code", "")))
            rt = s.get("runtime")
            if not (120 <= len(code) <= 700):
                continue
            if lang == "python3":
                try:
                    ast.parse(code)
                except SyntaxError:
                    continue
            if best is None or (rt is not None and (best[2] is None or rt < best[2])):
                best = (lang, code, rt)
        if best is None:
            continue
        lang, code, rt = best
        label = "C++" if lang == "cpp" else "Python"
        perf = ("\n性能指标：人类专家最优解实测运行 " + str(rt) + " ns，题目时限 "
                + str(int(r["time_limit_nanos"] / 1e6)) + " ms。" if rt is not None else "")
        ans = (HEAD + "题意摘要：" + brief + "\n高效实现（" + label + "）：\n"
               + code + perf + "\n要点：采用直接数据结构与一次遍历，避免冗余分配与高阶常数。")
        if ok_answer(ans, 1300):
            q = "性能优化题：" + str(r["title"]) + " — " + brief[:120]
            out.append((q, ans))
    random.Random(11).shuffle(out)
    return out[:n]


def systems_rows(n):
    df = pd.read_parquet(os.path.join(CORPUS, "code-py-rust-cpp-50k.parquet"))
    pools = {"cpp": [], "rust": [], "python": []}
    for _, r in df.iterrows():
        lang = str(r["lang"])
        if lang not in pools:
            continue
        resp = str(r["response"])
        blocks = re.findall(r"```([a-zA-Z0-9_+-]*)\s*\n(.*?)```", resp, re.S)
        if not blocks:
            continue
        tag, code = max(blocks, key=lambda x: len(x[1]))
        alias = {"c++": "cpp", "cpp": "cpp", "rust": "rust", "python": "python", "py": "python"}
        if alias.get(tag.lower()) != lang:
            continue
        code = code.strip()
        if not (120 <= len(code) <= 640):
            continue
        if lang == "python":
            try:
                ast.parse(code)
            except SyntaxError:
                continue
        else:
            if code.count("{") != code.count("}") or code.count("(") != code.count(")"):
                continue
        q = re.sub(r"\s+", " ", str(r["instruction"])).strip()
        if not (45 <= len(q) <= 220):
            continue
        pools[lang].append((q, code))
    out = []
    for lang in ("cpp", "rust", "python"):
        random.Random(23).shuffle(pools[lang])
        quota = 4 if lang != "python" else 2
        for q, code in pools[lang][:quota]:
            label = {"cpp": "C++", "rust": "Rust", "python": "Python"}[lang]
            ans = HEAD + "思路：按题意给出可编译、边界清晰的实现，先声明所有依赖与状态，再写核心逻辑。\n" \
                  "完整代码（" + label + "）：\n" + code + "\n要点：检查空输入与边界条件，资源在函数结束时正确释放。"
            if ok_answer(ans):
                out.append((q, ans))
    return out[:n]


def ling_rows(n):
    df = pd.read_parquet(os.path.join(CORPUS, "ling-coder-00.parquet"),
                         columns=["messages", "tags", "languages"])
    out = []
    for _, r in df.iterrows():
        tags = {t.get("tag", "") for t in r["tags"]}
        if not ({"step-by-step execution", "code-execution", "algorithm-design", "dynamic programming"} & tags):
            continue
        msgs = r["messages"]
        if len(msgs) != 2:
            continue
        q = clean(str(msgs[0]["content"]))
        a = clean(str(msgs[1]["content"]))
        if not (60 <= len(q) <= 260) or not (180 <= len(a) <= 950):
            continue
        if any(x in q + a for x in ("\\(", "I don't have fingers", "return full script")):
            continue
        # 取明确的代码执行推理：要求预测输出或逐步追踪
        if not re.search(r"output|result|step|trace|execute|return|预测|输出", q, re.I):
            continue
        ans = HEAD + "问题：" + q + "\n逐步推理与结论：\n" + a
        if ok_answer(ans, 1000):
            out.append(("代码执行推理：" + q, ans))
        if len(out) >= n * 4:
            break
    random.Random(37).shuffle(out)
    return out[:n]


def math_rows(n):
    d = json.load(open(os.path.join(CORPUS, "MetaMathQA-40K.json"), encoding="utf-8"))
    out = []
    random.Random(41).shuffle(d)
    for r in d:
        q = clean(str(r["query"]))
        a = clean(str(r["response"]))
        if not (50 <= len(q) <= 260) or not (160 <= len(a) <= 780):
            continue
        if "The answer is:" not in a:
            continue
        a = re.sub(r"\n+", "\n", a)
        ans = HEAD + "题目：" + q + "\n分步推导：\n" + a
        if ok_answer(ans, 1150):
            out.append(("请解答这道数学题：" + q, ans))
        if len(out) >= n:
            break
    return out


def main():
    picked = []
    picked += effibench_rows(5)
    picked += systems_rows(10)
    picked += ling_rows(5)
    picked += math_rows(8)
    seen = set()
    for line in open(BASE, encoding="utf-8"):
        seen.add(json.loads(line)["messages"][1]["content"].strip())
    out = []
    for q, a in picked:
        assert "```" not in a and "**" not in a
        if q.strip() in seen or est_tok(q) + est_tok(a) + est_tok(SYSTEM) > 1420:
            continue
        seen.add(q.strip())
        out.append({"messages": [
            {"role": "system", "content": SYSTEM},
            {"role": "user", "content": q},
            {"role": "assistant", "content": a},
        ]})
    random.Random(53).shuffle(out)
    with open(DST, "w", encoding="utf-8") as f:
        for r in out:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("corpus samples", len(out), "->", DST)
    for i, r in enumerate(out):
        a = r["messages"][2]["content"]
        q = r["messages"][1]["content"]
        print(i, "est_tok", est_tok(q) + est_tok(a) + est_tok(SYSTEM), q[:55])


if __name__ == "__main__":
    main()
