#include "cchess/board.h"

#include <cctype>
#include <sstream>

namespace cchess {

Board::Board() {
    set_fen("rnbakabnr/9/1c5c1/p1p1p1p1p/9/9/P1P1P1P1P/1C5C1/9/RNBAKABNR w - - 0 1");
}

void Board::clear() {
    squares_.fill(0);
    side_ = Color::Red;
}

static int char_to_piece(char c) {
    bool red = std::isupper(static_cast<unsigned char>(c));
    int t = 0;
    switch (std::tolower(static_cast<unsigned char>(c))) {
        case 'k': t = PT_KING; break;
        case 'a': t = PT_ADVISOR; break;
        case 'b': t = PT_BISHOP; break;
        case 'n': t = PT_KNIGHT; break;
        case 'r': t = PT_ROOK; break;
        case 'c': t = PT_CANNON; break;
        case 'p': t = PT_PAWN; break;
        default: return 0;
    }
    return red ? t : -t;
}

static char piece_to_char(int p) {
    int t = piece_type(p);
    char c = '?';
    switch (t) {
        case PT_KING: c = 'k'; break;
        case PT_ADVISOR: c = 'a'; break;
        case PT_BISHOP: c = 'b'; break;
        case PT_KNIGHT: c = 'n'; break;
        case PT_ROOK: c = 'r'; break;
        case PT_CANNON: c = 'c'; break;
        case PT_PAWN: c = 'p'; break;
        default: return '.';
    }
    return is_red(p) ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
}

bool Board::set_fen(std::string_view fen) {
    clear();
    // 取第一段 (棋盘)
    size_t sp = fen.find(' ');
    std::string_view board_part = (sp == std::string_view::npos) ? fen : fen.substr(0, sp);

    // 按 '/' 切成 10 行; FEN 首行 = 顶部(rank 9), 末行 = 底部(rank 0)
    int rank = 9;
    int file = 0;
    for (char ch : board_part) {
        if (ch == '/') {
            --rank;
            file = 0;
            if (rank < 0) return false;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(ch))) {
            file += ch - '0';
            continue;
        }
        int p = char_to_piece(ch);
        if (p == 0) return false;
        if (file >= kFiles) return false;
        squares_[make_sq(file, rank)] = static_cast<int8_t>(p);
        ++file;
    }

    // 行棋方
    if (sp != std::string_view::npos) {
        std::string_view rest = fen.substr(sp + 1);
        std::istringstream iss{std::string(rest)};
        std::string token;
        if (iss >> token) {
            side_ = (token == "b" || token == "B") ? Color::Black : Color::Red;
        }
        // 其余字段 (回合数等) 暂忽略
    }
    return true;
}

std::string Board::fen() const {
    std::ostringstream oss;
    for (int rank = 9; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < kFiles; ++file) {
            int p = squares_[make_sq(file, rank)];
            if (p == 0) {
                ++empty;
            } else {
                if (empty) { oss << empty; empty = 0; }
                oss << piece_to_char(p);
            }
        }
        if (empty) oss << empty;
        if (rank > 0) oss << '/';
    }
    oss << ' ' << (side_ == Color::Red ? 'w' : 'b') << " - - 0 1";
    return oss.str();
}

int Board::king_square(Color c) const {
    int target = (c == Color::Red ? PT_KING : -PT_KING);
    for (int sq = 0; sq < kSquares; ++sq) {
        if (squares_[sq] == target) return sq;
    }
    return -1;
}

void Board::make_move(Move m, Undo& u) {
    u.captured = squares_[m.to];
    squares_[m.to] = squares_[m.from];
    squares_[m.from] = 0;
    side_ = enemy(side_);
}

void Board::unmake_move(Move m, const Undo& u) {
    squares_[m.from] = squares_[m.to];
    squares_[m.to] = u.captured;
    side_ = enemy(side_);
}

