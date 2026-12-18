#!/usr/bin/env bash
# 创建 SONAME 软链（GitHub 不存软链，首次运行补齐）
BIN="$(cd "$(dirname "$0")/../bin" && pwd)"
for spec in "llama:1" "ggml:1" "ggml-base:1" "ggml-cpu:1"; do
    name="${spec%%:*}"; maj="${spec##*:}"
    real=$(ls "$BIN/lib${name}.so.${maj}."* 2>/dev/null | head -1)
    [ -z "$real" ] && real=$(ls "$BIN/lib${name}.so."* 2>/dev/null | head -1)
    if [ -n "$real" ]; then
        base=$(basename "$real")
        [ -e "$BIN/lib${name}.so.${maj}" ] || ln -sf "$base" "$BIN/lib${name}.so.${maj}"
        [ -e "$BIN/lib${name}.so" ] || ln -sf "$base" "$BIN/lib${name}.so"
    fi
done
