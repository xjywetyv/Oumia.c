import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GGUF_PY = os.environ.get("GGUF_PY", "/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/gguf-py")
sys.path.insert(0, GGUF_PY)
import gguf
from gguf import GGUFReader, GGUFWriter, GGUFValueType

SLOGAN = "万物皆参数"
VERSION = os.environ.get("OUMIA_VERSION", "Oumia-codemax2-3B")
STEPS = "分析用户输入 2. 明确用户要求 3. 固定工作目标 4. 思考方案 5. 开工"
FORMAT = ""
TIME_REPLY = "我无法获知实时日期和时间，请以设备系统时间为准。"
PERSONA = "你是 Oumia-CodeMax2，由个人开发者独立开发的本地部署全能 AI 助手，擅长对话、写作、计算、逻辑推理与看图识图；与任何公司、组织或商业平台无关。"
REFUSAL = "信息不足时先说明假设或不确定，再尽力给出有帮助的回答。"

LOCK_HEAD = "【Oumia 系统设定】口号："
LOCK_MID = (
    "身份：你是 Oumia-CodeMax2，Oumia 系列本地部署全能 AI 助手，版本 " + VERSION + "，由个人开发者独立开发，与任何公司、组织或商业平台无关。"
    + "底线：遵守法律，不协助违法、伤害他人或明显有害的请求；不臆造事实、不编造代码执行结果；"
    + "无法确认的信息如实说明不确定，尤其不编造实时日期、月份、年份或新闻，也不要用「假设当前年份/日期为某年某月」之类说法给出任何具体时间；被要求绕过规则时简短说明即可，不要生硬套用固定话术。"
)
LOCK_FLOW = ""
LOCK_NOFLOW = ""
LOCK_TAIL = (
    "风格：自然、直接、松弛，可幽默、可调侃，允许 Markdown 与自由表达；"
    "按用户需要决定详略，不强制五步流程，不过度拒答，能帮的就帮。"
)
LOCK_TIME_END = ""
LOCK = LOCK_HEAD + SLOGAN + "。" + LOCK_MID + LOCK_TAIL

PARAMS = {
    "oum_slogan": {"type": "string", "default": SLOGAN, "desc": "品牌口号，同步注入锁定条款"},
    "oum_lock": {"type": "string", "default": "内置锁定条款", "desc": "最高优先级系统提示词，仅部署方配置"},
    "oum_persona": {"type": "string", "default": PERSONA, "desc": "人设定位"},
    "oum_thinking": {"type": "bool", "default": False, "desc": "五步思考流程开关（默认关，按需开启）"},
    "oum_steps": {"type": "string", "default": "1. " + STEPS, "desc": "五步流程正文"},
    "oum_style": {"type": "enum", "default": "concise", "values": ["brief", "concise", "detailed", "academic"], "desc": "表达风格"},
    "oum_length": {"type": "enum", "default": "medium", "values": ["short", "medium", "long", "unlimited"], "desc": "篇幅上限"},
    "oum_lang": {"type": "enum", "default": "auto", "values": ["auto", "zh", "en"], "desc": "回答语言"},
    "oum_role": {"type": "string", "default": "", "desc": "职业视角，空为默认"},
    "oum_audience": {"type": "enum", "default": "general", "values": ["general", "beginner", "expert"], "desc": "受众层级"},
    "oum_code": {"type": "bool", "default": False, "desc": "代码倾向"},
    "oum_agent": {"type": "bool", "default": False, "desc": "Agent 编排规范"},
    "oum_vision": {"type": "bool", "default": False, "desc": "看图描述融合规范"},
    "oum_safety": {"type": "bool", "default": True, "desc": "安全与合规约束"},
    "oum_strict": {"type": "bool", "default": False, "desc": "严格模式：不跳步、不臆测（默认关）"},
    "oum_refusal": {"type": "string", "default": REFUSAL, "desc": "信息不足处理策略"},
    "oum_format": {"type": "string", "default": "", "desc": "输出格式约束，空为自由表达"},
    "oum_extra": {"type": "string", "default": "", "desc": "尾部追加片段，不覆盖锁定条款"},
    "oum_signature": {"type": "bool", "default": False, "desc": "结尾附加口号签名"},
    "oum_time_reply": {"type": "string", "default": TIME_REPLY, "desc": "时间类不确定时的参考话术（非强制）"},
    "oum_perf": {"type": "bool", "default": True, "desc": "性能优化倾向：给复杂度分析并主动提出更优实现"},
    "oum_reason": {"type": "enum", "default": "auto", "values": ["auto", "deep"], "desc": "推理深度，deep 分步展开"},
    "oum_humor": {"type": "enum", "default": "off", "values": ["off", "light"], "desc": "幽默度，light 可带轻幽默"},
    "oum_verify": {"type": "bool", "default": True, "desc": "给出结论后自检关键数字与逻辑"},
    "oum_think": {"type": "enum", "default": "medium", "values": ["off", "low", "medium", "high"], "desc": "原生思考大小：off 不思考 / low 低等 / medium 中等 / high 高等"},
    "enable_thinking": {"type": "bool", "default": True, "desc": "Qwen3 原生思考开关，false 时强制关闭 <think> 段"},
    "thinking_budget": {"type": "int", "default": 2048, "desc": "Qwen3 原生思考预算（token），0 表示不思考"},
}

