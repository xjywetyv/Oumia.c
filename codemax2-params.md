# Oumia-codemax2-3B · 可调参数说明

基于 `Oumia-codemax-3B`（Qwen2.5-3B 代码微调底座）改造的**全能模型**，把一组行为参数做进 `chat_template` 的 Jinja 变量，默认值固化、运行时可覆盖——不用重训，改参数即换行为。

## 参数表

| 参数 | 类型 | 默认值 | 作用 |
|---|---|---|---|
| `oum_persona` | string | Oumia-CodeMax2 全能助手人设 | 覆盖人设定位 |
| `oum_thinking` | bool | `true` | 五步思考流程开关 |
| `oum_style` | string | `concise` | 详略：`brief` / `concise` / `detailed` |
| `oum_code` | bool | `false` | 代码倾向（默认关=全能，开=偏 codemax） |
| `oum_agent` | bool | `true` | Agent/看图描述规范开关 |
| `oum_format` | string | 纯文本、禁 Markdown/LaTeX | 输出格式约束 |

**默认即全能**：对话/写作/计算/推理/识图 + 五步流程 + 纯文本输出（禁 `**`/`$$`/`\times`，直接解决前端不渲染符号的问题）。

## 运行时覆盖

llama.cpp CLI：
```bash
llama-cli -m Oumia-codemax2-3B.gguf \
  --chat-template-kwargs '{"oum_thinking":false,"oum_style":"brief","oum_code":true}' \
  -p "用C++写快速排序"
```

llama-server / HTTP API（`chat_template_kwargs` 字段）：
```json
{
  "messages": [{"role": "user", "content": "..."}],
  "chat_template_kwargs": {"oum_thinking": false, "oum_style": "detailed"}
}
```

## 常用预设

| 场景 | kwargs |
|---|---|
| 默认全能 | `{}` |
| 极简快答 | `{"oum_style":"brief","oum_thinking":false}` |
| 代码模式 | `{"oum_code":true,"oum_thinking":true}` |
| 详尽推导 | `{"oum_style":"detailed"}` |
| 自定义人设 | `{"oum_persona":"你是..."}` |

## 实测

- 默认人设：自报「Oumia-CodeMax2，全能 AI 助手，对话/写作/计算/推理/看图识图」
- 禁 LaTeX 验证：数学题输出 `**`/`$$`/`\times` 全为 False
- kwargs 覆盖：切换 `oum_thinking/style/code` 无报错、行为随参数变化
- 本机 AVX-512：12.97 t/s 生成、148 t/s prompt（手机约 4-5 t/s）
