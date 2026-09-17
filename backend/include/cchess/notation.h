#pragma once

#include "cchess/board.h"

#include <string>
#include <string_view>

namespace cchess {

// 引擎坐标约定:
//   file 'a'..'i' = 内部 file 0..8
//   rank 标签 = 内部 rank + rank_base
// fairy-stockfish: rank_base=1 (红 rank1..5, 黑 rank6..10, 如 b10c8)
// pikafish(UCCI):   rank_base=0 (红 rank0..4, 黑 rank5..9, 如 h2e2)

inline std::string square_to_uci(int sq, int rank_base = 1) {
    int f = sq_file(sq);
    int r = sq_rank(sq);
    return std::string(1, static_cast<char>('a' + f)) + std::to_string(r + rank_base);
}

inline int uci_to_square(std::string_view s, int rank_base = 1) {
    if (s.size() < 2 || s[0] < 'a' || s[0] > 'i') return -1;
    int f = s[0] - 'a';
    int r = 0;
    for (size_t i = 1; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return -1;
        r = r * 10 + (s[i] - '0');
    }
    r -= rank_base;
    if (f < 0 || f >= kFiles || r < 0 || r >= kRanks) return -1;
    return make_sq(f, r);
}

inline std::string move_to_uci(Move m, int rank_base = 1) {
    return square_to_uci(m.from, rank_base) + square_to_uci(m.to, rank_base);
}

}  // namespace cchess
