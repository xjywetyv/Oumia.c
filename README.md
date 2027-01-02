<p align="center">
  <img src="logo/oumia-logo-256.png" alt="Oumia" width="120">
</p>

# Oumia

> 口号：**万物皆参数**

面向移动端设备的开源轻量级大语言模型系列。全部模型以 GGUF 格式发布，原生 llama.cpp 直接加载，可在无 GPU 的 ARM / x86 设备上推理。

**核心能力一览**：

- 身份固定为「由个人开发者独立开发」，口号「万物皆参数」，只守违法与安全底线，其余自由表达（风格参考 Grok，允许 Markdown 与幽默）
- 参数化行为：27 个模板参数 + 27 个底层推理参数，通过 `chat_template_kwargs` 与环境变量即可切换模型行为，无需重新训练
- 五步思考流程、纯文本输出、严格模式均可按需开启，默认关闭
- 视觉理解（Omni 系列）与本地 Agent 编排（CodeMax 系列）

> 命名规范：`Oumia-[类别]-[参数]-[量化档].gguf`。类别 Base 通用 / Code 代码 / Thinking 思考流 / Vision 视觉 / Omni 全能；mmproj 视觉投影器以 `-mmproj-[精度]` 结尾。

**模型下载**：[Hugging Face · x2jy/Oumia.c](https://huggingface.co/x2jy/Oumia.c)（GGUF 权重托管在 HF，本仓库只放代码与文档）

## 模型清单

| 文件 | 底座 | 量化 | 体积 | 定位 |
|---|---|---|---|---|
| `Oumia-Omni-3B-Q4_K_M.gguf` | Qwen2.5-VL-3B | Q4_K_M | 1.8G | 全能识图主力，配 `-mmproj-BF16` |
| `Oumia-Omni-2B-Q4_K_M.gguf` | Qwen3VL-2B | Q4_K_M | 1.1G | 轻量识图档，配 `-mmproj-F16` |
| `Oumia-codemax2-3B.gguf` | Qwen2.5-Coder-3B-Instruct | 混合精度 | 1.7G | 手机端主力，代码强化 + 全部参数化能力 |
| `Oumia-codemax2-3B-LongCtx.gguf` | Qwen2.5-Coder-3B-Instruct | 混合精度 | 1.7G | 128K 长上下文版（YaRN factor=4），权重不变 |
| `Oumia-codemax-4B.gguf` | Qwen3.5-4B | Q4_K_M | 2.9G | PC / AVX-512，Agent 大脑 |
| `Oumia-codemax-3B.gguf` | Qwen2.5-3B | Q3_K_M | 1.7G | 手机端 code + thinking 融合 |
| `Oumia-Thinking-3B-Q3_K_M.gguf` | Qwen2.5-3B | Q3_K_M | 1.7G | 五步思考流程固化版 |
| `Oumia-Code-3B-Q3_K_M.gguf` | Qwen2.5-3B | Q3_K_M | 1.7G | 代码能力微调版 |
| `Oumia-Base-3B-Q3_K_M.gguf` | Qwen2.5-3B | Q3_K_M | 1.7G | 通用基线 |

## 子模块

| 目录 | 内容 |
|---|---|
| [`omni/`](omni/README.md) | Oumia-Omni 系列：模型原生支持看图 + 对话 / 写作 / 计算 / 推理 |
| [`vision/`](vision/README.md) | Oumia-Vision：基于 llama.cpp mtmd 的双视觉底座方案，看图自动走五步流程 |
| [`agent/`](agent/README.md) | Oumia-CodeMax 双模型 + Agent 编排：codemax 当大脑，需要看图时调用 Oumia-VL |
| [`codemax2/`](codemax2/codemax2-params.md) | 参数体系文档：27 模板参数 + 27 底层参数 + 11 个预设档位 |
| [`train/`](train/) | 训练数据、LoRA adapter、量化与评测脚本 |
| [`rag/`](rag/) | 知识库与检索（`rag/kb/oumia.md` 已同步五步流程） |

## 快速开始

```bash
# 对话
llama-cli -m Oumia-codemax2-3B.gguf -p "用Python实现快速排序" -n 128 -t 4

# 运行时切换行为（无需重训）
llama-cli -m Oumia-codemax2-3B.gguf -p "..." \
  --chat-template-kwargs '{"oum_thinking":false,"oum_style":"brief","oum_code":true}'

# HTTP 服务
llama-server -m Oumia-codemax2-3B.gguf --chat-template-kwargs '{"oum_code": true}'
```

完整的参数清单与预设档位见 [`codemax2/codemax2-params.md`](codemax2/codemax2-params.md)。

## 评测

**推理速度与体积**（5 核 AVX-512 CPU，prompt 64 / 生成 32 token）：

| 档位 | 体积 | 生成 t/s | Prompt t/s | 困惑度 PPL |
|---|---|---|---|---|
| Q4_K_M（基线） | 1.95 GiB | 14.58 | 107.79 | — |
| Q3_K_M | 1.60 GiB | 20.01 | 146.28 | — |
| **Q4_0 混合精度（当前主力）** | 1.7 GiB | 29.7 | 156.28 | 2.5685 |

主力档采用 Q4_0 主体 + attention 保 Q4_K + output Q6_K + embedding Q5_K 的混合量化：反量化为纯线性运算，CPU 每步计算开销最小，同时以较高精度保留指令遵循能力。困惑度 2.5685 与 FP16 基准（2.5519）基本持平。

**代码能力**（8 题 Python 自动判分，[`train/lora-steal/code_eval.py`](train/lora-steal/code_eval.py)）：主力档 8/8，对照底座 7/8。

## 训练方法

模型链路为「强模型蒸馏产出数据 → CPU LoRA 微调（纯 C/C++ 实现，直吃 4bit GGUF）→ 合并母版 → imatrix 校准量化 → 模板注入」。代码能力的最终增量来自一个基于 Qwen2.5-Coder-14B-Instruct、通过 GKD 蒸馏到 3B 的开源合并权重（Apache-2.0，HumanEval 81.1% → 83.5%），在其上完成 Oumia 模板与参数体系注入。训练数据、adapter 与复现脚本均在 [`train/`](train/)，核心命令：

```bash
# 微调
llama-finetune-lora -m Oumia-Base-3B-Q3_K_M.gguf -f train/code_dataset.jsonl \
  --assistant-loss-only --lora-rank 8 --lora-alpha 16 \
  --lora-modules "attn_q,attn_k,attn_v,attn_o" --num-epochs 3 \
  --learning-rate 1e-4 -c 256 -b 256 -ub 256 -t 5 -fa off \
  --output-adapter Oumia-Code-3B-LoRA.gguf

# 合并
llama-export-lora -m Oumia-Base-3B-Q3_K_M.gguf --lora Oumia-Code-3B-LoRA.gguf -o Oumia-Code-3B-F16.gguf

# imatrix 校准量化
llama-imatrix -m Oumia-Code-3B-F16.gguf -f train/oss/calibration.txt -o imatrix.dat
llama-quantize --imatrix imatrix.dat --tensor-type-file train/oss/types-protect.txt \
  Oumia-Code-3B-F16.gguf Oumia-Code-3B.gguf Q4_0 5
```

## 路线图

- Oumia-Mini（0.8B，约 500MB）与 Oumia-Core（1B，约 700MB）：底座已下载，待微调
- 训练数据扩展（当前 10 条精选 + 66 条基础集，计划扩展至 100+）
- 4B 档复杂推理（thinking 模式）

## 致谢

- [Qwen](https://huggingface.co/Qwen)：各底座模型（Apache-2.0）
- [llama.cpp](https://github.com/ggml-org/llama.cpp)（MIT）与 [qvac-fabric-llm.cpp](https://github.com/Qvac/qvac-fabric-llm.cpp) 的 CPU LoRA 微调实现
- [ise-uiuc/Magicoder-OSS-Instruct-75K](https://huggingface.co/datasets/ise-uiuc/Magicoder-OSS-Instruct-75K)：开源代码训练数据
- [bjivanovich/code-py-rust-cpp-50k](https://huggingface.co/datasets/bjivanovich/code-py-rust-cpp-50k)：Python/C++/Rust 系统代码与推理（Apache-2.0）
- [EffiBench/effibench-x](https://huggingface.co/datasets/EffiBench/effibench-x)：多语言效率基准与人类专家高效解法
- [inclusionAI/Ling-Coder-SFT](https://huggingface.co/datasets/inclusionAI/Ling-Coder-SFT)：代码执行推理与算法设计（Apache-2.0）
- [meta-math/MetaMathQA-40K](https://huggingface.co/datasets/meta-math/MetaMathQA-40K)：数学链式推理（MIT）
- [openai/gsm8k](https://huggingface.co/datasets/openai/gsm8k)：数学应用题训练集（MIT）

## 许可证

本项目采用 **[MITNC-1.1（MIT + No Capture License）](LICENSE)**（[官方定义](https://github.com/the-shop/mitnc)）：

- MIT 部分：对未被排除的主体完全宽松，可免费使用、修改、再分发与商用
- No Capture 排除条款：实施「非对称研究限制」（对外拦截 AI 研究、内部却不受限）或「非对称 VIP 门槛」的实体及其关联方，被禁止使用本项目代码、数据集或模型权重进行训练、后训练、蒸馏、评估等一切用途
- 文本与数据挖掘（TDM）权利全部保留（含欧盟指令 2019/790 Art.4(3)）
- 衍生作品、合成语料与微调权重须继承本协议；属 source-available 许可，非 OSI 认证开源
- 上游组件（Qwen 底座 Apache-2.0、llama.cpp MIT）继续受其原协议约束
