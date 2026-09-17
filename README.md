# cchess · 中国象棋残局破解器

一个面向**残局破解/求解**的中国象棋程序：C++ 规则引擎 + Pikafish 分析 + Web 界面。

## 技术选型

| 层 | 技术 |
|----|------|
| 规则引擎 / 编排 | C++20, CMake |
| 分析引擎 | [Pikafish](https://github.com/official-pikafish/Pikafish)（UCCI 子进程） |
| 后端服务 | C++ (Drogon / Crow + WebSocket) |
| 前端 | React + TypeScript + Vite |

## 目录结构

```
backend/
  include/cchess/   头文件: board / movegen / rules
  src/              实现
  tests/            规则引擎单元测试
frontend/           React Web 界面 (P1)
engine/             Pikafish 二进制 + 下载脚本 (P1)
```

## 构建 & 测试

```bash
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
ctest --test-dir build
# 或直接: ./build/backend/test_rules
```

## 坐标系

- `square = rank * 9 + file`，共 90 格
- rank 0 = 红方底线，rank 9 = 黑方底线；file 0..8 由左至右（红方视角）
- 棋子有符号编码：`>0` 红，`<0` 黑，绝对值为类型（1帅 2士 3象 4马 5车 6炮 7兵）

## 路线图

- **P0 规则引擎** ✅ 棋盘/FEN/走法生成/胜负/飞将/将军判定（单测 18/18）
- **P1 引擎网关** ✅ UCCI 子进程 + analyze CLI + HTTP/SSE 服务
- **P1 Web 前端** ✅ 棋盘渲染 + 实时评分/PV
- **P2** 题库导入、中文记谱、走子交互、OCR 输入
- **P3** 自研 Retrograde 残局库（精确强解）