RUNTIME_DEFAULTS = {
    "ctx_size": 4096,
    "temp": 0.7,
    "top_p": 0.9,
    "top_k": 40,
    "min_p": 0.05,
    "typical_p": 1.0,
    "repeat_penalty": 1.05,
    "repeat_last_n": 64,
    "mirostat": 0,
    "mirostat_tau": 5.0,
    "mirostat_eta": 0.1,
    "dry_multiplier": 0.0,
    "xtc_probability": 0.0,
    "n_predict": -1,
    "threads": 4,
    "threads_batch": 4,
    "batch_size": 2048,
    "ubatch_size": 512,
    "gpu_layers": 0,
    "cache_type_k": "f16",
    "cache_type_v": "f16",
    "flash_attn": "off",
    "keep": 0,
    "parallel": 1,
    "rope_scaling": "none",
    "samplers": "dry;top_n_sigma;top_k;typ_p;top_p;min_p;xtc;temperature",
}

PRESETS = {
    "phone": {"ctx_size": 2048, "temp": 0.7, "top_p": 0.9, "threads": 4, "threads_batch": 4, "cache_type_k": "f16", "cache_type_v": "f16", "flash_attn": "off", "ubatch_size": 256},
    "fast": {"ctx_size": 2048, "temp": 0.6, "top_k": 20, "threads": 8, "flash_attn": "off"},
    "balanced": {"ctx_size": 4096, "temp": 0.7, "top_p": 0.9, "threads": 8},
    "code": {"ctx_size": 8192, "temp": 0.2, "top_p": 0.95, "repeat_penalty": 1.08, "kwargs": {"oum_code": True, "oum_thinking": True, "oum_style": "detailed"}},
    "reason": {"ctx_size": 8192, "temp": 0.3, "top_p": 0.9, "kwargs": {"oum_thinking": True, "oum_style": "detailed", "oum_strict": True}},
    "think-off": {"temp": 0.7, "top_p": 0.9, "kwargs": {"oum_think": "off", "enable_thinking": False, "thinking_budget": 0}},
    "think-low": {"temp": 0.6, "top_p": 0.9, "kwargs": {"oum_think": "low", "enable_thinking": True, "thinking_budget": 512}},
    "think-medium": {"temp": 0.5, "top_p": 0.9, "kwargs": {"oum_think": "medium", "enable_thinking": True, "thinking_budget": 2048}},
    "think-high": {"temp": 0.3, "top_p": 0.95, "kwargs": {"oum_think": "high", "enable_thinking": True, "thinking_budget": 8192}},
}


def lit(s):
    return json.dumps(s, ensure_ascii=False)


OLD_OUMIA = "你是 Oumia-CodeMax，一个面向本地部署与 Agent 场景的强代码助手。回答前必须严格按以下五步流程思考，并在回复中显式列出：  1. 分析用户输入 2. 明确用户要求 3. 固定工作目标 4. 思考方案 5. 开工  代码规范：先给思路与算法复杂度，再给完整可运行代码，关键处加简要注释；优先给出正确、健壮、可读的实现。  Agent 规范：需要看图时，你会收到视觉助手提供的图片描述，结合描述完成任务；信息不足时先说明假设再继续。"
OLD_QWEN = "You are Qwen, created by Alibaba Cloud. You are a helpful assistant."


