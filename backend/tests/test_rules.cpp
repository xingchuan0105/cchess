#include "cchess/board.h"
#include "cchess/movegen.h"
#include "cchess/rules.h"

#include <cstdio>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        ++g_checks;                                                      \
        if (!(cond)) {                                                   \
            ++g_failures;                                                \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                \
    } while (0)

using namespace cchess;

static void test_fen_roundtrip() {
    const std::string start = "rnbakabnr/9/1c5c1/p1p1p1p1p/9/9/P1P1P1P1P/1C5C1/9/RNBAKABNR w - - 0 1";
    Board b;
    CHECK(b.set_fen(start));
    CHECK(b.fen() == start);
    CHECK(b.side_to_move() == Color::Red);
}

static void test_startpos_moves() {
    // 中国象棋初始局面合法着法数为 44
    Board b;
    std::vector<Move> moves;
    generate_legal(b, Color::Red, moves);
    CHECK(moves.size() == 44);
}

static void test_make_unmake_identity() {
    Board b;
    const auto snap = b.fen();
    std::vector<Move> moves;
    generate_legal(b, Color::Red, moves);
    CHECK(!moves.empty());
    Undo u;
    b.make_move(moves[0], u);
    b.unmake_move(moves[0], u);
    CHECK(b.fen() == snap);
}

static void test_check_detection() {
    // 黑将在 (4,9), 红车在 (4,1) 同列无遮挡 -> 黑被将军
    Board b;
    CHECK(b.set_fen("4k4/9/9/9/9/9/9/9/4R4/3K5 b - - 0 1"));
    CHECK(in_check(b, Color::Black));
    CHECK(!in_check(b, Color::Red));
    // 黑方仍有逃将着法 (移到 5,9), 故未将死
    CHECK(has_legal_move(b, Color::Black));
}

static void test_flying_general() {
    // 双将同列无遮挡 -> 移开挡子后红方将直面黑将, 红此着非法
    // 黑将(4,9) 红帅(4,0) 同列, 中间只有红车(4,4). 红车一离开, 飞将成立.
    Board b;
    CHECK(b.set_fen("4k4/9/9/9/4R4/9/9/9/9/4K4 w - - 0 1"));
    std::vector<Move> moves;
    generate_legal(b, Color::Red, moves);
    // 红车不能离开第4列(否则飞将), 但可沿4列移动; 红帅无横向走法之外的安全格也受限
    bool any_leaves_file = false;
    for (auto& m : moves) {
        if (piece_type(b.at(m.from)) == PT_ROOK && sq_file(m.from) == 4 && sq_file(m.to) != 4)
            any_leaves_file = true;
    }
    CHECK(!any_leaves_file);  // 不存在车离开第4列的合法着法
}

static void test_cannon_screen_capture() {
    // 黑将在(4,9) 红炮(4,3) 炮架红兵(4,4) 目标黑卒(4,6): 炮隔一子吃卒
    Board b;
    CHECK(b.set_fen("4k4/9/9/4p4/9/4P4/4C4/9/9/4K4 w - - 0 1"));
    std::vector<Move> moves;
    generate_legal(b, Color::Red, moves);
    int to_sq = make_sq(4, 6);
    bool can_capture = false;
    for (auto& m : moves)
        if (m.from == make_sq(4, 3) && m.to == to_sq) can_capture = true;
    CHECK(can_capture);
}

static void test_checkmate() {
    // 构造将死: 黑将困在 (4,9), 红双车分别控制第4列与第9行
    // 红车1 (4,1) 控第4列; 红车2 (5,8) 控第9行(覆盖 5,9 旁边的逃格)
    // 黑将在(4,9): 受第4列车将军; 逃 (3,9)/(5,9) 被车2第9行覆盖; (4,8) 被第4列覆盖.
    Board b;
    CHECK(b.set_fen("4k1R2/9/9/9/9/9/9/9/4R4/4K4 b - - 0 1"));
    // (4,9)=k, (6,9)=R(第9行,控制5,9? 第9行从(0..8,9); R在(6,9)覆盖整行含(5,9)(3,9))
    CHECK(in_check(b, Color::Black));
    CHECK(!has_legal_move(b, Color::Black));
    CHECK(game_status(b) == Status::RedWins);
}

int main() {
    test_fen_roundtrip();
    test_startpos_moves();
    test_make_unmake_identity();
    test_check_detection();
    test_flying_general();
    test_cannon_screen_capture();
    test_checkmate();

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
