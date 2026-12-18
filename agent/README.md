# Oumia-CodeMax · 本地 Agent 双模型

code + thinking 融合：强代码能力 + 五步思考流程固化进 `chat_template`，无需 `-sys` 参数自动生效。codemax 当大脑，需要看图时调用 Oumia-Vision（Qwen-VL）当眼睛，构成完整本地 Agent。

## 双模型

| 模型 | 底座 | 量化 | 体积 | 部署目标 |
|---|---|---|---|---|
| `Oumia-codemax-3B.gguf` | Qwen2.5-3B（已代码微调） | Q3_K_M | 1.7G | **手机**（骁龙4 Gen1 等 8GB 机） |
| `Oumia-codemax-4B.gguf` | Qwen3.5-4B（原生 think） | Q4_K_M | 2.9G | **PC / AVX-512**（服务器、x86 主机） |

> 手机为什么是 3B：骁龙4 Gen1 是入门芯片（LPDDR4X ≈ 12GB/s），4B 只能跑 2~3 t/s；3B Q3_K_M 约 4~5 t/s，是这台手机能兼顾 code 能力与可用速度的档位。9~13 t/s 在该芯片需 1B 级，但代码能力会明显下降。

## 五步思考流程（已固化）

1. 分析用户输入
2. 明确用户要求
3. 固定工作目标
4. 思考方案
5. 开工

- **3B**（Qwen2.5）：流程直接出现在回答里，中文。
- **4B**（Qwen3.5）：原生 `<think>` 思考链，流程融进 thinking 阶段（英文骨架），最终回答给代码。

代码规范一并固化：先思路与复杂度，再完整可运行代码，关键处注释。

## Agent 用法

```bash
# 纯文本 · 4B（PC）
./codemax-agent.sh "用Python实现LRU缓存"

# 纯文本 · 3B（手机档，省内存）
./codemax-agent.sh "快速排序" --model 3b

# 看图：codemax 调用 Oumia-Vision 描述图片，再结合问题回答
./codemax-agent.sh "图里有什么" --image 照片.jpg

# 指定上下文/线程
./codemax-agent.sh "代码题" --model 3b --ctx 2048 --threads 4
```

环境变量：`OUMIA_BASE`（研究目录根）、`OUMIA_CLI`（llama-cli 路径）、`OUMIA_THREADS`（默认 5）。

## 视觉连接原理

4B/3B 底座都是纯文本架构，**不能直接插视觉投影器**。Agent 层做法：

1. 检测 `--image` 参数
2. 调 `vision/oumia-vision.sh`（Qwen2.5-VL + mmproj）生成图片描述
3. 把描述作为 context 拼进问题，喂给 codemax 推理
4. codemax 结合描述完成任务（看图 + 写代码的组合任务）

这是本地 Agent 的标准范式：大脑（LLM）+ 工具（VLM），可继续扩展 RAG、代码执行等工具。

## 内存提示

- 4B Q4_K_M 在本机加载需 ctx≤2048（默认 4096 会 OOM，若内存紧张用 `--ctx 2048`）
- 3B Q3_K_M 用 `--ctx 2048 --threads 4` 在 8GB 机身稳定运行
