#!/usr/bin/env bash
# 下载即用：自动下载 Oumia 模型 + 启动 Agent
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/bin"
MODEL="$ROOT/models/oumia-3b-q3_k_m.gguf"
HF="https://huggingface.co/x2jy/Oumia.c/resolve/main/oumia-3b-q3_k_m.gguf"

export LD_LIBRARY_PATH="$BIN:${LD_LIBRARY_PATH:-}"

bash "$(dirname "$0")/link-libs.sh"

if [ ! -s "$MODEL" ]; then
    echo "[↓] 首次运行，下载 Oumia-3B 模型 (1.7G)..."
    mkdir -p "$(dirname "$MODEL")"
    curl -L --progress-bar -o "$MODEL" "$HF"
fi

echo "[✓] 模型就绪: $MODEL"
exec "$BIN/agent-c-cli" -m "$MODEL" -t 4 --max-steps 8 "$@"
