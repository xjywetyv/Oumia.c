#!/bin/sh
# Oumia RAG 问答：检索知识库 -> 注入 prompt -> llama-cli 推理
# 用法: ./rag_chat.sh "你的问题" [模型路径]
# 模型默认 ../Oumia-Code-3B-Q3_K_M.gguf

Q="$1"
MODEL="${2:-../Oumia-Code-3B-Q3_K_M.gguf}"
CLI="${LLAMA_CLI:-../../research/llama.cpp-ref/build/bin/llama-cli}"
DIR=$(dirname "$0")

if [ -z "$Q" ]; then
    echo "用法: $0 \"问题\" [模型路径]" >&2
    exit 1
fi

# 1. 检索相关知识（top 3）
CONTEXT=$("$DIR/rag_search" "$DIR/index.jsonl" "$Q" 3)

# 2. 组装 prompt：知识作为参考上下文
PROMPT="以下是参考资料，回答时优先依据它。若资料无关，用自己的知识回答。

--- 参考资料 ---
$CONTEXT
--- 资料结束 ---

问题：$Q"

# 3. 调用模型推理
"$CLI" -m "$MODEL" -p "$PROMPT" -n 256 --no-warmup --single-turn -t 5
