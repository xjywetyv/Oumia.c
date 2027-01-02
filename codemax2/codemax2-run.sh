#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
BIN=${OM_BIN:-/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin/llama-cli}
MODEL=${OM_MODEL:-$HERE/../Oumia-codemax2-3B.gguf}
PRESET=${OM_PRESET:-phone}

if [ "${1:-}" = "--list" ]; then
  sed -n '1,200p' "$HERE/codemax2-params.md"
  exit 0
fi

case "$PRESET" in
  phone)    : "${OM_CTX:=2048}" "${OM_TEMP:=0.7}" "${OM_TOP_P:=0.9}" "${OM_THREADS:=4}" "${OM_THREADS_BATCH:=4}" "${OM_UBATCH_SIZE:=256}" ;;
  fast)     : "${OM_CTX:=2048}" "${OM_TEMP:=0.6}" "${OM_TOP_K:=20}" "${OM_THREADS:=8}" "${OM_FLASH_ATTN:=on}" ;;
  balanced) : "${OM_CTX:=4096}" "${OM_TEMP:=0.7}" "${OM_TOP_P:=0.9}" "${OM_THREADS:=8}" ;;
  code)
    : "${OM_CTX:=8192}" "${OM_TEMP:=0.2}" "${OM_TOP_P:=0.95}" "${OM_REPEAT_PENALTY:=1.08}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_code":true,"oum_thinking":true,"oum_style":"detailed"}'
    ;;
  reason)
    : "${OM_CTX:=8192}" "${OM_TEMP:=0.3}" "${OM_TOP_P:=0.9}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_thinking":true,"oum_style":"detailed","oum_strict":true}'
    ;;
  longctx)
    : "${OM_CTX:=131072}" "${OM_TEMP:=0.5}" "${OM_TOP_P:=0.9}" "${OM_THREADS:=8}" "${OM_THREADS_BATCH:=8}" "${OM_CACHE_TYPE_K:=q8_0}" "${OM_CACHE_TYPE_V:=q8_0}" "${OM_UBATCH_SIZE:=256}"
    [ "${OM_MODEL:-}" = "" ] && MODEL="$HERE/../Oumia-codemax2-3B-LongCtx.gguf"
    ;;
  longctx-phone)
    : "${OM_CTX:=32768}" "${OM_TEMP:=0.6}" "${OM_TOP_P:=0.9}" "${OM_THREADS:=4}" "${OM_THREADS_BATCH:=4}" "${OM_CACHE_TYPE_K:=q8_0}" "${OM_CACHE_TYPE_V:=q8_0}" "${OM_UBATCH_SIZE:=256}"
    [ "${OM_MODEL:-}" = "" ] && MODEL="$HERE/../Oumia-codemax2-3B-LongCtx.gguf"
    ;;
  think-off)
    : "${OM_TEMP:=0.7}" "${OM_TOP_P:=0.9}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_think":"off","enable_thinking":false,"thinking_budget":0}'
    ;;
  think-low)
    : "${OM_TEMP:=0.6}" "${OM_TOP_P:=0.9}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_think":"low","enable_thinking":true,"thinking_budget":512}'
    ;;
  think-medium)
    : "${OM_TEMP:=0.5}" "${OM_TOP_P:=0.9}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_think":"medium","enable_thinking":true,"thinking_budget":2048}'
    ;;
  think-high)
    : "${OM_TEMP:=0.3}" "${OM_TOP_P:=0.95}"
    [ -z "${OM_KWARGS:-}" ] && OM_KWARGS='{"oum_think":"high","enable_thinking":true,"thinking_budget":8192}'
    ;;
  *) echo "未知预设: $PRESET（phone|fast|balanced|code|reason|longctx|longctx-phone|think-off|think-low|think-medium|think-high）" >&2; exit 1 ;;
esac

declare -A MAP=(
  [CTX]=-c [TEMP]=--temp [TOP_P]=--top-p [TOP_K]=--top-k [MIN_P]=--min-p
  [TYPICAL]=--typical [REPEAT_PENALTY]=--repeat-penalty [REPEAT_LAST_N]=--repeat-last-n
  [MIROSTAT]=--mirostat [MIROSTAT_TAU]=--mirostat-ent [MIROSTAT_ETA]=--mirostat-lr
  [DRY_MULTIPLIER]=--dry-multiplier [XTC_PROBABILITY]=--xtc-probability
  [N_PREDICT]=-n [THREADS]=-t [THREADS_BATCH]=--threads-batch [BATCH_SIZE]=-b
  [UBATCH_SIZE]=-ub [GPU_LAYERS]=-ngl [CACHE_TYPE_K]=-ctk [CACHE_TYPE_V]=-ctv
  [FLASH_ATTN]=--flash-attn [KEEP]=--keep [PARALLEL]=-np [ROPE_SCALING]=--rope-scaling
  [SAMPLERS]=--samplers [GRAMMAR_FILE]=--grammar-file [KWARGS]=--chat-template-kwargs
)

ARGS=(-m "$MODEL" -st)
for k in "${!MAP[@]}"; do
  declare -n ref="OM_$k"
  if [ -n "${ref:-}" ]; then ARGS+=("${MAP[$k]}" "$ref"); fi
  unset -n ref
done

exec "$BIN" "${ARGS[@]}" "$@"
