#include "cchess/rules.h"
#include "cchess/movegen.h"

namespace cchess {

bool in_check(const Board& b, Color c) {
    int ksq = b.king_square(c);
    if (ksq < 0) return false;
    return b.is_attacked(ksq, enemy(c));
}

bool has_legal_move(Board& b, Color c) {
    std::vector<Move> moves;
    generate_legal(b, c, moves);
    return !moves.empty();
}

Status game_status(Board& b) {
    if (has_legal_move(b, b.side_to_move())) return Status::Ongoing;
    // 无棋可走: 将死(被将军)或困毙(未被将军), 行棋方均判负
    return b.side_to_move() == Color::Red ? Status::BlackWins : Status::RedWins;
}

}  // namespace cchess
