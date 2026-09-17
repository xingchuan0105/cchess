#pragma once

// 中国象棋 棋盘表示 / FEN / 攻击判定
// 内部坐标系: square = rank * 9 + file
//   rank 0 = 红方底线(展示在下方), rank 9 = 黑方底线(展示在上方)
//   file 0..8 从红方视角由左至右
// 棋子编码为有符号 int8: 0=空, >0=红, <0=黑; 绝对值即类型
//   1=将/帅 2=士 3=象/相 4=马 5=车 6=炮 7=兵/卒

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace cchess {

inline constexpr int kFiles = 9;
inline constexpr int kRanks = 10;
inline constexpr int kSquares = kFiles * kRanks;  // 90

inline constexpr int make_sq(int file, int rank) { return rank * kFiles + file; }
inline constexpr int sq_file(int sq) { return sq % kFiles; }
inline constexpr int sq_rank(int sq) { return sq / kFiles; }
inline constexpr bool on_board(int f, int r) {
    return f >= 0 && f < kFiles && r >= 0 && r < kRanks;
}

// 类型常量 (棋子绝对值)
enum PieceType : int8_t {
    PT_NONE = 0, PT_KING = 1, PT_ADVISOR = 2, PT_BISHOP = 3,
    PT_KNIGHT = 4, PT_ROOK = 5, PT_CANNON = 6, PT_PAWN = 7,
};

inline constexpr int piece_type(int p) { return p < 0 ? -p : p; }   // 0..7
inline constexpr bool is_red(int p) { return p > 0; }
inline constexpr bool is_black(int p) { return p < 0; }

enum class Color : int8_t { Red = 0, Black = 1 };
inline constexpr Color enemy(Color c) { return c == Color::Red ? Color::Black : Color::Red; }
inline constexpr Color color_of(int p) { return p > 0 ? Color::Red : Color::Black; }

struct Move {
    int16_t from = -1;
    int16_t to = -1;
    constexpr Move() = default;
    constexpr Move(int f, int t) : from(static_cast<int16_t>(f)), to(static_cast<int16_t>(t)) {}
    constexpr bool is_null() const { return from < 0; }
    bool operator==(const Move& o) const { return from == o.from && to == o.to; }
};

struct Undo {
    int8_t captured = 0;
};

class Board {
public:
    Board();

    void clear();
    bool set_fen(std::string_view fen);
    std::string fen() const;

    int at(int sq) const { return squares_[sq]; }
    void set_piece(int sq, int p) { squares_[sq] = static_cast<int8_t>(p); }

    Color side_to_move() const { return side_; }
    void set_side(Color c) { side_ = c; }

    int king_square(Color c) const;

    // 着法执行/撤销 (不做合法性校验, 调用方负责)
    void make_move(Move m, Undo& u);
    void unmake_move(Move m, const Undo& u);

    // sq 是否被 by 方任意棋子攻击 (含飞将/炮架/蹩马腿等)
    bool is_attacked(int sq, Color by) const;

private:
    int get(int f, int r) const {
        return on_board(f, r) ? squares_[make_sq(f, r)] : 0;
    }

    std::array<int8_t, kSquares> squares_{};
    Color side_ = Color::Red;
};

}  // namespace cchess