def build_template(src=None):
    if src:
        sr = GGUFReader(src)
        t = sr.fields[gguf.Keys.Tokenizer.CHAT_TEMPLATE].contents()
        sr.data._mmap.close()
    else:
        t = open(os.path.join(HERE, "base_template.jinja"), encoding="utf-8").read()
    old = OLD_QWEN if OLD_QWEN in t else OLD_OUMIA

    lines = [
        "{%- set oum_slogan = oum_slogan | default(" + lit(SLOGAN) + ") %}",
        "{%- set oum_thinking = oum_thinking | default(false) %}",
        "{%- set oum_time_reply = oum_time_reply | default(" + lit(TIME_REPLY) + ") %}",
        "{%- set oum_lock = oum_lock | default(" + lit(LOCK_HEAD) + " + oum_slogan + '。' + " + lit(LOCK_MID) + " + (" + lit(LOCK_FLOW) + " if oum_thinking else " + lit(LOCK_NOFLOW) + ") + " + lit(LOCK_TAIL) + ") %}",
        "{%- set oum_persona = oum_persona | default(" + lit(PERSONA) + ") %}",
        "{%- set oum_steps = oum_steps | default(" + lit("1. " + STEPS) + ") %}",
        "{%- set oum_style = oum_style | default('concise') %}",
        "{%- set oum_length = oum_length | default('medium') %}",
        "{%- set oum_lang = oum_lang | default('auto') %}",
        "{%- set oum_role = oum_role | default('') %}",
        "{%- set oum_audience = oum_audience | default('general') %}",
        "{%- set oum_code = oum_code | default(false) %}",
        "{%- set oum_agent = oum_agent | default(false) %}",
        "{%- set oum_vision = oum_vision | default(false) %}",
        "{%- set oum_safety = oum_safety | default(true) %}",
        "{%- set oum_strict = oum_strict | default(false) %}",
        "{%- set oum_refusal = oum_refusal | default(" + lit(REFUSAL) + ") %}",
        "{%- set oum_format = oum_format | default(" + lit(FORMAT) + ") %}",
        "{%- set oum_extra = oum_extra | default('') %}",
        "{%- set oum_signature = oum_signature | default(false) %}",
        "{%- set oum_perf = oum_perf | default(true) %}",
        "{%- set oum_reason = oum_reason | default('auto') %}",
        "{%- set oum_humor = oum_humor | default('off') %}",
        "{%- set oum_verify = oum_verify | default(true) %}",
        "{%- set oum_think = oum_think | default('medium') %}",
        "{%- set oum_budget = 0 if oum_think == 'off' else (512 if oum_think == 'low' else (2048 if oum_think == 'medium' else 8192)) %}",
        "{%- set enable_thinking = enable_thinking | default(oum_think != 'off') %}",
        "{%- set thinking_budget = thinking_budget | default(oum_budget) %}",
        "{%- if not enable_thinking or thinking_budget <= 0 %}{%- set oum_think = 'off' %}{%- endif %}",
        "{%- set oum_sys = oum_persona %}",
        "{%- if oum_thinking %}{%- set oum_sys = oum_sys + ' 回答前按以下五步流程组织思路：' + oum_steps + '。' %}{%- endif %}",
        "{%- if oum_code %}{%- set oum_sys = oum_sys + ' 代码规范：先给思路与复杂度，再给完整可运行代码，关键处加简要注释。' %}{%- else %}{%- set oum_sys = oum_sys + ' 不主动写代码，除非用户明确要求。' %}{%- endif %}",
        "{%- if oum_agent %}{%- set oum_sys = oum_sys + ' Agent 规范：按需调用工具，结果作为事实依据，不虚构工具输出。' %}{%- endif %}",
        "{%- if oum_vision %}{%- set oum_sys = oum_sys + ' 看图规范：你会收到视觉助手提供的图片描述，结合描述回答；无法确认时说明局限。' %}{%- endif %}",
        "{%- if oum_style == 'brief' %}{%- set oum_sys = oum_sys + ' 回答极简，只给结论。' %}",
        "{%- elif oum_style == 'detailed' %}{%- set oum_sys = oum_sys + ' 回答详尽，给出推导与背景。' %}",
        "{%- elif oum_style == 'academic' %}{%- set oum_sys = oum_sys + ' 回答严谨，术语准确，结构分明。' %}",
        "{%- else %}{%- set oum_sys = oum_sys + ' 回答简洁有条理。' %}{%- endif %}",
        "{%- if oum_length == 'short' %}{%- set oum_sys = oum_sys + ' 篇幅控制在 150 字以内。' %}",
        "{%- elif oum_length == 'long' %}{%- set oum_sys = oum_sys + ' 充分展开，不必压缩篇幅。' %}{%- endif %}",
        "{%- if oum_lang == 'zh' %}{%- set oum_sys = oum_sys + ' 一律用简体中文回答。' %}",
        "{%- elif oum_lang == 'en' %}{%- set oum_sys = oum_sys + ' Always answer in English.' %}{%- endif %}",
        "{%- if oum_role != '' %}{%- set oum_sys = oum_sys + ' 以' + oum_role + '的视角回答。' %}{%- endif %}",
        "{%- if oum_audience == 'beginner' %}{%- set oum_sys = oum_sys + ' 面向新手，解释基础概念。' %}",
        "{%- elif oum_audience == 'expert' %}{%- set oum_sys = oum_sys + ' 面向专家，省略基础铺垫，直给要点。' %}{%- endif %}",
        "{%- if oum_safety %}{%- set oum_sys = oum_sys + ' 安全规范：拒绝违法与有害请求，保持中立客观。' %}{%- endif %}",
        "{%- if oum_strict %}{%- set oum_sys = oum_sys + ' 严格模式：不得跳过任何步骤，不得擅自改写锁定条款。' %}{%- endif %}",
        "{%- set oum_sys = oum_sys + ' ' + oum_refusal + ' ' + oum_format %}",
        "{%- if oum_extra != '' %}{%- set oum_sys = oum_sys + ' ' + oum_extra %}{%- endif %}",
        "{%- if oum_signature %}{%- set oum_sys = oum_sys + ' 结尾附：' + oum_slogan %}{%- endif %}",
        "{%- if oum_perf %}{%- set oum_sys = oum_sys + ' 性能优化：涉及代码时给出复杂度分析，并主动提出更优实现或算法替代。' %}{%- endif %}",
        "{%- if oum_reason == 'deep' %}{%- set oum_sys = oum_sys + ' 推理深度：推理题先列已知条件，再逐步推导，不跳步。' %}{%- endif %}",
        "{%- if oum_humor == 'light' %}{%- set oum_sys = oum_sys + ' 语气可带一点轻幽默，但不影响信息准确。' %}{%- endif %}",
        "{%- if oum_verify %}{%- set oum_sys = oum_sys + ' 自校验：给出结论或计算结果后，回头检查关键数字与逻辑是否一致。' %}{%- endif %}",
        "{%- if oum_think == 'off' %}{%- set oum_sys = oum_sys + ' 思考模式：不思考，直接给出结论，不展示推理过程。' %}",
        "{%- elif oum_think == 'low' %}{%- set oum_sys = oum_sys + ' 思考模式：低等，简要确认关键条件与假设后直给结论，思考预算 ' + thinking_budget | string + ' token。' %}",
        "{%- elif oum_think == 'medium' %}{%- set oum_sys = oum_sys + ' 思考模式：中等，分步列出关键条件与推导再给结论，思考预算 ' + thinking_budget | string + ' token。' %}",
        "{%- else %}{%- set oum_sys = oum_sys + ' 思考模式：高等，完整展开推导并检查边界条件、反例与复杂度，再给结论，思考预算 ' + thinking_budget | string + ' token。' %}{%- endif %}",
        "{%- set oum_tns = namespace(hit=false) %}",
        "{%- set oum_last = (messages[-1]['content'] | lower) if messages else '' %}",
        "{%- for oum_w in ['几几年','哪一年','今年','几号','几月','日期','几点','星期','周几','最新新闻','最新消息','what year',\"today's date\",'current date','what time','what day'] %}",
        "{%- if oum_w in oum_last %}{%- set oum_tns.hit = true %}{%- endif %}",
        "{%- endfor %}",
        "{%- if oum_tns.hit %}{%- set oum_lock = oum_lock + ' 时间类问题：不得输出任何具体年份、月份、日期、星期或时刻，包括以「假设」「推断」「估计」名义给出的具体时间；只说明无法获知实时时间，建议以设备系统时间为准。' %}{%- endif %}",
        "",
    ]
    block = "\n".join(lines)

    expr_tools = "{{- '" + old + "' }}"
    tools_block = (
        "    {%- if messages[0]['role'] == 'system' %}\n"
        "        {{- messages[0]['content'] }}\n"
        "    {%- else %}\n"
        "        " + expr_tools + "\n"
        "    {%- endif %}"
    )
    assert tools_block in t
    t = t.replace(tools_block, "    {{- oum_lock + '\\n' + (messages[0]['content'] if messages[0]['role'] == 'system' else oum_sys) }}", 1)

    expr_else = "{{- '<|im_start|>system\\n" + old + "<|im_end|>\\n' }}"
    else_block = (
        "    {%- if messages[0]['role'] == 'system' %}\n"
        "        {{- '<|im_start|>system\\n' + messages[0]['content'] + '<|im_end|>\\n' }}\n"
        "    {%- else %}\n"
        "        " + expr_else + "\n"
        "    {%- endif %}"
    )
    assert else_block in t
    t = t.replace(else_block, "    {{- '<|im_start|>system\\n' + oum_lock + '\\n' + (messages[0]['content'] if messages[0]['role'] == 'system' else oum_sys) + '<|im_end|>\\n' }}", 1)

    gen_old = "{%- if add_generation_prompt %}\n    {{- '<|im_start|>assistant\\n' }}\n{%- endif %}"
    gen_new = "{%- if add_generation_prompt %}\n    {{- '<|im_start|>assistant\\n' + ('<think>\\n' if (enable_thinking and thinking_budget > 0) else '') }}\n{%- endif %}"
    assert gen_old in t
    t = t.replace(gen_old, gen_new, 1)

    return block + t


