# llama.cpp Agent · 纯 C 版（下载即用）

> **零 C++ 依赖的 Agent 框架**：核心引擎、JSON、工具集、HTTP 服务全部纯 C 实现，SIMD 加速 JSON 扫描。
> 原生适配 [Oumia 模型矩阵](https://github.com/xjywetyv/Oumia.c)。AI 能自主调用工具执行真实指令。

---

## 一、30 秒跑起来

```bash
cd agent/llama-agent-pure-c

# 推荐：智能快速入口（常驻守护 + 热调用）
./scripts/ask.sh "what time is it? use a tool"
./scripts/ask.sh --status      # 查看守护进程
./scripts/ask.sh --stop        # 停止守护进程

# 其他入口
./scripts/bootstrap.sh "..."   # 单次独立运行（每次冷启动）
./scripts/serve.sh             # Web 调试盘 + API，打开 http://localhost:8080/
```

首次运行自动下载模型并启动常驻守护进程（约 20s）。之后**每次调用走热路径，约 5s**（不是每次都重载 1.7G 模型）。预编译二进制 + 动态库已包含在 `bin/`，**无需编译**。

> **为什么用 ask.sh**：直接跑 `agent-c-cli` 每次都是新进程，要重新加载模型 + 重建计算图，单次约 45s。`ask.sh` 自动拉起一个常驻 `agent-c-server`，并对固定的 system 提示词做 **KV cache 前缀复用**——模型只加载一次、system 提示词只 prefill 一次，后续所有调用复用。首次 ~23s，之后稳定 ~5s（快一个数量级）。

---

## 二、为什么是纯 C

| 层 | 实现 | 依赖 |
|---|---|---|
| JSON 解析/生成 | `json.c` 手写 | 纯 C + SSE2 intrinsics |
| Agent 引擎 | `agent.c` 直接调 `llama.h` C API | 纯 C |
| 工具集（15个） | `tools.c` | 纯 C |
| HTTP 服务 + SSE | `server.c` 手写 socket | 纯 C (POSIX) |
| CLI | `main.c` | 纯 C |

**验证**：`libagent-c-core.a` 里 0 个 `std::` 符号——Agent 代码是真正的纯 C。
底层 `llama.cpp` 是 C++ 实现（提供 C API），所以运行时仍会链接 `libllama.so`（ unavoidable）；但 Agent 框架本身零 C++ 依赖，方便移植到移动端、静态链接、嵌入式场景。

**SIMD 加速落点**：`json.c` 的空白扫描用 SSE2 `_mm_cmpeq_epi8` + `_mm_movemask_epi8` 批量跳过空白（x86-64 基线保证支持），有标量回退。
> 说明：矩阵乘等推理热点在 ggml 里已是手写 AVX512 汇编；Agent 层是逻辑/IO 密集，整段塞汇编收益极低，故 SIMD 只用在能真受益的 JSON 扫描。

---

## 三、实测（Oumia-3B-Q3_K_M，5线程 AVX512）

```
任务: what time is it? use a tool
💭 思考: To determine the current time, I should use the get_time tool.
🔧 调用: get_time({"timeout":10})
📋 结果: 2026-12-18 21:54:54 CST
💭 思考: The current time is 2026-12-18 21:54:54 CST.
✅ 答案: The current time is 2026-12-18 21:54:54 CST.
```

- Agent 工具调用闭环：✅ 2 步收敛
- GBNF grammar 协议：✅ 输出严格 JSON，完全兼容 Oumia
- API `/v1/chat/completions`：✅ 标准 OpenAI 格式 + `agent.trajectory`
- 静态库 `std::` 符号数：**0**

### 速度优化（本轮）

| 方式 | 单次耗时 | 说明 |
|---|---|---|
| `agent-c-cli` 单次指令 | ~45s | 每次新进程，重载模型 + 重建计算图 + 全量 prefill |
| `ask.sh` 首次（含加载） | ~23s | KV 前缀复用：system 提示词只 prefill 一次 |
| `ask.sh` 后续热调用 | **~5s** | daemon 常驻 + system KV 复用，只 decode 增量 |

优化手段：
1. **修复 double-free**：`agent_run` 交出 trajectory 所有权后重建 `a->steps`，server 连续请求不再崩溃（此前第 2 次请求必崩）。
2. **KV cache 前缀复用**：system 提示词（工具描述+规则+示例，约 610 token）固定不变，首次 decode 后保留其 KV，后续 step / 请求用 `llama_memory_seq_rm(mem,0,n_sys,-1)` 清掉增量部分、复用前缀，只 prefill 新的 TASK/HISTORY。Step2 从 20s → 1.9s。
3. **常驻守护 + 瘦客户端**：`ask.sh` 自动管理 daemon，首次加载后所有调用走 HTTP 热路径。

用 `AGENT_PROF=1` 可查看各阶段耗时分解（默认关闭，零开销）。

---

## 四、内置工具（16个）

| 工具 | 参数 | 功能 |
|---|---|---|
| `shell` | `command` | 执行 shell 命令 |
| `skill` | `name` | 按名加载技能完整指令（省略 name 则列出技能） |
| `read_file` / `write_file` | `path` / `path,content` | 读写文件（限 /workspace） |
| `list_dir` | `path,max` | 列目录 |
| `search_files` | `pattern,path,max` | glob 文件名搜索 |
| `grep` | `pattern,path,ext,max` | 内容搜索 |
| `run_python` | `code` | 执行 Python |
| `http_get` | `url,timeout` | HTTP GET |
| `hash` | `path\|text,algo` | md5/sha256 |
| `env` | `name` | 查询环境变量 |
| `git_status` | `path` | git 状态+日志 |
| `json_parse` | `text,key` | JSON 解析/提取 |
| `system_info` | — | 系统信息 |
| `calculate` | `expression` | 表达式计算 |
| `get_time` | — | 当前时间 |

新增工具：在 `src/tools.c` 的 `reg_init()` 里加一行 `ADD(...)`，实现函数签名 `tresult fn(const char * args_json)`。

---

## 五、API 端点

```bash
curl -X POST http://localhost:8080/v1/chat/completions \
  -H "Content-Type: application/json" \
  -d '{"messages":[{"role":"user","content":"what time is it?"}]}'
# 加 "stream":true 得到 SSE 实时轨迹

curl http://localhost:8080/health        # 健康检查（runtime: pure-c）
curl http://localhost:8080/v1/tools      # 工具清单
curl http://localhost:8080/api/stats     # 统计
curl http://localhost:8080/api/events    # SSE 实时事件流

# 技能（DSH SKILL.md 格式）
curl http://localhost:8080/v1/skills                          # 列出已装技能
curl http://localhost:8080/v1/skills/code-review              # 读某技能正文
curl -X POST http://localhost:8080/v1/skills/install -H "Content-Type: application/json" \
  -d '{"name":"my-skill","content":"---\nname: my-skill\ndescription: 何时使用...\n---\n# 指令"}'   # 安装
curl -X POST http://localhost:8080/v1/skills/remove -H "Content-Type: application/json" \
  -d '{"name":"my-skill"}'                                    # 卸载
```

调试盘：`http://localhost:8080/`（深色响应式，实时渲染思考→调用→结果→答案）

### 技能系统（标准 DSH SKILL.md 格式）

支持 [DeepSeek Harness 的 SKILL 规范](https://dshdocs.com/faqs/what-is-a-skill-in-deepseek-harness)：一个技能就是带 YAML frontmatter 的 Markdown 文件，两种形态：

```
skills/<name>/SKILL.md    # 目录包（推荐，可带 references/ scripts/ assets/）
skills/<name>.md          # 扁平文件
```

**frontmatter 规则**（首行 `---`，到下一个 `---`）：
| 字段 | 必填 | 说明 |
|---|---|---|
| `name` | ✅ | 小写 kebab-case：`^[a-z0-9]+(-[a-z0-9]+)*$` |
| `description` | ✅ | 非空；模型据此判断何时加载 |
| `whenToUse` | 否 | 额外触发说明 |
| `metadata` | 否 | 任意映射（version/source） |
| `disable-model-invocation` | 否 | `true` 时模型不会自动加载 |
| `user-invocable` | 否 | 是否出现在用户命令面板 |

catalog（所有技能的 name+description）在会话开始时注入 system prompt；模型需要时用 `skill` 工具按名加载正文，正文以 `<skill_content>` 包裹返回。无效技能会被静默跳过（name 不合法 / description 为空 / YAML 错误）。

技能目录默认 `./skills`,可用环境变量 `DSH_SKILLS_DIR` 覆盖。随包附带 `code-review`、`summarize` 两个标准示例。UI 左侧栏可图形化安装/卸载/查看技能。

### 控制台 UI（纯 C 渲染）

`http://localhost:8080/` 的控制台页面本身就是 **C 程序渲染出来的**——HTML 被切成 HEAD/BODY/SCRIPT 三段 C 字符串数组（`src/ui/page_data.h`），服务端 `oumia_page_render()` 逐字节拼出完整页面吐给浏览器，无任何静态 HTML 文件依赖。

页面视觉（微斜科技风、内嵌 woff2 字体、全中文、三栏布局、手机适配）来自一份独立的 C 页面项目，已整合进本仓库并改造为**真实可用**：

- **全部占位已清除**：无假会话、假文件、假终端、假模式按钮——所有内容来自真实 API
- 左侧栏 = 技能面板：从 `/v1/skills` 加载，可安装（粘贴 DSH SKILL.md）、卸载、查看详情
- 输入框发送 → `fetch POST /v1/chat/completions` (`stream:true`)
- SSE 事件实时渲染：思考 `.think` → 工具调用 `.tool`（含参数）→ 结果 → 答案 `.lead`
- 右侧"运行轨迹"时间线同步记录每步事件；"技能详情"显示 frontmatter + 正文
- 顶部/欢迎区从 `/health` 拉取真实工具数/技能数/运行时信息

浏览器端到端实测通过（零 JS 错误，技能安装/详情/对话全链路）。要改页面内容，改 `src/ui/` 后重新生成 `page_data.h` 即可。

---

## 六、直接用二进制

```bash
export LD_LIBRARY_PATH=$PWD/bin:$LD_LIBRARY_PATH

# 单次指令
./bin/agent-c-cli -m models/oumia-3b-q3_k_m.gguf -t 4 "list the files in /workspace"

# 交互模式
./bin/agent-c-cli -m models/oumia-3b-q3_k_m.gguf -t 4 -i

# 参数
-t N              线程数（手机/小核用 4）
--max-steps N     最多工具步数（默认8）
--temp F          温度（默认0.2）
--no-grammar      关闭 grammar（不推荐）
-q                静默模式
```

---

## 七、从源码编译

需要 llama.cpp 源码树（含 `include/llama.h` 和编译好的 libllama）：

```bash
# 把 src/ 放到 llama.cpp/tools/agent-c/
cd /path/to/llama.cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DGGML_NATIVE=ON -DGGML_LTO=ON
cmake --build build -j --target agent-c-cli agent-c-server
```

`src/CMakeLists.txt` 只链接 `llama`（C API），不依赖 `llama-common`/`cpp-httplib`。`skills.c/.h` 是纯 C 技能加载器；`src/ui/` 是纯 C 页面渲染模块（含内嵌页面数据的 `page_data.h`），一并放入即可；`server.c` 用 `open_memstream` 把页面渲染到内存后发送，因此需要 glibc/Linux（非 Windows）。技能目录 `skills/` 需随程序一起部署（`DSH_SKILLS_DIR` 可覆盖路径）。

---

## 八、Oumia 模型适配

原生适配 [Oumia 矩阵](https://github.com/xjywetyv/Oumia.c)（qwen2/qwen3/qwen3vl GGUF）：

```bash
./scripts/fetch-model.sh base         # 通用版 3B（默认）
./scripts/fetch-model.sh thinking     # 五步思考版
./scripts/fetch-model.sh code         # 代码版
./scripts/fetch-model.sh codemax3b    # Agent 大脑
./scripts/fetch-model.sh all          # 全部
```

Vision/Omni 多模态模型需 mmproj 投影器（本包 fetch 脚本已含 vision 的 mmproj），看图走 `llama-mtmd-cli`。Agent 自动工具调用为纯文本协议。

---

## 九、运行要求与安全

- **系统**：Linux x86-64（Ubuntu 22.04 编译，glibc 2.35+），需 AVX512（`-march=native`）
- **模型**：脚本自动下载，或 `LLAMA_MODEL` 指定路径
- **安全**：`shell` 工具有真实执行权限，路径工具限 `/workspace`；仅本地/可信环境使用，对外暴露需加鉴权+白名单
- **串行**：API 单实例串行（大模型推理特性）

---

*纯 C 核心 · SIMD JSON 扫描 · 零 C++ 依赖 · 原生适配 Oumia · 下载即用*
