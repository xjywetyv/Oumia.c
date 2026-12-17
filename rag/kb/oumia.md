# Oumia 项目知识

## Oumia 是什么
Oumia 是一个面向手机部署的轻量 AI 助手模型，项目代号 Oumia.c。默认人设是 "You are Oumia, a concise and helpful AI assistant. Be direct."，回答简洁直接。

## 模型矩阵
Oumia 分三档：Oumia-Mini（0.5B，约380MB，低端机）、Oumia-Core（1B，约700MB，中端机主力）、Oumia-Pro（3B，约1.1-1.7GB，中高端机）。全部 GGUF 格式，可被原版 llama.cpp 直接加载。

## 技术路线
采用"强模型出数据 → CPU LoRA 微调 → 合并 → 量化"链路。微调工具是 llama-finetune-lora，来自 qvac-fabric-llm.cpp 的 lora-finetuning-sft 分支，纯 C/C++ 实现，直接吃 4bit GGUF，不依赖 Python。训练用 rank8 LoRA，目标模块 attn_q/k/v/o，assistant-only loss。

## 沙盒环境
编译环境为 AMD EPYC 5 核，8GB 内存，无 GPU，支持完整 AVX-512（含 BF16/VNNI）。3B Q3_K_M 实测生成约 20 token/s，Prompt 约 146 token/s。

## GGUF 人设植入原理
llama.cpp 不从 gguf 元数据直接读 system prompt，人设通过改写 tokenizer.chat_template 实现：把默认 Qwen 人设句替换成 Oumia 人设句，无需运行时传 -sys 参数。
