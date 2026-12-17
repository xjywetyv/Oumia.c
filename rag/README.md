# Oumia RAG · 轻量知识外挂

零 Python 依赖（手机端）、BM25 检索的知识增强方案。与微调权重互补：微调固化能力，RAG 提供可随时更新的外部知识。

## 组成

- `build_index.py`：PC 端离线构建索引，把 `kb/*.md` 切成知识块（仅构建时用 Python）
- `rag_search.c`：纯 C BM25 检索器，手机端编译使用，零依赖
- `rag_chat.sh`：检索 → 注入 prompt → llama-cli 推理的完整链路
- `kb/`：知识库，Markdown 格式，`## 标题` 分块，随时增改

## 用法

```sh
# 1. 构建索引（PC 端，知识库变动后重跑）
python3 build_index.py kb/ index.jsonl

# 2. 编译检索器（手机端用交叉编译器）
gcc -O2 -o rag_search rag_search.c -lm

# 3. 问答
./rag_chat.sh "Oumia 有哪些型号？"

# 或直接检索
./rag_search index.jsonl "手机部署 模型多大" 3
```

## 与微调的关系

| | 微调进权重 | RAG 外挂 |
|---|---|---|
| 知识更新 | 需重训（小时级） | 改 md 重建索引（秒级） |
| 知识类型 | 能力/风格/固定知识 | 事实/文档/动态数据 |
| 手机存储 | 固化在模型里 | 额外索引文件（小） |
| 依赖 | 无 | 检索器（几十 KB） |

推荐组合：把稳定的能力（代码、推理、人设）微调进权重，把易变的事实（产品参数、文档、最新信息）放 RAG。
