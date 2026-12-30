#!/bin/zsh
# 双击直接在默认浏览器打开 SAO 项目全景 Wiki（默认端口 46188）。
# 为什么通过 /api/identity 校验身份与脚本哈希：
# 1) 避免端口被其他工具或另一份 worktree 占用时静默打开错误服务；
# 2) 修改 serve.py 后再次双击可自动识别旧进程并热重启，防止长期复用陈旧内存代码。
set -euo pipefail
export PYTHONUTF8=1

cd -- "${0:A:h}"
PORT="${SAO_WIKI_PORT:-46188}"
FORCE_RESTART="${1:-}"

if ! [[ "$PORT" =~ ^[0-9]+$ ]] || (( PORT < 1024 || PORT > 65535 )); then
  print -u2 "错误：SAO_WIKI_PORT 必须为 1024..65535 的整数，当前值：${PORT}"
  exit 1
fi

URL="http://127.0.0.1:${PORT}/"
LOG_FILE="${TMPDIR:-/tmp}/sao-wiki-${USER:-local}-${PORT}.log"
REPO_ROOT="$(cd ../.. && pwd -P)"
CUR_HASH="$(shasum -a 256 "${PWD}/serve.py" | awk '{print substr($1,1,16)}')"

NEED_START=1
if lsof -iTCP:"${PORT}" -sTCP:LISTEN -n -P >/dev/null 2>&1; then
  IDENT_JSON="$(curl -fsS --max-time 1 "http://127.0.0.1:${PORT}/api/identity" 2>/dev/null || true)"
  if [[ -z "$IDENT_JSON" ]]; then
    print -u2 "错误：端口 ${PORT} 已被其他非 SAO Wiki 进程占用，请设置 SAO_WIKI_PORT=46189 后重试。"
    exit 1
  fi
  STATUS_LINE="$(/usr/bin/python3 -c '
import json, sys
try:
    d = json.loads(sys.argv[1])
except Exception:
    print("FOREIGN")
    sys.exit(0)
if d.get("project") != "sao-wiki":
    print("FOREIGN")
elif d.get("root") != sys.argv[2]:
    print("OTHER_ROOT")
elif d.get("scriptHash") != sys.argv[3] or sys.argv[4] == "--restart":
    pid_val = d.get("pid", "")
    print(f"STALE:{pid_val}")
else:
    print("OK")
' "$IDENT_JSON" "$REPO_ROOT" "$CUR_HASH" "$FORCE_RESTART")"

  case "$STATUS_LINE" in
    OK)
      NEED_START=0
      ;;
    STALE:*)
      OLD_PID="${STATUS_LINE#STALE:}"
      if [[ "$OLD_PID" =~ ^[0-9]+$ ]]; then
        print "检测到 Wiki 服务代码已更新，正在平滑重启旧进程 (PID ${OLD_PID})…"
        kill "$OLD_PID" 2>/dev/null || true
        for _ in {1..30}; do
          lsof -iTCP:"${PORT}" -sTCP:LISTEN -n -P >/dev/null 2>&1 || break
          sleep 0.1
        done
        if lsof -iTCP:"${PORT}" -sTCP:LISTEN -n -P >/dev/null 2>&1; then
          print -u2 "错误：旧进程 (PID ${OLD_PID}) 未能在 3 秒内释放端口 ${PORT}，请手动停止后重试。"
          exit 1
        fi
      fi
      ;;
    OTHER_ROOT)
      print -u2 "错误：端口 ${PORT} 正在运行另一个工作目录的 SAO Wiki，请使用 SAO_WIKI_PORT 指定新端口。"
      exit 1
      ;;
    *)
      print -u2 "错误：端口 ${PORT} 已被非 SAO Wiki 服务占用，请使用 SAO_WIKI_PORT 指定新端口。"
      exit 1
      ;;
  esac
fi

if (( NEED_START == 1 )); then
  nohup /usr/bin/python3 -B "${PWD}/serve.py" --port "${PORT}" </dev/null >"${LOG_FILE}" 2>&1 &
  SERVER_PID=$!
  disown "$SERVER_PID" 2>/dev/null || true

  READY=0
  for _ in {1..50}; do
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
      print -u2 "错误：SAO Wiki 服务启动失败，日志 (${LOG_FILE})："
      tail -n 20 "${LOG_FILE}" >&2 || true
      exit 1
    fi
    if curl -fsS --max-time 0.5 "http://127.0.0.1:${PORT}/api/identity" >/dev/null 2>&1; then
      READY=1
      break
    fi
    sleep 0.1
  done

  if (( READY == 0 )); then
    print -u2 "错误：等待 SAO Wiki 就绪超时，请检查日志 ${LOG_FILE}"
    exit 1
  fi
fi

open "${URL}"
print "SAO 项目全景 Wiki 已打开：${URL}"
