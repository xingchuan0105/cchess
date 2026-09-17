# 交接文档 · 中国象棋残局破解器 (cchess)

> 最后更新: 2026-07-09。本文记录项目目标、架构、已完成内容、构建运行方式、关键约定与下一步，供接手者快速续作。

---

## 一、项目目标

面向**中国象棋残局**的求解/破解程序，两类任务：
- **求解 (Solve)**：给定 FEN，求红方必胜/必和的强解与最优着法树。
- **闯关破解 (Crack)**：解古谱/题库残局，输出人类可读着法序列（含分支、评分），标注「红先胜 / 和棋」。

## 二、技术选型（已定）

| 层 | 选型 | 状态 |
|----|------|------|
| 规则引擎 / 编排 | C++20 + CMake | ✅ 已实现 |
| 分析引擎 | UCI 引擎子进程（当前 fairy-stockfish，目标 Pikafish） | ✅ 已接通 |
| 后端服务 | C++ cpp-httplib（HTTP + SSE 流式） | ✅ 已实现 |
| 前端 | React + TypeScript + Vite | ✅ 棋盘/分析面板/SSE 已打通 |

选型理由：网络仅可访问 **apt 阿里云镜像**与 **npm registry**；**GitHub/pypi 不可达**。故放弃 Crow/Drogon(FetchContent)，改用 apt 的 `libcpp-httplib-dev` + `nlohmann-json3-dev`；Pikafish 下载失败时回退 apt 的 `fairy-stockfish`（支持 xiangqi 变体）。

## 三、架构

```
浏览器 (React + TS + Vite, :5173)
   │  fetch POST /api/analyze (SSE 流) ; GET /api/moves
   │  (vite dev 代理 /api -> :8080)
   ▼
C++ 服务 server (:8080, cpp-httplib)
   ├─ /api/analyze  SSE 流式: 每条 info 行 + 终止 bestmove
   ├─ /api/moves    合法着法(引擎坐标)
   └─ 规则引擎 board/movegen/rules (P0, 自研)
   ▼
UCCI 网关 ucci (子进程驱动引擎)
   ▼
fairy-stockfish (UCI, variant=xiangqi)  ← engine/fetch_engine.sh 可换 Pikafish
```

## 四、已完成内容（逐模块）

