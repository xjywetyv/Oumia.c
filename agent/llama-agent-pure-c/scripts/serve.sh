#!/usr/bin/env bash
# 下载即用：启动 Agent API + 调试盘
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/bin"
MODEL="$ROOT/models/oumia-3b-q3_k_m.gguf"
PORT="${1:-8080}"
HF="https://huggingface.co/x2jy/Oumia.c/resolve/main/oumia-3b-q3_k_m.gguf"

export LD_LIBRARY_PATH="$BIN:${LD_LIBRARY_PATH:-}"

bash "$(dirname "$0")/link-libs.sh"

if [ ! -s "$MODEL" ]; then
    echo "[↓] 下载 Oumia-3B 模型 (1.7G)..."
    mkdir -p "$(dirname "$MODEL")"
    curl -L --progress-bar -o "$MODEL" "$HF"
fi

echo "[✓] 调试盘: http://localhost:$PORT/"
echo "[✓] API:    http://localhost:$PORT/v1/chat/completions"
cd "$BIN"
exec "$BIN/agent-c-server" -m "$MODEL" -p "$PORT" -t 4
