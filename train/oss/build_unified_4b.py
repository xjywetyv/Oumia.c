import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "codemax2"))
import build_codemax2 as B

DST = os.path.join(HERE, "unified-4b.jsonl")
SRC3B = os.path.join(HERE, "unified-sft.jsonl")
GSM = os.path.join(HERE, "math", "gsm8k-train.parquet")
MAGICODER = os.path.join(HERE, "magicoder-75k.jsonl")
SYSTEM = B.LOCK

HEAD = (
    "1. 分析用户输入：识别任务类型与已知条件。\n"
    "2. 明确用户要求：给出准确、可验证的结果。\n"
    "3. 固定工作目标：不臆造事实与不存在的接口，步骤可核对。\n"
    "4. 思考方案：先列关键条件与公式，再逐步计算或组织实现，最后复核。\n"
    "5. 开工\n"
)


def math_rows(n, seed):
    import pandas as pd
    df = pd.read_parquet(GSM)
    out = []
    idx = list(range(len(df)))
    random.Random(seed).shuffle(idx)
    for i in idx:
        r = df.iloc[i]
        q = r["question"].strip()
        a = r["answer"].strip()
        if len(q) > 260 or len(a) > 520 or "####" not in a:
            continue
        body, final = a.rsplit("####", 1)
        body = re.sub(r"<<[^>]*>>", "", body).strip()
        if not body or len(body) > 420:
            continue
        ans = HEAD + "题目：" + q + "\n解题思路与计算：\n" + body + "\n答案：" + final.strip()
        assert "```" not in ans and "**" not in ans
        out.append(("请解答这道数学题：" + q, ans))
        if len(out) >= n:
            break
    return out


REASON = [
    ("三个开关分别控制楼下的一盏灯，你只能上楼一次，如何确定每个开关对应的是灯？",
     HEAD + "已知条件：三个开关、一盏灯、只能上楼一次。\n推导：开关 A 打开 10 分钟后关掉，开关 B 打开，立刻上楼。\n灯亮着对应 B；灯不亮但灯泡是热的对应 A；灯不亮且灯泡是凉的对应 C。\n答案：用「亮、热、凉」三种状态区分三个开关。"),
    ("时钟 3:15 时，时针与分针的夹角是多少度？",
     HEAD + "已知条件：分针每分钟 6 度，时针每小时 30 度、每分钟 0.5 度。\n推导：3:15 时分针指向 15 分钟处即 90 度；时针在 3 点基础上走过 15 分钟，即 90 + 15 × 0.5 = 97.5 度。\n答案：夹角 = 97.5 − 90 = 7.5 度。"),
    ("五个人比赛，A 不是第一也不是最后，B 比 C 靠前，D 比 A 靠前但不是第一，E 最后。请排出名次。",
     HEAD + "已知条件：A 非 1 非 5；B 在 C 前；D 在 A 前、D 非 1；E 第 5。\n推导：D 非 1 且 A 非 1，B 在 C 前，第一名只能是 B；D 第 2、A 第 3、C 第 4。\n答案：B > D > A > C > E。"),
]

PERF = [
    ("两数之和用双重循环是 O(n²)，怎么优化？",
     HEAD + "原实现：双重循环枚举所有数对，时间 O(n²)、空间 O(1)。\n优化：用哈希表记录已遍历的值与下标，每步查询 target − x 是否出现过，一次遍历完成。\n复杂度对比：时间 O(n²) → O(n)，空间 O(1) → O(n)；n=10⁵ 时约快 10⁵ 倍量级。\n答案：空间换时间，哈希表一次遍历。"),
    ("Python 里循环拼接大量字符串为什么慢，怎么改？",
     HEAD + "原因：字符串不可变，+= 每次都分配新对象并整体拷贝，n 次拼接总代价 O(n²)。\n优化：先把片段放进列表，最后 ''.join(parts)，总代价 O(n)。\n补充：CPython 对 s += x 有偶发的就地优化，但不保证，跨实现不可依赖。\n答案：''.join 一次拼接，复杂度从 O(n²) 降到 O(n)。"),
    ("递归算斐波那契为什么慢，怎么优化？",
     HEAD + "原因：朴素递归重复计算同一子问题，时间复杂度 O(φⁿ) 约 O(1.618ⁿ)，n=40 就要上亿次调用。\n优化一：加备忘录缓存已算结果，时间 O(n)、空间 O(n)。\n优化二：两个变量滚动递推，时间 O(n)、空间 O(1)。\n答案：memoization 或滚动变量，把指数级降到线性。"),
    ("为什么 Q4_0 量化在 CPU 上反量化特别快？",
     HEAD + "原因：Q4_0 以 32 个权重为一块，每块只存一个 fp16 缩放系数加 32 个 4-bit 值，反量化就是「乘一个系数再展开字节」，纯线性运算、无 superblock 重排、无查表。\n对比：Q4_K 的 superblock 结构精度更高但反量化步骤更多；IQ 系列还要查码表。\n本项目实测：Q4_0 主体配 attention 保 Q4_K，比 Q3_K_M 快约 27% 且困惑度持平。\n答案：块结构简单 = 反量化线性 = CPU 友好。"),
]


def magicoder_rows(n, seed):
    quota = ["python", "cpp", "rust"]
    pools = {k: [] for k in quota}
    for line in open(MAGICODER, encoding="utf-8"):
        r = json.loads(line)
        lang = r.get("lang")
        if lang not in pools:
            continue
        sol = r.get("solution", "")
        blocks = re.findall(r"```[a-zA-Z0-9_+-]*\s*\n(.*?)```", sol, re.S)
        if not blocks:
            continue
        code = max(blocks, key=len).strip()
        if not (60 <= len(code) <= 500):
            continue
        prob = re.sub(r"\s+", " ", r.get("problem", "")).strip()
        cut = re.split(r" Example| For example| Constraints| Input", prob)[0].strip()
        if len(cut) < 40 or len(cut) > 200:
            continue
        pools[lang].append((cut, code))
    random.Random(seed).shuffle
    out = []
    for lang in quota:
        if pools[lang]:
            cut, code = pools[lang][0]
            ans = HEAD + "思路：" + cut + "\n完整代码：\n" + code
            assert "```" not in ans
            out.append(("请用 " + lang + " 实现：" + cut, ans))
        if len(out) >= n:
            break
    return out


def main():
    rows = []
    for line in open(SRC3B, encoding="utf-8"):
        r = json.loads(line)
        msgs = r["messages"]
        rows.append((msgs[1]["content"], msgs[2]["content"]))
    rows += math_rows(6, seed=101)
    rows += REASON
    rows += PERF
    rows += magicoder_rows(3, seed=7)
    out = []
    for q, a in rows:
        assert "```" not in a and "**" not in a
        out.append({"messages": [
            {"role": "system", "content": SYSTEM},
            {"role": "user", "content": q},
            {"role": "assistant", "content": a},
        ]})
    random.Random(31).shuffle(out)
    with open(DST, "w", encoding="utf-8") as f:
        for r in out:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("samples", len(out), "->", DST)
    for i, r in enumerate(out):
        a = r["messages"][2]["content"]
        cn = len([c for c in a if "\u4e00" <= c <= "\u9fff"])
        print(i, "est_tok", int(cn * 1.4 + (len(a) - cn) / 3.5), r["messages"][1]["content"][:40])


if __name__ == "__main__":
    main()
