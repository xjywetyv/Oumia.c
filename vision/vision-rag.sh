#!/bin/sh
# Oumia-Vision + RAG：看图描述 -> 检索知识库 -> 带图带资料深度问答
# 用法: ./vision-rag.sh <图片> <问题> [qwen|moondream]

IMG="$1"
QUESTION="$2"
BACKEND="${3:-qwen}"
DIR=$(dirname "$0")
RAG_DIR="$DIR/../rag"
BASE="${OUMIA_BASE:-/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research}"

if [ -z "$IMG" ] || [ -z "$QUESTION" ]; then
    echo "用法: $0 <图片> <问题> [qwen|moondream]" >&2
    exit 1
fi

# 1. 检索知识库（关键词来自问题）
CONTEXT=$("$RAG_DIR/rag_search" "$RAG_DIR/index.jsonl" "$QUESTION" 2)

# 2. 组装：问题 + 参考资料（图片由 CLI 单独传入）
if [ -n "$CONTEXT" ]; then
    PROMPT="结合图片回答：${QUESTION}

参考资料：
${CONTEXT}

若资料与图片无关，基于图片内容回答。"
else
    PROMPT="结合图片回答：${QUESTION}"
fi

# 3. 调用统一看图入口
exec "$DIR/oumia-vision.sh" "$IMG" "$PROMPT" "$BACKEND"
