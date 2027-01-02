#!/usr/bin/env bash
# 4B 快速轻量训练（第一版），前台运行
set -o pipefail
cd /workspace/Oumia.c
exec /root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/lora-llama/build/bin/llama-finetune-lora \
  -m train/oss/qwen3-4b-instruct-2507-q4_k_m.gguf \
  -f train/oss/quick-4b.jsonl \
  --chat-template train/chatml.jinja \
  --assistant-loss-only \
  --lora-rank 8 --lora-alpha 16 \
  --lora-modules "attn_q,attn_k,attn_v,attn_o" \
  --num-epochs 1 --learning-rate 1.5e-4 \
  -c 768 -b 768 -ub 128 -t 5 -fa off \
  --output-adapter train/oss/Oumia-4B-Unified-LoRA.gguf 2>&1 | tee /tmp/quick-4b.log