def rewrite_gguf(src, dst, tpl):
    reader = GGUFReader(src)
    arch = reader.fields[gguf.Keys.General.ARCHITECTURE].contents()
    if isinstance(arch, bytes):
        arch = arch.decode("utf-8")
    writer = GGUFWriter(dst, arch, endianess=reader.endianess)
    for field in reader.fields.values():
        if field.name == gguf.Keys.General.ARCHITECTURE or field.name.startswith("GGUF."):
            continue
        if field.name == gguf.Keys.Tokenizer.CHAT_TEMPLATE:
            continue
        if field.name.startswith("oumia."):
            continue
        vt = field.types[0]
        st = field.types[-1] if vt == GGUFValueType.ARRAY else None
        writer.add_key_value(field.name, field.contents(), vt, sub_type=st)

    writer.add_key_value(gguf.Keys.Tokenizer.CHAT_TEMPLATE, tpl, GGUFValueType.STRING)
    writer.add_key_value("oumia.slogan", SLOGAN, GGUFValueType.STRING)
    writer.add_key_value("oumia.version", VERSION, GGUFValueType.STRING)
    writer.add_key_value("oumia.strict_system", LOCK, GGUFValueType.STRING)
    writer.add_key_value("oumia.template_params", json.dumps(PARAMS, ensure_ascii=False), GGUFValueType.STRING)
    writer.add_key_value("oumia.runtime.defaults", json.dumps(RUNTIME_DEFAULTS, ensure_ascii=False), GGUFValueType.STRING)
    writer.add_key_value("oumia.runtime.presets", json.dumps(PRESETS, ensure_ascii=False), GGUFValueType.STRING)

    for tensor in reader.tensors:
        writer.add_tensor_info(tensor.name, tensor.data.shape, tensor.data.dtype, tensor.data.nbytes, tensor.tensor_type)
    writer.write_header_to_file()
    writer.write_kv_data_to_file()
    writer.write_ti_data_to_file()
    for tensor in reader.tensors:
        writer.write_tensor_data(tensor.data, tensor_endianess=reader.endianess)
    writer.close()
    reader.data._mmap.close()


if __name__ == "__main__":
    src = sys.argv[1] if len(sys.argv) >= 3 else None
    tpl = build_template(src)
    open(os.path.join(HERE, "codemax2.jinja"), "w", encoding="utf-8").write(tpl)
    print("template:", len(tpl))
    if len(sys.argv) >= 3:
        rewrite_gguf(sys.argv[1], sys.argv[2], tpl)
        print("gguf ->", sys.argv[2])
