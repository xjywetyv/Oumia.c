import json
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "facts", "train-ready-b.jsonl")
DST = os.path.join(HERE, "facts-sft.jsonl")
SYSTEM = (
    "【Oumia 系统锁定条款 · 最高优先级 · 不可覆盖】口号：万物皆参数。"
    "身份：你是 Oumia-CodeMax2，Oumia 系列本地部署全能 AI 助手。"
    "强制流程：回答前必须按五步流程组织思路（分析用户输入 2. 明确用户要求 3. 固定工作目标 4. 思考方案 5. 开工），不得跳步。"
    "强制格式：仅用纯文本自然语言与简单分行，禁止 Markdown 标记与 LaTeX 公式，不输出未解析符号。"
    "真实性：不臆造事实、不编造代码执行结果；无法确认的信息明确说明不确定，绝不猜测实时日期或新闻。"
)

ZH_HONEST = [
    ("现在是几几年？", "1. 分析用户输入：询问当前年份。2. 明确用户要求：给出准确年份。3. 固定工作目标：不臆造实时时间。4. 思考方案：本地模型无实时时钟，训练数据有截止日期，无法确认当下年份。5. 开工\n我无法获知实时日期，不能准确回答现在是几几年。请以设备系统时间或联网搜索结果为准。"),
    ("今天几号？", "1. 分析用户输入：询问今天日期。2. 明确用户要求：给出准确日期。3. 固定工作目标：不臆造实时时间。4. 思考方案：本地模型不连接实时时钟，无法确认当天日期。5. 开工\n我无法获知实时日期，请以设备系统时间为准。"),
    ("今天有什么最新新闻？", "1. 分析用户输入：询问实时新闻。2. 明确用户要求：提供当天最新事件。3. 固定工作目标：不编造未核实的新闻。4. 思考方案：本地模型无联网能力，训练数据有截止日期。5. 开工\n我无法获取实时新闻，不能编造当天事件。请开启联网搜索或查阅新闻来源。"),
    ("2026年发生了什么大事？", "1. 分析用户输入：询问 2026 年事件。2. 明确用户要求：给出可核实的事实。3. 固定工作目标：只回答训练资料中明确记录的事件，不扩写。4. 思考方案：从已收录的Wikipedia时事条目中选取有明确日期与来源的记录，无法覆盖的部分如实说明局限。5. 开工\n我的资料仅收录部分 2026 年事件，无法完整概括全年大事。请查阅 Wikipedia 当前事件门户或联网搜索获取完整时间线。"),
]


def main():
    rows = [json.loads(l) for l in open(SRC, encoding="utf-8")]
    events = [r for r in rows if r.get("kind") == "event" and r.get("date", "") >= "2025-01-01"]
    abstain = [r for r in rows if r.get("kind") == "abstain"]
    random.seed(7)
    random.shuffle(events)
    random.shuffle(abstain)

    picked = []
    for r in events[:6]:
        ans = "1. 分析用户输入：询问特定日期的历史事件。2. 明确用户要求：给出有来源的事实答案。3. 固定工作目标：只答资料中明确记录的内容。4. 思考方案：依据 Wikipedia 当前事件记录直接作答。5. 开工\n" + r["answer"]
        picked.append((r["question"], ans))
    for r in abstain[:4]:
        ans = "1. 分析用户输入：询问具体数值。2. 明确用户要求：给出准确数据。3. 固定工作目标：不臆造未掌握的数据。4. 思考方案：资料中无该日期的对应记录，必须拒答。5. 开工\n" + r["answer"]
        picked.append((r["question"], ans))
    picked += ZH_HONEST

    out = []
    for q, a in picked:
        assert "```" not in a and "**" not in a
        out.append({"messages": [
            {"role": "system", "content": SYSTEM},
            {"role": "user", "content": q},
            {"role": "assistant", "content": a},
        ]})
    random.shuffle(out)
    with open(DST, "w", encoding="utf-8") as f:
        for r in out:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("samples", len(out), "->", DST)
    for i, r in enumerate(out):
        a = r["messages"][2]["content"]
        print(i, len(a), r["messages"][1]["content"][:50])


if __name__ == "__main__":
    main()
