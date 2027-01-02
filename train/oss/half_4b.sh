#!/usr/bin/env bash
# 4B 分半交付编排（幂等）
#   half_4b.sh status  -> 只报告状态
#   half_4b.sh stage1  -> 半程：若 checkpoint>=250 且 P1 未产出，停训、出 P1、上架
#   half_4b.sh stage2  -> 完整：若最终 adapter 已产出且进程结束，出完整版、上架
set -uo pipefail
cd /workspace/Oumia.c
CKPT=train/oss/ckpt4b
ADAPTER=train/oss/Oumia-4B-Unified-LoRA.gguf
P1=Oumia-codemax2-4B-P1.gguf
FINAL=Oumia-codemax2-4B.gguf
LOG=/tmp/unified-4b.log

prog() { tail -c 400 "$LOG" 2>/dev/null | grep -o "data=[0-9]*/[0-9]*[^ ]* loss=[0-9.]*[^ ]* acc=[0-9.]*[^ ]*" | tail -1; }
running() { pgrep -x llama-finetune-lora >/dev/null; }

latest_step() {
  ls -d "$CKPT"/checkpoint_step_* 2>/dev/null | sed 's/.*checkpoint_step_//' | sort -n | tail -1
}

case "${1:-status}" in
  status)
    if running; then echo "RUNNING $(prog) step_ck=$(latest_step || echo 0)"; else
      if [ -f "$ADAPTER" ]; then echo "DONE adapter=$(du -h "$ADAPTER" | cut -f1)"; else echo "STOPPED_NO_ADAPTER $(prog) ck=$(latest_step || echo 0)"; fi
    fi ;;
  stage1)
    [ -f "$P1" ] && { echo "P1 already exists"; exit 0; }
    step=$(latest_step); [ -z "$step" ] && { echo "no checkpoint yet"; exit 1; }
    [ "$step" -lt 250 ] && { echo "checkpoint only at step $step, need >=250"; exit 1; }
    echo "using checkpoint_step_$step/model.gguf"
    pkill -x llama-finetune-lora || true; sleep 5
    pkill -9 -x llama-finetune-lora 2>/dev/null || true; sleep 2
    bash train/oss/build_4b_model.sh "$CKPT/checkpoint_step_$(printf '%08d' "$step")/model.gguf" "$P1" "Oumia-codemax2-4B-P1"
    ln -sf "/workspace/Oumia.c/$P1" "/workspace/Oumia-download/models/$P1"
    (cd /workspace/Oumia-download && python3 build.py && node /root/.codebuddy/skills/sites/scripts/publish.js --dir /workspace/Oumia-download --language static)
    echo "P1 published: $P1 (step $step)" ;;
  stage2)
    [ -f "$FINAL" ] && { echo "FINAL already exists"; exit 0; }
    if running; then echo "still training: $(prog)"; exit 1; fi
    [ -f "$ADAPTER" ] || { echo "final adapter missing"; exit 1; }
    bash train/oss/build_4b_model.sh "$ADAPTER" "$FINAL" "Oumia-codemax2-4B"
    ln -sf "/workspace/Oumia.c/$FINAL" "/workspace/Oumia-download/models/$FINAL"
    (cd /workspace/Oumia-download && python3 build.py && node /root/.codebuddy/skills/sites/scripts/publish.js --dir /workspace/Oumia-download --language static)
    echo "FINAL published: $FINAL" ;;
  *) echo "usage: half_4b.sh status|stage1|stage2" >&2; exit 1 ;;
esac
