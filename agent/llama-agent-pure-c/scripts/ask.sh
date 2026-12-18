#!/usr/bin/env bash
# 智能快速入口：常驻守护 + 热调用。首次加载一次，后续毫秒级响应。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/bin"
MODEL="${LLAMA_MODEL:-$ROOT/models/oumia-3b-q3_k_m.gguf}"
HF="https://huggingface.co/x2jy/Oumia.c/resolve/main/oumia-3b-q3_k_m.gguf"
PORT="${AGENT_PORT:-8090}"
PIDF="$ROOT/.agent-daemon.pid"
LOG="$ROOT/.agent-daemon.log"
BASE="http://localhost:$PORT"

export LD_LIBRARY_PATH="$BIN:${LD_LIBRARY_PATH:-}"
bash "$(dirname "$0")/link-libs.sh" >/dev/null 2>&1 || true

if [ $# -eq 0 ]; then
    echo "用法: $0 \"指令\"  |  $0 --stop  |  $0 --status" >&2
    exit 1
fi

alive() { curl -s --max-time 2 "$BASE/health" 2>/dev/null | grep -q '"status":"ok"'; }

case "$1" in
  --stop)
    if [ -f "$PIDF" ]; then
      kill "$(cat "$PIDF")" 2>/dev/null || true
      rm -f "$PIDF"
      echo "[✓] 守护进程已停止"
    else
      echo "[=] 无运行中的守护进程"
    fi
    exit 0 ;;
  --status)
    if alive; then
      echo "[✓] 守护进程运行中 (:$PORT)"
      curl -s --max-time 2 "$BASE/health"; echo
    else
      echo "[=] 守护进程未运行"
    fi
    exit 0 ;;
esac

# 确保模型存在
if [ ! -s "$MODEL" ]; then
    echo "[↓] 首次运行，下载 Oumia-3B 模型 (1.7G)..."
    mkdir -p "$(dirname "$MODEL")"
    curl -L --progress-bar -o "$MODEL" "$HF"
fi

# 确保守护进程常驻
if ! alive; then
    echo "[*] 启动常驻守护进程 (首次加载模型约 40s，之后所有调用都是热路径)..."
    cd "$BIN"
    nohup "$BIN/agent-c-server" -m "$MODEL" -p "$PORT" -t 5 >"$LOG" 2>&1 &
    echo $! > "$PIDF"
    for i in $(seq 1 120); do
        alive && break
        sleep 1
    done
    if ! alive; then
        echo "[✗] 守护进程启动失败，查看日志: $LOG" >&2
        tail -20 "$LOG" >&2
        exit 1
    fi
    echo "[✓] 守护进程就绪 (:$PORT)，模型已常驻内存"
fi

# 热调用
INSTR="$*"
BODY=$(python3 -c 'import sys,json; print(json.dumps({"messages":[{"role":"user","content":sys.argv[1]}]}))' "$INSTR")
RESP=$(curl -s --max-time 180 -X POST "$BASE/v1/chat/completions" \
       -H "Content-Type: application/json" -d "$BODY")

echo "$RESP" | python3 -c '
import sys, json
try:
    d = json.load(sys.stdin)
except Exception as e:
    print("[✗] 响应解析失败:", e, file=sys.stderr); sys.exit(1)
ans = d.get("choices",[{}])[0].get("message",{}).get("content","")
traj = d.get("agent",{}).get("trajectory",[])
ms = d.get("agent",{}).get("total_ms",0)
for s in traj:
    st = s.get("step")
    thought = s.get("thought")
    tool = s.get("tool")
    args = s.get("args")
    obs = s.get("observation")
    ans_s = s.get("answer")
    if thought:    print("\033[33m[%s] 💭 %s\033[0m" % (st, thought))
    if tool:       print("\033[34m    🔧 %s(%s)\033[0m" % (tool, args if args else ""))
    if obs:        print("\033[36m    📋 %s\033[0m" % obs[:300])
    if ans_s:      print("\033[32m[%s] ✅ %s\033[0m" % (st, ans_s))
if not traj and ans:
    print(f"\033[32m✅ {ans}\033[0m")
print(f"\033[90m  ({len(traj)} 步 / {ms} ms)\033[0m")
'
