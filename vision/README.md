# Oumia-Vision · 能看图的 Oumia

基于 llama.cpp 多模态（mtmd）源码二改，双视觉底座融合：**Qwen2.5-VL-3B**（主力，精度高）+ **Moondream2**（轻量，手机友好）。看图问答自动走 Oumia 五步思考流程。

## 二改内容

`mtmd-cli-oumia.patch`：改 `tools/mtmd/mtmd-cli.cpp`，当用户未传 `-sys` 时自动注入 Oumia 五步流程作为默认 system prompt。打补丁后重新编译 `llama-mtmd-cli` 即生效。

```bash
# 应用二改
cd llama.cpp/tools/mtmd
patch mtmd-cli.cpp < mtmd-cli-oumia.patch
cd ../..
cmake --build build --target llama-mtmd-cli -j5
```

## 双底座

| 底座 | 主模型 | 视觉投影器 | 体积 | 场景 |
|---|---|---|---|---|
| Qwen2.5-VL-3B (qwen) | Q4_K_M ~1.8G | mmproj-BF16 ~1.3G | ~3.1G | 主力，看图+OCR 强，走五步流程 |
| Moondream2 (moondream) | Q4_K_M ~877M | mmproj-F16 ~868M | ~1.7G | 轻量，手机友好，快速看图 |

## 用法

```bash
# Qwen-VL 主力（自动走五步流程）
./oumia-vision.sh 图片.jpg "描述这张图" qwen

# Moondream 轻量（手机档）
./oumia-vision.sh 图片.jpg "图里有什么" moondream
```

## 关键参数（本机 8GB 避 OOM）

脚本已内置实测参数：
- Qwen: `-c 2048 --image-max-tokens 512 -t 4`
- Moondream: `-c 1024 --image-max-tokens 256 -t 4`

默认参数会 OOM（EXIT=137），必须降上下文 + 限视觉 token。

## 验证结果

测试图（红圆+蓝框+文字）：
- Qwen-VL：准确识别红圆、蓝框、英文文字，且按五步流程输出
- Moondream：识别圆形、方形、文字（颜色判断略弱，符合轻量定位）

## 模型下载

- Qwen2.5-VL: https://huggingface.co/unsloth/Qwen2.5-VL-3B-Instruct-GGUF
- Moondream2: https://huggingface.co/ggml-org/moondream2-20250414-GGUF

## 与 RAG 结合

看图后如需查知识库，可把 `rag/` 的检索结果作为额外上下文传给 `-p`。文本模型（Oumia-Code / Oumia-Thinking）与视觉底座互补：视觉负责"看懂图"，文本+RAG 负责"深度问答"。
