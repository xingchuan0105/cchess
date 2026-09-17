#include "cchess/movegen.h"

namespace cchess {

namespace {

inline bool in_palace(int f, int r, Color c) {
    if (f < 3 || f > 5) return false;
    return c == Color::Red ? (r >= 0 && r <= 2) : (r >= 7 && r <= 9);
}
inline bool own_side(int r, Color c) {
    return c == Color::Red ? (r <= 4) : (r >= 5);
}

inline void add_to(const Board& b, Color c, int from, int nf, int nr, std::vector<Move>& out) {
    if (!on_board(nf, nr)) return;
    int p = b.at(make_sq(nf, nr));
    if (p == 0 || color_of(p) != c) out.emplace_back(from, make_sq(nf, nr));
}

void gen_king(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        if (in_palace(nf, nr, c)) add_to(b, c, from, nf, nr, out);
    }
}

void gen_advisor(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    static const int d[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        if (in_palace(nf, nr, c)) add_to(b, c, from, nf, nr, out);
    }
}

void gen_bishop(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    // {df, dr, 象眼df, 象眼dr}
    static const int d[4][4] = {{2, 2, 1, 1}, {2, -2, 1, -1}, {-2, 2, -1, 1}, {-2, -2, -1, -1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        if (!on_board(nf, nr) || !own_side(nr, c)) continue;  // 不越河
        if (b.at(make_sq(f + e[2], r + e[3])) != 0) continue;  // 塞象眼
        add_to(b, c, from, nf, nr, out);
    }
}

void gen_knight(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    // {df, dr, 马腿df, 马腿dr}
    static const int d[8][4] = {
        {1, 2, 0, 1}, {2, 1, 1, 0}, {2, -1, 1, 0}, {1, -2, 0, -1},
        {-1, -2, 0, -1}, {-2, -1, -1, 0}, {-2, 1, -1, 0}, {-1, 2, 0, 1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        if (!on_board(nf, nr)) continue;
        if (b.at(make_sq(f + e[2], r + e[3])) != 0) continue;  // 蹩马腿
        add_to(b, c, from, nf, nr, out);
    }
}

void gen_rook(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        while (on_board(nf, nr)) {
            int p = b.at(make_sq(nf, nr));
            if (p == 0) {
                out.emplace_back(from, make_sq(nf, nr));
            } else {
                if (color_of(p) != c) out.emplace_back(from, make_sq(nf, nr));  // 吃子
                break;
            }
            nf += e[0];
            nr += e[1];
        }
    }
}

void gen_cannon(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int from = make_sq(f, r);
    for (auto& e : d) {
        int nf = f + e[0], nr = r + e[1];
        bool jumped = false;
        while (on_board(nf, nr)) {
            int p = b.at(make_sq(nf, nr));
            if (!jumped) {
                if (p == 0) {
                    out.emplace_back(from, make_sq(nf, nr));  // 直走
                } else {
                    jumped = true;  // 遇到炮架
                }
            } else {
                if (p != 0) {
                    if (color_of(p) != c) out.emplace_back(from, make_sq(nf, nr));  // 隔子吃
                    break;
                }
            }
            nf += e[0];
            nr += e[1];
        }
    }
}

void gen_pawn(const Board& b, Color c, int f, int r, std::vector<Move>& out) {
    int from = make_sq(f, r);
    if (c == Color::Red) {
        add_to(b, c, from, f, r + 1, out);                 // 向前(向上)
        if (r >= 5) {                                       // 过河可横走
            add_to(b, c, from, f - 1, r, out);
            add_to(b, c, from, f + 1, r, out);
        }
    } else {
        add_to(b, c, from, f, r - 1, out);                 // 向前(向下)
        if (r <= 4) {
            add_to(b, c, from, f - 1, r, out);
            add_to(b, c, from, f + 1, r, out);
        }
    }
}

}  // namespace

void generate_pseudo(const Board& b, Color c, std::vector<Move>& out) {
    for (int sq = 0; sq < kSquares; ++sq) {
        int p = b.at(sq);
        if (p == 0 || color_of(p) != c) continue;
        int f = sq_file(sq), r = sq_rank(sq);
        switch (piece_type(p)) {
            case PT_KING:   gen_king(b, c, f, r, out); break;
            case PT_ADVISOR: gen_advisor(b, c, f, r, out); break;
            case PT_BISHOP: gen_bishop(b, c, f, r, out); break;
            case PT_KNIGHT: gen_knight(b, c, f, r, out); break;
            case PT_ROOK:   gen_rook(b, c, f, r, out); break;
            case PT_CANNON: gen_cannon(b, c, f, r, out); break;
            case PT_PAWN:   gen_pawn(b, c, f, r, out); break;
            default: break;
        }
    }
}

void generate_legal(Board& b, Color c, std::vector<Move>& out) {
    std::vector<Move> pseudo;
    pseudo.reserve(64);
    generate_pseudo(b, c, pseudo);
    for (Move m : pseudo) {
        Undo u;
        b.make_move(m, u);
        int ksq = b.king_square(c);
        bool illegal = (ksq < 0) || b.is_attacked(ksq, enemy(c));
        b.unmake_move(m, u);
        if (!illegal) out.push_back(m);
    }
}

}  // namespace cchess
