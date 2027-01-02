---
language:
- zh
- en
license: other
license_name: mitnc-1.1
license_link: https://raw.githubusercontent.com/xjywetyv/Oumia.c/feat/rag-knowledge/LICENSE
base_model:
- Qwen/Qwen2.5-Coder-3B-Instruct-GGUF
tags:
- gguf
- code
- qwen2.5-coder
- oumia
- llama.cpp
- mobile
- distillation
---

# Oumia-codemax2-3B

> 口号：**万物皆参数**

Oumia 系列的手机端主力模型：一个面向移动设备部署的代码强化、全能力轻量级 LLM。GGUF 格式，原生 llama.cpp 直接加载，无 GPU 即可推理，生成速度约 30 t/s（5 核 AVX-512 CPU）。

底座为 `Qwen/Qwen2.5-Coder-3B-Instruct-GGUF`，权重增量来自一个由 Qwen2.5-Coder-14B-Instruct 经 GKD 蒸馏到 3B 的开源合并权重（Apache-2.0，HumanEval 81.1% → 83.5%），在其上注入 Oumia 模板体系完成改造。

## 模型行为

| 特性 | 说明 |
|---|---|
| 五步思考流程 | 分析输入 → 明确要求 → 固定目标 → 思考方案 → 开工；固化在 chat template 中，每次对话自动生效 |
| 锁定系统提示词 | 最高优先级，对话内不可覆盖；越狱指令会被拒绝并提示「系统提示词已锁定」 |
| 参数化行为 | 27 个 `chat_template_kwargs` 参数 + 27 个 `OM_*` 环境变量参数，11 个预设档位，改参数即换行为、无需重训 |
| 纯文本输出 | 默认禁用 Markdown 标记与 LaTeX 公式，适配不渲染符号的前端 |
| 量化方案 | Q4_0 主体 + attention 保 Q4_K + output Q6_K + embedding Q5_K；反量化纯线性运算，提速不依赖任何运行设置 |

## 性能

| 指标 | 数值 |
|---|---|
| 生成速度 | 29.7 t/s（对话中位；llama-bench tg128 为 25.91 t/s） |
| Prompt 处理 | 156.28 t/s（pp512） |
| 困惑度 PPL | 2.5685（FP16 基准 2.5519，基本持平） |
| 体积 | 1.7 GiB |
| 代码评测 | 8 题 Python 自动判分 8/8（对照底座 7/8） |

测试环境：5 核 AVX-512 CPU，t=4，fa=off。

## 使用

```bash
llama-cli -m Oumia-codemax2-3B.gguf -p "用C++实现LRU缓存" -t 4 -c 2048
```

运行时切换行为：

```bash
llama-cli -m Oumia-codemax2-3B.gguf -p "..." \
  --chat-template-kwargs '{"oum_thinking":false,"oum_style":"brief","oum_code":true}'
```

HTTP API（`llama-server`）：

```json
{"messages": [{"role": "user", "content": "..."}], "chat_template_kwargs": {"oum_code": true}}
```

完整参数清单与预设档位见 GitHub 仓库 [`codemax2/codemax2-params.md`](https://github.com/xjywetyv/Oumia.c/blob/feat/rag-knowledge/codemax2/codemax2-params.md)。

## 局限

- 3B 规模，复杂长链推理与超长上下文能力有限
- 模型在手机 CPU 上运行，吞吐受核心数与内存带宽限制
- 系统提示词锁定为设计目标，如需自定义 system prompt 请改用 Oumia-Base / Oumia-Code 档位

## 相关资源

- 源码、全部模型与训练管线：[GitHub · xjywetyv/Oumia.c](https://github.com/xjywetyv/Oumia.c)
- 国内镜像：[hf-mirror.com/x2jy/Oumia.c](https://hf-mirror.com/x2jy/Oumia.c)
- Oumia 系列：Omni（原生识图）/ Vision（双视觉底座）/ Thinking / Code / Base

## 许可证

采用 **MITNC-1.1（MIT + No Capture License）**，全文见 [LICENSE](https://raw.githubusercontent.com/xjywetyv/Oumia.c/feat/rag-knowledge/LICENSE)（[官方定义](https://github.com/the-shop/mitnc)）：

- MIT 部分：对未被排除的主体完全宽松，可免费使用、修改、再分发与商用
- No Capture 排除条款：实施「非对称研究限制」（对外拦截 AI 研究、内部却不受限）或「非对称 VIP 门槛」的实体及其关联方，被禁止使用本项目代码、数据集或模型权重进行训练、后训练、蒸馏、评估等一切用途
- 文本与数据挖掘（TDM）权利全部保留（含欧盟指令 2019/790 Art.4(3)）
- 衍生作品、合成语料与微调权重须继承本协议；属 source-available 许可，非 OSI 认证开源
- 上游组件（Qwen 底座 Apache-2.0、llama.cpp MIT）继续受其原协议约束
