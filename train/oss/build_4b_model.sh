#!/usr/bin/env bash
# 产出 4B 模型：合并 LoRA -> 量化(保护张量) -> 注入 27 参数模板 -> 写真实 90K 上下文
# 用法: build_4b_model.sh <adapter.gguf> <output.gguf> <version>
set -euo pipefail
cd /workspace/Oumia.c
BIN=/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin
ADAPTER=$1
OUT=$2
VER=$3
BASE=train/oss/qwen3-4b-instruct-2507-q4_k_m.gguf

$BIN/llama-export-lora -m "$BASE" --lora "$ADAPTER" -o train/oss/q4b-merged.gguf
$BIN/llama-quantize --allow-requantize \
  --tensor-type-file train/oss/types-protect.txt \
  --output-tensor-type q6_k --token-embedding-type q5_k \
  train/oss/q4b-merged.gguf train/oss/q4b-quant.gguf Q4_K_M

OUMIA_VERSION="$VER" python3 -c "
import sys; sys.path.insert(0,'codemax2')
import build_codemax2 as B
tpl = B.build_template()
open('codemax2/codemax2-4b.jinja','w',encoding='utf-8').write(tpl)
B.rewrite_gguf('train/oss/q4b-quant.gguf','train/oss/q4b-tpl.gguf',tpl)
"
OUMIA_VERSION="$VER" OUMIA_ARCH=qwen3 OUMIA_YARN=0 OUMIA_CTX=92160 OUMIA_ORIG_CTX=262144 \
  python3 codemax2/build_longctx.py train/oss/q4b-tpl.gguf "$OUT"
echo "4B model ready: $OUT"
