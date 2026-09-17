# 设计方案 · 中国象棋残局破解器

## 一、目标
- **求解 (Solve)**：给定残局 FEN，求红方必胜/必和的强解与最优着法树。
- **闯关破解 (Crack)**：解古谱/题库残局，输出人类可读着法序列（含分支、评分），标注「红先胜 / 和棋」。

## 二、架构（集成 Pikafish + C++ 后端 + Web）
```
浏览器 (React + TS + Vite)
   │  WebSocket (实时推送 info 评分/主变 PV)
   ▼
C++ 后端服务 (Crow + WebSocket + nlohmann/json)
   ├─ 规则引擎：棋盘/FEN/走法生成/胜负/长将判定   ✅ P0 已完成
   ├─ UCCI 网关：子进程管理 Pikafish，转发 position/go
   ├─ 编排：迭代加深调度、着法树、时间控制
   └─ 中文记谱、题库导入(.xqf/.pgn)
   ▼
Pikafish 子进程 (UCCI 协议)
```

## 三、核心模块

### 1. 规则引擎（P0 ✅）
- **棋盘表示**：90 格 `square=rank*9+file`；棋子有符号 int8（正红负黑，绝对值为类型）。
- **FEN**：首行=顶部(rank9)，末行=底部(rank0)；大写红、小写黑。
- **走法生成**：车/马(蹩马腿)/炮(隔一子吃)/相(塞象眼+不越河)/士/帅(九宫)/兵(过河横走)。
- **攻击判定 `is_attacked`**：统一处理飞将、车、炮(炮架)、马、兵、士、象。
- **胜负**：将死 / 困毙（无棋可走者负，区别于国际象棋）；飞将自动判非法。
- **验证**：初始局面合法着法=44（业内标准值）；FEN 往返；炮架吃子；将死判定。单测 18/18。

### 2. 搜索/分析（P1）
- 主分析直接调 Pikafish（NNUE，棋力顶级），后端做 UCCI 子进程管理 + `info` 流解析。
- 迭代加深：前端实时展示深度/评分/PV。

### 3. 精确残局库（P3，进阶）
- Retrograde（逆向推导）从将死局面倒推，对少子残局生成 WDL+DTM 表，给出「N步必胜」数学证明。
- 对称去重（河界/九宫对称）+ 紧凑编码省内存。

### 4. 输入输出
- 输入：FEN 文本 / 手摆棋盘 / 题库(.xqf/.pgn) / OCR（P2，可复用棋弈江湖 ONNX 模型）。
- 输出：棋盘高亮、着法树（主变+变着+评分）、中文记谱（炮二平五…）、导出。

## 四、难点与对策
| 难点 | 对策 |
|------|------|
| 长将/长捉判定 | 着法打分法（参考《A completed implementation for xiangqi rules》） |
| 困毙与国际象棋不同 | 无棋可走方判**负** |
| 残局库内存 | 对称去重 + 紧凑 DTM 编码 |
| 古谱残局深度大 | 置换表 + 残局库 + 离线预求解 |

## 五、参考资料
- 引擎：Pikafish、Fairy-Stockfish、ElephantEye (xqbase.com/computer)
- 论文：Wu & Beal《Retrograde Analysis of some Chinese Chess Endgames》
- 规则：awesome-xiangqi《A completed implementation for xiangqi rules》
- 通用：chessprogramming.org（Alpha-Beta / Endgame Tablebases / Transposition Table）
