#pragma once

#include "cchess/board.h"

#include <vector>

namespace cchess {

enum class Status {
    Ongoing,       // 进行中
    RedWins,       // 红胜 (将死/困毙黑方)
    BlackWins,     // 黑胜
};

// c 方是否正被将军
bool in_check(const Board& b, Color c);

// c 方是否还有合法着法
bool has_legal_move(Board& b, Color c);

// 给出当前局面状态 (基于行棋方是否无棋可走)
//   被将军且无路 -> 对方胜(将死); 未被将军且无路 -> 对方胜(困毙)
Status game_status(Board& b);

}  // namespace cchess
