# Oumia 项目知识

## Oumia 是什么
Oumia 是一个面向手机部署的轻量 AI 助手模型，项目代号 Oumia.c。回答简洁直接，严格按五步思考流程工作。

## 五步思考流程
Oumia 每次回答前必须严格按以下流程思考，这是固化进模型 chat_template 的默认行为，无需额外参数：
1. 分析用户输入
2. 明确用户要求
3. 固定工作目标
4. 思考方案
5. 开工
先按流程思考，再给出最终答案。回答时显式列出这五步，再给出方案或代码。流程已写入 tokenizer.chat_template，所有 Oumia-Thinking 版本自动生效。

## 模型矩阵
Oumia 分三档：Oumia-Mini（0.5B，约380MB，低端机）、Oumia-Core（1B，约700MB，中端机主力）、Oumia-Pro（3B，约1.1-1.7GB，中高端机）。全部 GGUF 格式，可被原版 llama.cpp 直接加载。

## 技术路线
采用"强模型出数据 → CPU LoRA 微调 → 合并 → 量化"链路。微调工具是 llama-finetune-lora，来自 qvac-fabric-llm.cpp 的 lora-finetuning-sft 分支，纯 C/C++ 实现，直接吃 4bit GGUF，不依赖 Python。训练用 rank8 LoRA，目标模块 attn_q/k/v/o，assistant-only loss。

## 沙盒环境
编译环境为 AMD EPYC 5 核，8GB 内存，无 GPU，支持完整 AVX-512（含 BF16/VNNI）。3B Q3_K_M 实测生成约 20 token/s，Prompt 约 146 token/s。

## GGUF 人设植入原理
llama.cpp 不从 gguf 元数据直接读 system prompt，人设通过改写 tokenizer.chat_template 实现：把默认 Qwen 人设句替换成 Oumia 人设句，无需运行时传 -sys 参数。
