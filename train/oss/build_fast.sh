#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
BIN=${OM_BIN:-/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin}
FP16="$HERE/qwen2.5-coder-3b-instruct-fp16.gguf"
IMX="$HERE/imatrix-fp16.dat"
PROT="$HERE/types-protect.txt"

# Q4_0 主体（反量化最简单，任何 CPU 都快）+ attention 保 Q4_K + output Q6_K + embd Q5_K
$BIN/llama-quantize --tensor-type-file "$PROT" \
  --output-tensor-type q6_k --token-embedding-type q5_k \
  "$FP16" "$HERE/fast-q4.gguf" Q4_0

python3 "$HERE/../codemax2/build_codemax2.py" "$HERE/fast-q4.gguf" "${1:-$HERE/../Oumia-codemax2-3B.gguf}"
