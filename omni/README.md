# Oumia-Omni-2B · 原生全能识图模型

对话 / 写作 / 计算 / 推理 / 识图 五合一，**模型本身就能看图**（原生多模态，不是 Agent 编排调用外部 VLM）。不主打代码——代码交给 `codemax` 系列。

## 模型

| 文件 | 说明 | 体积 |
|---|---|---|
| `Oumia-Omni-2B-Q4_K_M.gguf` | Qwen3VL-2B 主模型，全能人设+流程已固化进 chat_template | 1.1G |
| `Oumia-Omni-2B-mmproj-F16.gguf` | 配套视觉投影器 | 782M |

底座：`Qwen/Qwen3-VL-2B-Instruct-GGUF`（架构 qwen3vl，llama.cpp 原生支持）。合计约 1.8G，手机 8GB 可跑。

## 固化的能力

- **人设**：Oumia-Omni，全能型助手，中文对话
- **五步流程**：理解意图 → 明确目标 → 梳理信息 → 给方案 → 完成回答（写进默认 system，免 `-sys` 自动生效；简单问题模型会自适应跳过，不死板）
- **能力侧重**：对话自然、写作流畅、计算给推导、推理给过程、识图结合图片内容
- **弱化代码**：除非用户明确要求才写代码

## 用法

```bash
BASE=/root/.codebuddy/artifact/.../research
CLI=$BASE/llama.cpp-ref/build/bin/llama-mtmd-cli
M=Oumia-Omni-2B-Q4_K_M.gguf
MP=Oumia-Omni-2B-mmproj-F16.gguf

# 看图问答（原生多模态）
$CLI -m "$M" --mmproj "$MP" --image 照片.jpg \
  -p "描述这张图片" -n 256 -c 2048 --image-max-tokens 512 -t 4

# 纯文本对话（用 llama-cli 即可）
$BASE/llama.cpp-ref/build/bin/llama-cli -m "$M" \
  -p "帮我写一封请假邮件" -n 256 -c 2048 -t 5
```

## 实测

| 项 | 数值 |
|---|---|
| 本机（AVX-512, 5线程）生成 | **24.97 t/s** |
| 本机 Prompt 处理 | 239 t/s |
| 手机（骁龙4 Gen1）估算 | ~7-10 t/s |
| 看图验证 | ✅ 识别红圆/蓝框/文字，走五步流程 |
| 人设验证 | ✅ 自报 Oumia-Omni 全能助手 |

> 速度为本机 AVX-512 数据；手机 ARM 带宽低，实际约 7-10 t/s。2B 是全能+识图+手机兼顾的甜点档。

## 内存提示

看图时主模型 1.1G + mmproj 782M + 视觉 token 缓存，本机实测用 `-c 2048 --image-max-tokens 512 -t 4` 稳定（更大上下文会 OOM）。手机端同理，建议小上下文。
