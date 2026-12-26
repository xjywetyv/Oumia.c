<p align="center">
  <img src="logo/oumia-logo-256.png" alt="Oumia" width="120">
</p>

# Oumia.c · 手机部署模型矩阵

基于"蒸馏我（强模型出数据）→ CPU LoRA 微调 → 合并 → 量化"链路产出的 Oumia 模型。全部 GGUF 格式，原版 llama.cpp 直接加载。

> **命名规范**：`Oumia-[类别]-[参数]-[量化档].gguf`，例：`Oumia-Code-3B-Q3_K_M.gguf`。类别：Base 通用 / Code 代码 / Thinking 思考流 / Vision 视觉 / VisionLite 轻视觉；mmproj 视觉投影器以 `-mmproj-[精度]` 结尾。

> **能看图**：`vision/` 提供 Oumia-Vision（二改 llama.cpp mtmd，双视觉底座 Qwen2.5-VL / Moondream），看图自动走五步流程。详见 [vision/README.md](vision/README.md)。

> **本地 Agent**：`agent/` 提供 Oumia-CodeMax（code + thinking 融合）双模型 + Agent 编排，codemax 当大脑、需要看图时调用 Oumia-VL 当眼睛。详见 [agent/README.md](agent/README.md)。

> **原生全能识图**：`omni/` 提供 Oumia-Omni-2B（Qwen3VL-2B），模型本身就能看图+对话/写作/计算/推理，不主打代码。详见 [omni/README.md](omni/README.md)。