bool Board::is_attacked(int sq, Color by) const {
    if (sq < 0) return false;
    const int f = sq_file(sq);
    const int r = sq_rank(sq);
    const bool by_red = (by == Color::Red);

    auto enemy_at = [&](int p) -> bool {
        return p != 0 && ((p > 0) == by_red);
    };

    // 1) 飞将: 同列无遮挡则将帅互相攻击
    for (int rr = r + 1; rr < kRanks; ++rr) {
        int p = get(f, rr);
        if (p) {
            if (enemy_at(p) && piece_type(p) == PT_KING) return true;
            break;
        }
    }
    for (int rr = r - 1; rr >= 0; --rr) {
        int p = get(f, rr);
        if (p) {
            if (enemy_at(p) && piece_type(p) == PT_KING) return true;
            break;
        }
    }

    // 2) 车/炮/邻将: 沿正交方向扫描
    static const int ortho[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (auto& d : ortho) {
        int ff = f + d[0], rr = r + d[1];
        bool screen = false;
        while (on_board(ff, rr)) {
            int p = get(ff, rr);
            if (p) {
                if (!screen) {
                    if (enemy_at(p)) {
                        int t = piece_type(p);
                        if (t == PT_ROOK || t == PT_KING) return true;  // 车, 或邻接将
                    }
                    screen = true;  // 任意子都充当炮架
                } else {
                    if (enemy_at(p) && piece_type(p) == PT_CANNON) return true;  // 隔一子炮
                    break;
                }
            }
            ff += d[0];
            rr += d[1];
        }
    }

    // 3) 马: 检查 8 个马位及其马腿
    static const int kd[8][4] = {
        {1, 2, 0, 1}, {2, 1, 1, 0}, {2, -1, 1, 0}, {1, -2, 0, -1},
        {-1, -2, 0, -1}, {-2, -1, -1, 0}, {-2, 1, -1, 0}, {-1, 2, 0, 1}};
    for (auto& d : kd) {
        int kf = f - d[0], kr = r - d[1];          // 马所在格
        int p = get(kf, kr);
        if (enemy_at(p) && piece_type(p) == PT_KNIGHT) {
            int lf = kf + d[2], lr = kr + d[3];    // 该马的马腿
            if (get(lf, lr) == 0) return true;
        }
    }

    // 4) 兵/卒
    if (by_red) {
        if (enemy_at(get(f, r - 1)) && piece_type(get(f, r - 1)) == PT_PAWN) return true;
        if (r >= 5) {
            if (enemy_at(get(f - 1, r)) && piece_type(get(f - 1, r)) == PT_PAWN) return true;
            if (enemy_at(get(f + 1, r)) && piece_type(get(f + 1, r)) == PT_PAWN) return true;
        }
    } else {
        if (enemy_at(get(f, r + 1)) && piece_type(get(f, r + 1)) == PT_PAWN) return true;
        if (r <= 4) {
            if (enemy_at(get(f - 1, r)) && piece_type(get(f - 1, r)) == PT_PAWN) return true;
            if (enemy_at(get(f + 1, r)) && piece_type(get(f + 1, r)) == PT_PAWN) return true;
        }
    }

    // 5) 士: 九宫斜向一格
    static const int diag[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    for (auto& d : diag) {
        int p = get(f + d[0], r + d[1]);
        if (enemy_at(p) && piece_type(p) == PT_ADVISOR) return true;
    }

    // 6) 象/相: 田字格, 塞象眼则无效, 且不越河
    static const int bd[4][4] = {
        {2, 2, 1, 1}, {2, -2, 1, -1}, {-2, 2, -1, 1}, {-2, -2, -1, -1}};
    for (auto& d : bd) {
        int bf = f - d[0], br = r - d[1];          // 象所在格
        int p = get(bf, br);
        if (enemy_at(p) && piece_type(p) == PT_BISHOP) {
            bool on_side = by_red ? (br <= 4) : (br >= 5);  // 象不越河
            int lf = bf + d[2], lr = br + d[3];              // 象眼
            if (on_side && get(lf, lr) == 0) return true;
        }
    }

    return false;
}

}  // namespace cchess
