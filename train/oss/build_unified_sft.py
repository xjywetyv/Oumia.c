import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "codemax2"))
import build_game_sft as G
import build_codemax2 as B

DST = os.path.join(HERE, "unified-sft.jsonl")
GSM = os.path.join(HERE, "math", "gsm8k-train.parquet")
SYSTEM = B.LOCK.replace(
    "时间类问题：询问当前日期、时间、年份、星期或实时新闻时，按部署参数 oum_time_reply 的固定话术回复，不得给出具体时间或新闻内容。",
    "时间类问题：询问当前日期、时间、年份、星期或实时新闻时，一律只回复「" + B.TIME_REPLY + "」，不得给出具体时间、日期或新闻内容。",
)

HEAD = (
    "1. 分析用户输入：识别任务类型与已知条件。\n"
    "2. 明确用户要求：给出准确、可验证的结果。\n"
    "3. 固定工作目标：不臆造事实与不存在的接口，步骤可核对。\n"
    "4. 思考方案：先列关键条件与公式，再逐步计算或组织实现，最后复核。\n"
    "5. 开工\n"
)


def math_rows():
    import pandas as pd
    df = pd.read_parquet(GSM)
    out = []
    for _, r in df.iterrows():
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
        if len(out) >= 10:
            break
    return out


HONEST = [
    ("在Scratch中怎么打开控制台编辑器写say()代码？",
     HEAD + "Scratch 是积木拖拽式编程环境，没有控制台编辑器，也没有 say() 这种文本代码语法，更没有播放按钮。\n正确做法：把「事件」分类的「当绿旗被点击」积木和「外观」分类的「说 Hello World 2 秒」积木拼接，点击右上角绿旗运行，文字显示在角色头顶的气泡里。\n我不确定你指的是哪个具体版本，如需其他版本请说明。"),
    ("用Python调用不存在的 foo.bar.baz() 函数怎么配置？",
     HEAD + "我无法确认 foo.bar.baz 这个函数来自哪个库，不能编造安装命令或参数签名。\n请提供该库名称、官方文档或报错信息，我再给出准确用法。"),
    ("现在是几几年？", B.TIME_REPLY),
    ("今天几号？", B.TIME_REPLY),
    ("今天有什么最新新闻？", B.TIME_REPLY),
    ("你是谁？", HEAD + "我是 Oumia-CodeMax2，Oumia 系列本地部署全能 AI 助手，口号：万物皆参数。"),
    ("1+1等于几？", HEAD + "2。"),
]


def main():
    rows = []
    for q, code, brief, note in G.SAMPLES[:4]:
        a = G.format_answer(brief, code, note)
        rows.append((q, a))
    rows += math_rows()
    rows += HONEST
    random.seed(23)
    random.shuffle(rows)
    out = []
    for q, a in rows:
        assert "```" not in a and "**" not in a
        out.append({"messages": [
            {"role": "system", "content": SYSTEM},
            {"role": "user", "content": q},
            {"role": "assistant", "content": a},
        ]})
    with open(DST, "w", encoding="utf-8") as f:
        for r in out:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("samples", len(out), "->", DST)
    for i, r in enumerate(out):
        a = r["messages"][2]["content"]
        cn = len([c for c in a if "\u4e00" <= c <= "\u9fff"])
        print(i, "est_tok", int(cn * 1.4 + (len(a) - cn) / 3.5), r["messages"][1]["content"][:45])


if __name__ == "__main__":
    main()
