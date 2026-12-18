#!/bin/sh
# Oumia-CodeMax Agent：本地 Agent 编排层
#   codemax 当大脑（code + 五步流程），需要看图时调用 Oumia-Vision(Qwen-VL) 当眼睛
# 用法:
#   ./codemax-agent.sh "问题"                         纯文本，用 4B
#   ./codemax-agent.sh "问题" --model 3b              纯文本，用手机版 3B
#   ./codemax-agent.sh "图里有什么" --image 图.jpg     看图：先 VL 描述，再 codemax 决策
#   ./codemax-agent.sh "代码题" --model 3b --ctx 2048

set -e
DIR=$(dirname "$0")
BASE="${OUMIA_BASE:-/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research}"
ROOT="$(cd "$DIR/.." && pwd)"
CLI="${OUMIA_CLI:-$BASE/llama.cpp-ref/build/bin/llama-cli}"
VISION="$ROOT/vision/oumia-vision.sh"

QUESTION="$1"; shift || true
MODEL_SIZE="4b"
IMAGE=""
CTX=""
THREADS="${OUMIA_THREADS:-5}"

while [ $# -gt 0 ]; do
    case "$1" in
        --model) MODEL_SIZE="$2"; shift 2 ;;
        --image) IMAGE="$2"; shift 2 ;;
        --ctx)   CTX="$2"; shift 2 ;;
        --threads) THREADS="$2"; shift 2 ;;
        *) shift ;;
    esac
done

if [ -z "$QUESTION" ]; then
    echo "用法: $0 \"问题\" [--model 3b|4b] [--image 图.jpg] [--ctx N] [--threads N]" >&2
    exit 1
fi

case "$MODEL_SIZE" in
    3b|3B) MODEL="$ROOT/Oumia-codemax-3B.gguf"; [ -z "$CTX" ] && CTX=2048 ;;
    *)     MODEL="$ROOT/Oumia-codemax-4B.gguf"; [ -z "$CTX" ] && CTX=4096 ;;
esac

# ---- 视觉分支：Oumia-VL 当眼睛，产出图片描述 ----
if [ -n "$IMAGE" ]; then
    echo "[Agent] 检测到图片，调用 Oumia-Vision 看图..." >&2
    DESC=$(OUMIA_BASE="$BASE" "$VISION" "$IMAGE" "详细描述这张图片：物体、颜色、文字、场景、关系" qwen 2>/dev/null \
        | tr '\r' '\n' | grep -vE '^\s*$|^>|^  /|available commands|stop or exit|regen|clear the chat|adding a text|Prompt:|Exiting|generation time|eval time|Loading model|llama_' \
        | tail -30)
    if [ -n "$DESC" ]; then
        QUESTION="【视觉助手提供的图片描述】
$DESC

【用户问题】
$QUESTION

请结合上面的图片描述回答用户问题。"
        echo "[Agent] 已获取图片描述，交给 codemax 决策。" >&2
    else
        echo "[Agent] 看图失败，仅凭问题文本回答。" >&2
    fi
fi

# ---- 大脑分支：codemax 推理（code + 五步流程已固化进模板）----
echo "[Agent] codemax-$MODEL_SIZE 推理中..." >&2
exec "$CLI" -m "$MODEL" -p "$QUESTION" -n 512 -c "$CTX" -t "$THREADS" \
    --no-warmup --single-turn 2>/dev/null
