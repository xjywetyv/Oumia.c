#!/usr/bin/env bash
# 从最新 checkpoint 续训 4B 统一 LoRA（--auto-resume），前台运行
set -o pipefail
cd /workspace/Oumia.c
exec /root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/lora-llama/build/bin/llama-finetune-lora \
  -m train/oss/qwen3-4b-instruct-2507-q4_k_m.gguf \
  -f train/oss/unified-4b.jsonl \
  --chat-template train/chatml.jinja \
  --assistant-loss-only \
  --lora-rank 16 --lora-alpha 32 \
  --lora-modules "attn_q,attn_k,attn_v,attn_o" \
  --num-epochs 1 --learning-rate 1.5e-4 \
  -c 1536 -b 1536 -ub 128 -t 5 -fa off \
  --checkpoint-save-steps 50 \
  --checkpoint-save-dir /workspace/Oumia.c/train/oss/ckpt4b \
  --auto-resume \
  --output-adapter train/oss/Oumia-4B-Unified-LoRA.gguf 2>&1 | tee /tmp/unified-4b.log
