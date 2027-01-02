#!/usr/bin/env bash
# 4B 第二版增量续训（基于第一版 adapter），前台运行
set -o pipefail
cd /workspace/Oumia.c
exec /root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/lora-llama/build/bin/llama-finetune-lora \
  -m train/oss/qwen3-4b-instruct-2507-q4_k_m.gguf \
  -f train/oss/v2-4b.jsonl \
  --lora train/oss/Oumia-4B-Unified-LoRA.gguf \
  --chat-template train/chatml.jinja \
  --assistant-loss-only \
  --lora-modules "attn_q,attn_k,attn_v,attn_o" \
  --num-epochs 1 --learning-rate 1e-4 \
  -c 768 -b 768 -ub 128 -t 5 -fa off \
  --checkpoint-save-steps 40 \
  --checkpoint-save-dir /workspace/Oumia.c/train/oss/ckpt-v2 \
  --auto-resume \
  --output-adapter train/oss/Oumia-4B-V2-LoRA.gguf 2>&1 | tee /tmp/v2-4b.log
