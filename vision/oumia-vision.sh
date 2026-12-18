#!/bin/sh
# Oumia-Vision 统一入口：看图问答（二改自 llama.cpp mtmd-cli）
# 用法: ./oumia-vision.sh <图片路径> <问题> [底座: qwen|moondream]
# 底座默认 qwen（精度高），moondream 轻量（手机友好）

IMG="$1"
QUESTION="$2"
BACKEND="${3:-qwen}"
DIR=$(dirname "$0")
BASE="${OUMIA_BASE:-/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research}"
CLI="${OUMIA_CLI:-$BASE/llama.cpp-ref/build/bin/llama-mtmd-cli}"

if [ -z "$IMG" ] || [ -z "$QUESTION" ]; then
    echo "用法: $0 <图片路径> <问题> [qwen|moondream]" >&2
    exit 1
fi

# 降内存参数（本机 8GB 实测避 OOM）：小上下文 + 限制视觉 token + 4线程
case "$BACKEND" in
    qwen)
        MODEL="$OUMIA_QWEN_MODEL"
        MMPROJ="$OUMIA_QWEN_MMPROJ"
        [ -z "$MODEL" ] && MODEL="$BASE/models/Oumia-Vision-3B-Q4_K_M.gguf"
        [ -z "$MMPROJ" ] && MMPROJ="$BASE/models/Oumia-Vision-3B-mmproj-BF16.gguf"
        CTX=2048; MAXTOK=512; THREADS=4
        ;;
    moondream)
        MODEL="$OUMIA_MD_MODEL"
        MMPROJ="$OUMIA_MD_MMPROJ"
        [ -z "$MODEL" ] && MODEL="$BASE/models/Oumia-VisionLite-0.5B-Q4_K_M.gguf"
        [ -z "$MMPROJ" ] && MMPROJ="$BASE/models/Oumia-VisionLite-0.5B-mmproj-F16.gguf"
        CTX=1024; MAXTOK=256; THREADS=4
        ;;
    *)
        echo "未知底座: $BACKEND（可选 qwen | moondream）" >&2
        exit 1
        ;;
esac

# Oumia 五步流程 system（qwen 底座走定制版自动注入；moondream 用 -sys 显式传）
SYS='你是 Oumia，一个简洁高效的 AI 助手。回答前必须严格按以下五步流程思考：1. 分析用户输入 2. 明确用户要求 3. 固定工作目标 4. 思考方案 5. 开工。先思考再给答案。'

if [ "$BACKEND" = "moondream" ]; then
    exec "$CLI" -m "$MODEL" --mmproj "$MMPROJ" --image "$IMG" \
        -p "$QUESTION" -sys "$SYS" -n 120 -c "$CTX" \
        --image-max-tokens "$MAXTOK" --no-warmup -t "$THREADS"
else
    # qwen 底座：定制版 mtmd-cli 已内置 Oumia 五步流程 system
    exec "$CLI" -m "$MODEL" --mmproj "$MMPROJ" --image "$IMG" \
        -p "$QUESTION" -n 150 -c "$CTX" \
        --image-max-tokens "$MAXTOK" --no-warmup -t "$THREADS"
fi
