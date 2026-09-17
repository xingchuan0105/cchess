#pragma once

#include "cchess/board.h"

#include <vector>

namespace cchess {

// 生成 c 方所有伪合法着法 (不校验自将; 包含吃子与安静着法)
void generate_pseudo(const Board& b, Color c, std::vector<Move>& out);

// 生成 c 方所有合法着法 (过滤掉走完仍被将军的着法)
// 注意: 为提高效率, 内部会 make/unmake, 因此需要可变 Board 引用。
void generate_legal(Board& b, Color c, std::vector<Move>& out);

}  // namespace cchess
