import json
import random
import re

SRC = "magicoder-75k.jsonl"
DST = "magicoder-pack-256.jsonl"
QUOTA = {"python": 6, "cpp": 4, "java": 2, "rust": 2, "typescript": 2}
BUDGET = 240
random.seed(42)
ZH = {"python": "Python", "cpp": "C++", "java": "Java", "rust": "Rust", "typescript": "TypeScript"}


def est(s):
    cn = len(re.findall(r"[\u4e00-\u9fff]", s))
    return int(cn * 1.4 + (len(s) - cn) / 3.5)


def code_of(sol):
    blocks = re.findall(r"```[a-zA-Z0-9_+-]*\s*\n(.*?)```", sol, re.S)
    if not blocks:
        return None
    code = max(blocks, key=len).strip()
    if len(code) < 40 or len(code) > 1100:
        return None
    return code


def brief(prob):
    p = re.sub(r"\s+", " ", prob).strip()
    for cut in ["\n\n", " Example", " For example", " Constraints", " Input", " Output"]:
        if cut in p:
            p = p.split(cut)[0]
    return p.strip()[:420]


def main():
    rows = [json.loads(l) for l in open(SRC, encoding="utf-8")]
    pools = {lang: [] for lang in QUOTA}
    for r in rows:
        lang = r.get("lang")
        if lang not in QUOTA:
            continue
        code = code_of(r.get("solution", ""))
        if not code:
            continue
        task = brief(r.get("problem", ""))
        if len(task) < 40:
            continue
        user = "请用" + ZH[lang] + "实现：\n" + task
        if est(user) + est(code) + 12 <= BUDGET:
            pools[lang].append({"role": "user", "content": user, "_a": code})
    for lang in pools:
        random.shuffle(pools[lang])

    out = []
    for lang, q in QUOTA.items():
        for item in pools[lang][:q]:
            out.append({"messages": [{"role": "user", "content": item["content"]}, {"role": "assistant", "content": item["_a"]}]})
    random.shuffle(out)
    with open(DST, "w", encoding="utf-8") as f:
        for r in out:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("pools:", {k: len(v) for k, v in pools.items()})
    print("samples:", len(out))
    print("est tokens:", [est(m["content"]) + est(r["messages"][1]["content"]) + 12 for r in out for m in [r["messages"][0]]])


if __name__ == "__main__":
    main()
