#!/usr/bin/env bash
# 按需下载 Oumia 模型矩阵 (从 x2jy/Oumia.c)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIR="$ROOT/models"
BASE="https://huggingface.co/x2jy/Oumia.c/resolve/main"
mkdir -p "$DIR"

declare -A M=(
  [base]="oumia-3b-q3_k_m.gguf"
  [code]="oumia-pro-q3_k_m.gguf"
  [thinking]="oumia-pro-thinking.gguf"
  [codemax3b]="codemax/Oumia-codemax-3B.gguf"
  [codemax4b]="codemax/Oumia-codemax-4B.gguf"
  [omni]="omni/Oumia-Omni-2B-Q4_K_M.gguf"
  [vision-vl]="vision/qwen2.5-vl-3b-q4_k_m.gguf"
  [vision-mmproj]="vision/mmproj-bf16.gguf"
  [vision-moondream]="vision/moondream2-q4_k_m.gguf"
  [vision-md-mmproj]="vision/moondream2-mmproj-f16.gguf"
)

k="${1:-base}"
if [ -z "${M[$k]+x}" ]; then
    echo "[!] 未知模型: $k" >&2
    echo "可选: ${!M[@]} | all" >&2
    exit 1
fi

fetch() {
    local rel="${M[$1]}" out="$DIR/$(basename "${M[$1]}")"
    if [ -s "$out" ]; then echo "[=] 已存在: $out"; return; fi
    echo "[↓] 下载 $1 -> $out"
    mkdir -p "$(dirname "$out")"
    curl -L --progress-bar -o "$out" "$BASE/$rel"
}

if [ "$k" = "all" ]; then for x in "${!M[@]}"; do fetch "$x"; done; else fetch "$k"; fi
echo "[✓] 完成"