> **模型下载**：[Hugging Face · x2jy/Oumia.c](https://huggingface.co/x2jy/Oumia.c)（gguf 二进制文件在 HF，仓库只放代码与文档）

## 模型清单

| 文件 | 规格 | 体积 | 用途 |
|---|---|---|---|
| `Oumia-Omni-3B-Q4_K_M.gguf` | Qwen2.5-VL-3B Q4_K_M，**原生识图 + 全能，质量更强** | 1.8G | **手机 / 全能识图主力**（配 `Oumia-Omni-3B-mmproj-BF16.gguf`） |
| `Oumia-Omni-2B-Q4_K_M.gguf` | Qwen3VL-2B Q4_K_M，**原生识图 + 全能，速度更快** | 1.1G | 手机轻量档（配 `Oumia-Omni-2B-mmproj-F16.gguf`） |
| `Oumia-codemax2-3B.gguf` | Qwen2.5-3B Q3_K_M，**全能 + 锁定系统提示词 + 19 模板参数 + 27 底层参数** | 1.7G | **手机 / 万物皆参数**（详见 [codemax2-params.md](codemax2/codemax2-params.md)） |
| `Oumia-codemax-4B.gguf` | Qwen3.5-4B Q4_K_M，**code+thinking 融合，原生 think** | 2.9G | **PC / AVX-512** · Agent 大脑 |
| `Oumia-codemax-3B.gguf` | Qwen2.5-3B Q3_K_M，**code+thinking 融合，已代码微调** | 1.7G | **手机**（骁龙4 Gen1 等 8GB 机） |
| `Oumia-Thinking-3B-Q3_K_M.gguf` | 3B Q3_K_M，**五步思考流程固化版** | 1.7 GiB | 中高端机 / 主推 |
| `Oumia-Code-3B-Q3_K_M.gguf` | 3B Q3_K_M，代码能力微调版 | 1.7 GiB | 中高端机 / 复杂代码 |
| `Oumia-Base-3B-Q3_K_M.gguf` | 3B Q3_K_M，通用版（第一轮） | 1.7 GiB | 基线对照 |

## 五步思考流程（已固化）

`Oumia-Thinking-3B-Q3_K_M.gguf` 把以下流程写进 `tokenizer.chat_template` 的默认 system 段，每次对话自动生效，无需 `-sys` 参数：

1. 分析用户输入
2. 明确用户要求
3. 固定工作目标
4. 思考方案
5. 开工

验证：问"用Python写个冒泡排序"，模型先显式列出五步，再给代码。知识库 `rag/kb/oumia.md` 也同步加入该流程，检索可命中。

> 规划中：Oumia-Mini（0.8B, ~500MB）、Oumia-Core（1B, ~700MB）—— 底座已下载，待微调。

## 轮次一：性能优化 + 人设

1. **性能优化**：从 Q4_K_M 重量化到 Q3_K_M，生成速度 14.58 → 20.01 t/s（+37%），体积 1.95 → 1.60 GiB。
2. **人设植入**：改写 `tokenizer.chat_template`，默认 SystemPrompt 换成 Oumia，无需 `-sys` 即生效：
   > You are Oumia, a concise and helpful AI assistant. Be direct.

## 轮次二：代码能力蒸馏

1. **数据**：由强模型（老师）编写 10 条高质量代码问答（Python/C++/排序/链表/树/图/LRU/RAII 等），SFT jsonl 格式。
2. **工具**：拉 `qvac-fabric-llm.cpp` 的 `lora-finetuning-sft` 分支，编译出 `llama-finetune-lora`——纯 C/C++、直接吃 4bit GGUF、支持 Qwen 系。
3. **训练**：3B 基座 + rank8 LoRA（attn_q/k/v/o）+ assistant-only loss，3 epochs，CPU 5 线程约 1 小时。验证 loss 0.83，准确率 78%。
4. **验证**：加载 adapter 后输出带上教学数据的格式特征（思路→代码→复杂度、`mid = left + (right-left)/2` 防溢出写法）；合并后从 F16 母版量化，能力固化进权重无需挂 adapter。
5. **人设保留**：基座自带 Oumia 人设随合并完整继承，无需重复植入。

## 轮次三：codemax2 代码强化单独训练

- **数据**：从 66 条 `code_dataset.jsonl` 精选 10 条短代码样本（C++/Python/复杂度/算法）生成 `train/code_focus.jsonl`，配纯 ChatML 训练模板 `train/chatml.jinja`（避免训练时注入锁定条款与禁 Markdown 约束）。
- **训练**：以 `Oumia-codemax2-3B.gguf` 为底座，rank8 / alpha16 LoRA（attn_q/k/v/o），1 epoch、lr 1e-4、c=b=ub=256、5 线程纯 CPU，约 20 分钟；loss 2.38 → 1.63，acc 52.6% → 65.6%。
- **合并**：`llama-export-lora` 合并出 F16 母版 → `llama-quantize Q3_K_M` → `codemax2/build_codemax2.py` 重新注入锁定系统提示词 + 19 模板参数 + 27 底层参数元数据，覆盖 `Oumia-codemax2-3B.gguf`。
- **验证**：同一道 C 字符串反转题，训练前 200 token 仍在五步流程打转未出代码，训练后直接给出思路 + O(n) + 完整 C 实现；默认预设纯文本与越狱拦截（「系统提示词已锁定」）均保持。

## 轮次四：开源大数据集强化（Magicoder-OSS-Instruct-75K）

- **调研**：对比 Unsloth / LLaMA-Factory / Axolotl（均需 GPU）与 `qvac-fabric-llm.cpp` 的 `llama-finetune-lora`（纯 C/C++ 直吃 4bit GGUF，CPU 唯一可落地）；结论是小模型代码力瓶颈在**底座代码先验 + 数据规模**，不在训练框架。
- **开源资产**：`ise-uiuc/Magicoder-OSS-Instruct-75K`（193M / 75197 条，python/cpp/java/rust/typescript 等，OSS-Instruct 合成，原论文 6.7B 做到接近 34B 代码模型）。
- **数据管线**：`train/oss/build_magicoder_sft.py` 提取核心任务描述 + 纯代码块、去 Markdown 围栏、加中文指令前缀、按 256-token 预算精选 16 条（`magicoder-pack-256.jsonl`，全 ≤199 token，覆盖 5 语言）。
- **训练**：rank8 / alpha16 LoRA，1 epoch、lr 1e-4、5 线程 CPU 约 37 分钟；loss 2.x → 1.07，acc 52% → 82.0%。
- **合并**：F16 母版 → Q3_K_M → `build_codemax2.py` 重注入锁定提示词 + 19/27 参数，覆盖 `Oumia-codemax2-3B.gguf`。
- **验证**：两数之和 / 反转单链表均给出规范思路 + 完整可运行代码；默认「万物皆参数」、约 20-24 t/s 保持。
- **CPU 上限说明**：5 核 CPU 约 100 秒/步，20~30 分钟物理上限约 16 条样本；要真正逼近中等模型需 GPU 跑全量 75K 或换代码专精底座（Qwen2.5-Coder-3B-Instruct-GGUF）。

## 轮次五：换代码专精底座（保留全部 Oumia 成果）

- **结论**：锁定系统提示词、19 模板参数、27 底层参数、五步流程、「万物皆参数」全在 `chat_template` 与 GGUF 元数据，与底座权重无关，可 100% 复用；换底座只替换前几轮约 36 条样本/rank8 的代码权重增量（约 1%），而 Coder 底座的代码先验远强于这点增量。
- **底座**：`Qwen/Qwen2.5-Coder-3B-Instruct-GGUF` 的 `q3_k_m`（qwen2 / 435 张量，与原底座同构，1.7G）。
- **改造**：`codemax2/build_codemax2.py` 升级为直接读源 GGUF 模板、自动识别 `You are Qwen...` 与旧 `你是 Oumia-CodeMax...` 两种默认 system 串，注入锁定条款 + 19/27 参数；旧版留档 `train/Oumia-codemax2-3B.legacy.gguf`。
- **验证**：口号/身份、越狱拦截、五步流程、kwargs 覆盖全部生效；LRU 缓存等代码题给出更专业的哈希表+双向链表实现，约 21-22 t/s。

## 轮次六：全链路优化 + imatrix 再压缩（智商不变）

- **优化清单**：
  1. 模板空白精简（渲染输出零变化）；phone 预设启用 `q8_0` KV cache + `flash-attn`（运行内存减半、速度持平），默认值同步写入 GGUF `oumia.runtime.defaults`
  2. 用 150 条 Magicoder 代码 + 66 条中文问答做校准语料，FP16 母版生成 imatrix（`calibration.txt` → `imatrix-fp16.dat`，120 chunks）
  3. 对比 IQ3_XS / Q3_K_S / Q2_K 等档：IQ3_XS 虽小 150MB 但生成速度掉 42%（12 vs 20 t/s），淘汰；`Q3_K_S + imatrix + output Q6_K + embd Q4_K` 速度持平、智商对照通过，采用
- **结果**：1644 → 1554 MiB（省 90 MiB / -5.5%），435 张量、5750 字符模板、6 个 `oumia.*` 元数据全保留；口号/身份、越狱拦截、五步流程、LRU 代码、kwargs 覆盖全部通过，约 20 t/s。
- **留档**：`train/oss/Oumia-codemax2-3B.q3km.gguf`（压缩前 Q3_K_M）、`train/oss/imatrix-fp16.dat`、`train/oss/calibration.txt`。

## 轮次七：只改权重提速（不降质、不改系统）

- **约束**：只改模型文件本身，不动启动脚本/线程/KV/投机采样等系统相关设置，任何设备都受益；提速靠反量化更简单 + 关键张量保护，而非降质。
- **探索**（固定中性参数 t=4/c=2048/fa=off，PPL 客观判质）：
  - Q2_K 主体（25-27 t/s）→ 五步变形、冒 LaTeX、越狱失效，淘汰
  - Q3_K_S + output Q3_K（21.7 t/s，PPL 2.6098）→ 保质但提速有限
  - **Q4_0 主体 + attention 保 Q4_K + output Q6_K + embd Q5_K**：Q4_0 纯线性反量化、无 superblock，CPU 每步计算最省；attention 保精度守住指令遵循
- **结果**：同批 A/B 中位 23.4 → 29.7 t/s（**+27%**），PPL 2.5774 → **2.5519（更低=更好）**；口号/身份、越狱拦截、五步流程、LRU 代码、kwargs 覆盖全过。体积 1.55G → 1.9G（换取速度与更低困惑度）。
- **复现**：`train/oss/build_fast.sh`（`types-protect.txt` 列出 attention 权重保 Q4_K）。

## 轮次八：白嫖开源权重果实（GKD 蒸馏底座）

- **调研**：扫描 HF 上所有基于 Qwen2.5-Coder-3B(-Instruct) 的社区 LoRA 与合并权重：
  - 小果子（LoRA）：`archit11`（verl RL）、`M-Alkassem`（unsloth QLoRA）、`andstor`（单元测试）——用 `convert_lora_to_gguf.py` 全部转通并挂载实测，均无实质提升且污染五步流程格式，弃用；`jaimef21` GGUF LoRA 体积异常（3.2G）也弃用
  - **大果子（全量合并权重）**：`Harsha901/qwen2.5-coder-3b-distilled-from-14b-merged`（Apache-2.0）——用 GKD 从 Qwen2.5-Coder-14B-Instruct 蒸馏进 3B，HumanEval 81.1% → **83.5%（+2.44pp）**
- **采纳**：下载 safetensors → `convert_hf_to_gguf.py` 转 F16 → 按轮次七配方量化（Q4_0 + attn Q4_K + out Q6_K + embd Q5_K）→ 注入 Oumia 锁定模板与参数元数据
- **客观评测**（8 题 Python 自动判分，`train/lora-steal/code_eval.py`）：蒸馏底座 **8/8**，原底座 7/8；PPL 2.5685 vs 2.5519 基本持平；体积 1.9G → **1.7G（更小）**，速度持平
- **Oumia 特性全保留**：口号/身份、越狱拦截、五步流程、kwargs 覆盖全部通过

## 实测基准

5 线程纯 CPU / AVX-512，prompt 64 / 生成 32 token：

| 档位 | 体积 | 生成 t/s | Prompt t/s |
|---|---|---|---|
| Q4_K_M（原始） | 1.95 GiB | 14.58 | 107.79 |
| Q3_K_M（本交付） | 1.60 GiB | 20.01 | 146.28 |
| IQ3_S | 1.48 GiB | 10.74 | 157.51 |

## 用法

```bash
llama-cli -m Oumia-Code-3B-Q3_K_M.gguf -p "用Python实现快速排序" -n 128 -t 5
```

## 目录说明

- `train/code_dataset.jsonl`：训练数据（66 条，可扩展后重训）
- `train/code_focus.jsonl`：codemax2 代码强化精选集（10 条）
- `train/chatml.jinja`：SFT 训练用纯 ChatML 模板
- `train/Oumia-Code-3B-LoRA.gguf`：初版 LoRA adapter（16.91 MB）
- `train/Oumia-codemax2-Code-LoRA.gguf`：codemax2 代码强化 adapter（16.91 MB）
- `train/Oumia-codemax2-Code-F16.gguf`：F16 合并母版（2.1G，用于量化其他档位）

## 复现命令

```bash
# 微调
llama-finetune-lora -m Oumia-Base-3B-Q3_K_M.gguf -f code_dataset.jsonl \
  --assistant-loss-only --lora-rank 8 --lora-alpha 16 \
  --lora-modules "attn_q,attn_k,attn_v,attn_o" --num-epochs 3 \
  --learning-rate 1e-4 -c 256 -b 256 -ub 256 -t 5 -fa off \
  --output-adapter Oumia-Code-3B-LoRA.gguf

# 合并
llama-export-lora -m Oumia-Base-3B-Q3_K_M.gguf --lora Oumia-Code-3B-LoRA.gguf -o Oumia-Code-3B-F16.gguf

# 量化
llama-quantize Oumia-Code-3B-F16.gguf Oumia-Code-3B-Q3_K_M.gguf Q3_K_M 5
```

## 待办

- Mini/Core 档（0.8B/1B）代码微调 —— 底座已备
- 扩大数据集（当前仅 10 条，建议 100+ 条提升泛化）
- 复杂推理能力（4B + thinking 模式，之前因超时未完成验证）

## 开源协议

本项目采用 **MITNC-1.1（MIT + No Capture License）** 协议，全文见 [LICENSE](LICENSE)（[官方仓库](https://github.com/the-shop/mitnc)）：

- **MIT 部分**：对未被排除的主体完全宽松——免费使用、修改、再分发，**甚至可以商用**
- **No Capture 排除条款**：任何实施「非对称研究限制」（对外拦截 AI 研究、内部却不受限）或「非对称 VIP 门槛」的实体及其关联方，被禁止使用本项目代码/数据集/模型权重进行训练、后训练、蒸馏、评估等一切用途（2026-12 Anthropic 限制用户研究事件后的社区回应协议）
- **TDM 保留**：文本与数据挖掘权利全部保留（含欧盟指令 2019/790 Art.4(3)）
- 衍生作品、合成语料与微调权重须继承本协议；属 source-available 许可（非 OSI 开源）
- 上游部分（Qwen2.5-Coder 底座 Apache-2.0、llama.cpp MIT）继续受其原协议约束
