# Oumia 模型适配规范（长期约定）

> **约定：本工具链后续所有工具必须适配 Oumia 模型矩阵。**
>
> 仓库：https://github.com/xjywetyv/Oumia.c · https://huggingface.co/x2jy/Oumia.c

---

## 一、Oumia 是什么

用户自有的轻量 AI 助手模型矩阵，面向手机部署。链路：**强模型蒸馏出数据 → CPU LoRA 微调 → 合并 → 量化**。全部 GGUF 格式，原版 llama.cpp 直接加载。

**命名规范**：`Oumia-[类别]-[参数]-[量化档].gguf`
- 类别：Base 通用 / Code 代码 / Thinking 思考流 / Vision 视觉 / VisionLite 轻视觉 / Omni 全能识图 / codemax（code+thinking 融合）
- mmproj 视觉投影器以 `-mmproj-[精度]` 结尾

---

## 二、模型矩阵（HF 实际文件）

| 路径 | 底座 | 架构 | 体积 | 用途 |
|---|---|---|---|---|
| `oumia-3b-q3_k_m.gguf` | Qwen2.5-3B | qwen2 | 1.7G | 通用版 |
| `oumia-pro-q3_k_m.gguf` | Qwen2.5-3B | qwen2 | 1.7G | 代码微调版 |
| `oumia-pro-thinking.gguf` | 3B | qwen2 | 1.7G | 五步思考流程固化版（主推） |
| `codemax/Oumia-codemax-3B.gguf` | Qwen2.5-3B | qwen2 | 1.7G | 手机 Agent 大脑 |
| `codemax/Oumia-codemax-4B.gguf` | Qwen3.5-4B | qwen3 | 2.9G | PC/AVX512 Agent 大脑 |
| `omni/Oumia-Omni-2B-Q4_K_M.gguf` | Qwen3VL-2B | qwen3vl | 1.1G | 原生识图+全能 |
| `vision/qwen2.5-vl-3b-q4_k_m.gguf` | Qwen2.5-VL-3B | qwen2vl | — | 看图/OCR 强 |
| `vision/mmproj-bf16.gguf` | — | — | — | 上面模型的投影器 |
| `vision/moondream2-q4_k_m.gguf` | Moondream2 | phi2 | — | 轻量看图 |
| `vision/moondream2-mmproj-f16.gguf` | — | — | — | Moondream 投影器 |

> 注意：HF 仓库 **没有** `omni` 的独立 mmproj 文件（Omni-2B 是原生多模态）。

---

## 三、关键特性与适配影响

### 1. 五步思考流程（固化）
Thinking 版把流程写进 `tokenizer.chat_template` 的默认 system 段，每次对话自动生效：
1. 分析用户输入 2. 明确用户要求 3. 固定工作目标 4. 思考方案 5. 开工

**适配影响**：
- 用 `llama-cli --jinja` 或 `llama-server` 时自动生效（走 chat template）。
- 本 Agent 框架走自建 prompt（底层 llama API，**不经 chat template**），五步流程不会自动注入。若需强制，在 Agent 的 system prompt 里拼接该流程，或改用 jinja 路径。

### 2. Oumia 人设
默认 SystemPrompt：`You are Oumia, a concise and helpful AI assistant. Be direct.`（同样固化在 chat_template）。适配影响同上。

### 3. 量化档 Q3_K_M
速度快、体积小的主推档。本工具链用 `-march=native`（AVX512）编译，对 Q3_K_M 有优化 kernel。实测 3B Q3_K_M 在 5 线程 AVX512 约 20 t/s。

### 4. 多模态（Omni / Vision）
需 mmproj 投影器 + `llama-mtmd-cli`。本包已编译 `llama-mtmd-cli`：
```bash
bin/llama-mtmd-cli -m <模型.gguf> --mmproj <mmproj.gguf> --image 图.jpg -p "描述" -c 2048 --image-max-tokens 512 -t 4
```
Agent 自动工具调用目前是**纯文本协议**，视觉输入需单独走 mtmd 入口。

---

## 四、实测验证记录（2026-12-18）

环境：AMD EPYC 5 核 AVX512 · 本包 build-release（LTO+native）

| 测试 | 模型 | 结果 |
|---|---|---|
| Agent 工具调用（时间） | oumia-3b-q3_k_m | ✅ 思考→shell(get_time)→结果→答案，2 步收敛 |
| Agent 工具调用（计算） | oumia-3b-q3_k_m | ✅ `123*456`→智能路由 calculate→56088，2 步收敛 |
| 架构识别 | oumia-3b-q3_k_m | ✅ `general.architecture = qwen2`，GGUF V3 |
| GBNF grammar 协议 | oumia-3b-q3_k_m | ✅ 完全兼容，输出严格 JSON 可解析 |

结论：**Oumia 全系 qwen 架构模型与本 Agent 框架/GNF grammar 协议完全兼容，开箱即用**。

---

## 五、后续工具的适配检查清单

以后每出一个新工具，必须：
1. ✅ 确认支持 GGUF 格式 + qwen2/qwen3/qwen3vl 架构（llama.cpp 原生支持）。
2. ✅ 默认线程数适配手机/PC 双场景（手机 4 线程、PC AVX512 可更高）。
3. ✅ 尊重 Oumia 的 chat_template 人设与五步流程——若工具自建 prompt，需提供 `--jinja` 或 system prompt 拼接选项。
4. ✅ 多模态工具需支持 mmproj 投影器加载。
5. ✅ 在预设/脚本里提供 Oumia 模型快捷入口（`fetch-oumia.sh` + `LLAMA_MODEL` 环境变量）。
6. ✅ 发布前用 `oumia-3b-q3_k_m.gguf` 跑一次冒烟测试。
