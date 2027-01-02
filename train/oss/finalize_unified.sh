#!/usr/bin/env bash
set -euo pipefail
cd /workspace/Oumia.c
BIN=/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin

# 1. 合并唯一统一 LoRA 到 F16 母版
$BIN/llama-export-lora -m train/oss/Unified-base-F16.gguf \
  --lora train/oss/Oumia-codemax2-Unified-LoRA.gguf \
  -o train/oss/Unified-F16.gguf

# 2. imatrix 校准量化（降 PPL）+ 关键张量保护
$BIN/llama-quantize --imatrix train/oss/imatrix-fp16.dat \
  --tensor-type-file train/oss/types-protect.txt \
  --output-tensor-type q6_k --token-embedding-type q5_k \
  train/oss/Unified-F16.gguf train/oss/Unified-Q4.gguf Q4_0

# 3. 注入 20 参数模板 + 时间关键词规则
python3 -c "
import sys; sys.path.insert(0,'codemax2')
import build_codemax2 as B
B.rewrite_gguf('train/oss/Unified-Q4.gguf','train/oss/Unified-tpl.gguf',
               open('codemax2/codemax2.jinja',encoding='utf-8').read())
"

# 4. 写入 128K YaRN 元数据
OUMIA_VERSION=Oumia-codemax2-3B \
  python3 codemax2/build_longctx.py train/oss/Unified-tpl.gguf Oumia-codemax2-3B.gguf

echo "unified model ready: Oumia-codemax2-3B.gguf"