### P0 规则引擎 ✅（单测 18/18）
- `board`：90 格 `square=rank*9+file`；棋子有符号 int8（正红负黑，绝对值=类型 1帅2士3象4马5车6炮7兵）；FEN 解析/往返；`is_attacked` 统一处理**飞将/车/炮(炮架)/马(蹩马腿)/兵/士/象**。
- `movegen`：全子力伪合法 + 合法着法过滤（剔除走完仍被将军者）；初始局面=44 着（标准值，验证正确）。
- `rules`：将军/将死/**困毙**（无棋可走者负）/胜负判定。
- 测试覆盖：FEN 往返、44 着、make/unmake 一致性、将军、飞将、炮架吃子、将死。

### P1a 引擎网关 + CLI ✅
- `subprocess`：POSIX fork/exec + 双管道 + `poll` 超时读行。
- `ucci`：`uci/uciok`、可选 `setoption UCI_Variant`、`isready/readyok`、`position fen`、`go depth`；解析 `info`(depth/seldepth/score cp|mate/nodes/nps/time/pv) 与 `bestmove`。
- `analyze` CLI：`./build/backend/analyze "<FEN>" --engine <path> --variant xiangqi --depth N`。验证：单车胜单将报 `mate 1`（Ra1-d1 绝杀）。

### P1b C++ 服务 ✅
- `server`：cpp-httplib。`POST /api/analyze {fen,depth}` → `text/event-stream` 流式 `data:{info...}` + 终止 `data:{bestmove}`；`GET /api/moves?fen=` → JSON 合法着法；含 CORS 预检。
- `notation`：内部 square ↔ 引擎坐标（`rank_base` 可配：fairy=1，pikafish=0）。
- 自检：初始局面 `/api/moves` 返回 44 着；`/api/analyze` 流式输出 mate。

### P1b 前端 ✅
- `Board.tsx`：SVG 棋盘（九宫/楚河汉界/棋子字）、最佳着箭头与 PV 淡色路径。
- `App.tsx`：FEN 输入、深度、开始/停止分析、评分/深度/节点/最佳着、主变 PV、迭代加深历史。
- `api.ts`：`fetch` + `ReadableStream` 解析 SSE；`vite` 代理 `/api → :8080`。
- 已验证：`pnpm build` 通过；dev 代理下 `/api/analyze` 返回 `mate 1`。

## 五、构建与运行

```bash
# 后端（首次）
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
ctest --test-dir build                      # 规则单测

# 引擎（二选一）
sudo apt-get install -y fairy-stockfish     # 当前已用此
# 或: ./engine/fetch_engine.sh              # 联网时下载 Pikafish

# 命令行分析
./build/backend/analyze "3k5/9/9/9/9/9/9/9/9/R3K4 w - - 0 1" \
  --engine /usr/games/fairy-stockfish --depth 18

# 起后端服务
./build/backend/server --port 8080          # 默认引擎 ./engine/pikafish, 回退 fairy-stockfish

# 前端
cd frontend && pnpm install && pnpm dev     # http://localhost:5173
# 另开终端起后端: ./build/backend/server --port 8080
```

外部依赖（apt）：`cmake ninja-build g++ libcpp-httplib-dev nlohmann-json3-dev fairy-stockfish`。

## 六、关键约定（务必先读，否则踩坑）

1. **坐标系**：内部 `square=rank*9+file`，rank0=红底 rank9=黑顶，file0..8 左→右。
2. **引擎坐标 rank 约定不同**（最大坑）：
   - **fairy-stockfish**：rank 1=红底 … rank 10=黑顶（如 `b10c8`）。转换：`square_to_uci(sq, rank_base=1)`，rank 标签 = 内部 rank + 1。
   - **Pikafish(UCCI)**：rank 0=红底 … rank 9=黑顶（如 `h2e2`）。切换引擎时服务端 `rank_base` 改 0，并在 `server.cpp` 启动处设。
   - 前端 `parseSquare`：`row = 10 - rank`（fairy 约定，rank1→底）。
3. **困毙**：无合法着法者判**负**（非和棋），与国际象棋相反。
4. **飞将**：将帅同列无遮挡视为互相攻击，走完形成则该着非法（已在 `is_attacked` 处理）。
5. **score 视角**：`info.score.cp` 为**行棋方**视角；红胜时若红行棋则为正。

## 七、已知问题 / 限制

- 编辑器 LSP 对 backend/*.cpp 报「找不到 board.h」是 `compile_commands.json` 缓存未刷新（已软链至根目录），**实际编译与测试均通过**；重启 clangd 即消失。
- 当前用 fairy-stockfish（棋力尚可，PyChess 同款），非顶级；联网后用 `fetch_engine.sh` 换 Pikafish 可大幅提升。
- 长将/长捉的**重复局面打分判定**尚未实现（规则引擎目前不含；需参考《A completed implementation for xiangqi rules》）。
- 无开局库、无残局库(tablebase)、无 OCR；均为 P2/P3。

## 八、下一步路线图

| 阶段 | 内容 | 优先级 |
|------|------|--------|
| P1b 续 | 前端「走子」交互：点棋子调 `/api/moves` 高亮可走点；主变 PV 可点选回放 | 中 |
| P2 | 题库导入(.xqf/.pgn)、中文记谱(炮二平五)、着法树导出 | 中 |
| P2 | OCR 输入（复用棋弈江湖 ONNX 棋子检测模型） | 低 |
| P3 | 自研 Retrograde 残局库：少子残局精确 WDL+DTM，给「N步必胜」强解 | 低 |

## 九、文件清单

```
CMakeLists.txt, README.md, DESIGN.md, HANDOFF.md, .gitignore
backend/
  CMakeLists.txt
  include/cchess/  board.h movegen.h rules.h subprocess.h ucci.h notation.h
  src/             board.cpp movegen.cpp rules.cpp subprocess.cpp ucci.cpp
                   analyze_cli.cpp server.cpp
  tests/           test_rules.cpp
engine/fetch_engine.sh
frontend/          package.json vite.config.ts tsconfig*.json index.html
                   src/ main.tsx App.tsx Board.tsx api.ts types.ts index.css
```
