/**
 * 中国象棋标准术语与坐标
 * 参考: xqbase.com 着法表示 / 中式四字记谱
 *
 * 纵线(路): 双方各自从右侧向左数
 *   红: 一 二 三 四 五 六 七 八 九
 *   黑: 1 2 3 4 5 6 7 8 9
 * 红一路 = 黑9路 (同一条纵线, 显示上最右侧)
 *
 * 内部/引擎: col 0..8 左→右 (a..i), rank 1..10 红底→黑顶
 * 显示行 row 0..9 顶→底 (黑→红)
 */

export type PieceCode =
  | 'K' | 'A' | 'B' | 'N' | 'R' | 'C' | 'P'
  | 'k' | 'a' | 'b' | 'n' | 'r' | 'c' | 'p';

export type Side = 'r' | 'b';

/** [row 0..9 顶→底][col 0..8 左→右] */
export type Grid = (PieceCode | null)[][];

/** 标准棋子名称 (记谱/界面) */
export const PIECE_NAME: Record<PieceCode, string> = {
  K: '帅', A: '仕', B: '相', N: '马', R: '车', C: '炮', P: '兵',
  k: '将', a: '士', b: '象', n: '马', r: '车', c: '炮', p: '卒',
};

/** 棋盘绘制用字 (可与记谱略异, 红黑区分) */
export const PIECE_GLYPH: Record<PieceCode, string> = {
  K: '帥', A: '仕', B: '相', N: '馬', R: '車', C: '炮', P: '兵',
  k: '將', a: '士', b: '象', n: '馬', r: '車', c: '砲', p: '卒',
};

/** 棋盒展示顺序 */
export const RED_PALETTE: PieceCode[] = ['K', 'A', 'B', 'N', 'R', 'C', 'P'];
export const BLACK_PALETTE: PieceCode[] = ['k', 'a', 'b', 'n', 'r', 'c', 'p'];

/**
 * 标准一副棋子数量（每方）
 * 1将/帅 · 2士 · 2象 · 2马 · 2车 · 2炮 · 5兵/卒
 */
export const STANDARD_COUNT: Record<PieceCode, number> = {
  K: 1, A: 2, B: 2, N: 2, R: 2, C: 2, P: 5,
  k: 1, a: 2, b: 2, n: 2, r: 2, c: 2, p: 5,
};

/** 盘上某棋子已用数量 */
export function countOnBoard(grid: Grid, code: PieceCode): number {
  let n = 0;
  for (const row of grid) for (const p of row) if (p === code) ++n;
  return n;
}

/** 棋盒剩余 = 标准数量 − 盘上数量 */
export function remainingInBox(grid: Grid, code: PieceCode): number {
  return Math.max(0, STANDARD_COUNT[code] - countOnBoard(grid, code));
}

export const START_FEN =
  'rnbakabnr/9/1c5c1/p1p1p1p1p/9/9/P1P1P1P1P/1C5C1/9/RNBAKABNR w - - 0 1';

export const EMPTY_FEN = '9/9/9/9/9/9/9/9/9/9 w - - 0 1';

/** 红方路号 1=右(一) … 9=左(九) → 内部 col */
export function redRoadToCol(road: number): number {
  return 9 - road; // 一路=col8, 九路=col0
}

/** 内部 col → 红方路号 1..9 */
export function colToRedRoad(col: number): number {
  return 9 - col;
}

/** 内部 col → 黑方路号 1..9 (黑从自己右侧数, 右侧=显示左=col0 → 黑1路) */
export function colToBlackRoad(col: number): number {
  return col + 1;
}

const CN_NUM = ['', '一', '二', '三', '四', '五', '六', '七', '八', '九'];

/** 红方路数字: 一..九 */
export function redRoadLabel(col: number): string {
  return CN_NUM[colToRedRoad(col)] ?? '';
}

/** 黑方路数字: 1..9 */
export function blackRoadLabel(col: number): string {
  return String(colToBlackRoad(col));
}

/** 线: 红底为 1, 黑底为 10 (与引擎 rank 一致) */
export function displayRowToRank(row: number): number {
  return 10 - row;
}

export function rankToDisplayRow(rank: number): number {
  return 10 - rank;
}

/**
 * 交叉点标准术语 (相对某方视角的路·线)
 * 默认用红方视角: 「五·3」= 红五路第3线
 */
export function squareTerm(
  col: number,
  rank: number,
  perspective: Side = 'r',
): string {
  if (perspective === 'r') {
    return `${CN_NUM[colToRedRoad(col)]}·${rank}`;
  }
  return `${colToBlackRoad(col)}·${rank}`;
}

/** 完整描述: 红帅五·3 / 黑将4·10 */
export function pieceAtTerm(code: PieceCode, col: number, rank: number): string {
  const side: Side = code === code.toUpperCase() ? 'r' : 'b';
  const name = PIECE_NAME[code];
  const sideName = side === 'r' ? '红' : '黑';
  return `${sideName}${name}${squareTerm(col, rank, side)}`;
}

export function emptyGrid(): Grid {
  return Array.from({ length: 10 }, () => Array.from({ length: 9 }, () => null));
}

export function parseFen(fen: string): { grid: Grid; side: Side } {
  const parts = fen.trim().split(/\s+/);
  const boardPart = parts[0] ?? '9/9/9/9/9/9/9/9/9/9';
  const side: Side = parts[1] === 'b' ? 'b' : 'r';
  const grid = emptyGrid();
  const rows = boardPart.split('/');
  for (let r = 0; r < Math.min(rows.length, 10); ++r) {
    let f = 0;
    for (const c of rows[r]) {
      if (f >= 9) break;
      if (c >= '1' && c <= '9') {
        f += c.charCodeAt(0) - 48;
      } else if ((PIECE_NAME as Record<string, string>)[c]) {
        grid[r][f] = c as PieceCode;
        ++f;
      } else {
        ++f;
      }
    }
  }
  return { grid, side };
}

export function toFen(grid: Grid, side: Side): string {
  const ranks: string[] = [];
  for (let r = 0; r < 10; ++r) {
    let s = '';
    let empty = 0;
    for (let f = 0; f < 9; ++f) {
      const p = grid[r][f];
      if (!p) {
        ++empty;
      } else {
        if (empty) {
          s += String(empty);
          empty = 0;
        }
        s += p;
      }
    }
    if (empty) s += String(empty);
    ranks.push(s);
  }
  return `${ranks.join('/')} ${side === 'b' ? 'b' : 'w'} - - 0 1`;
}

export function engineSquare(col: number, rank: number): string {
  return `${String.fromCharCode(97 + col)}${rank}`;
}

export function parseEngineSquare(s: string): { col: number; rank: number } | null {
  if (s.length < 2) return null;
  const col = s.charCodeAt(0) - 97;
  const rank = parseInt(s.slice(1), 10);
  if (col < 0 || col > 8 || isNaN(rank) || rank < 1 || rank > 10) return null;
  return { col, rank };
}

export function parseEngineMove(
  mv: string,
): { from: { col: number; rank: number }; to: { col: number; rank: number } } | null {
  const m = mv.match(/^([a-i]\d+)([a-i]\d+)$/);
  if (!m) return null;
  const from = parseEngineSquare(m[1]);
  const to = parseEngineSquare(m[2]);
  if (!from || !to) return null;
  return { from, to };
}

/**
 * 中式四字记谱: 炮二平五 / 马8进7
 * 红用汉字路, 黑用阿拉伯路; 进/退/平
 */
export function moveToChinese(grid: Grid, fromCol: number, fromRank: number, toCol: number, toRank: number): string {
  const piece = grid[rankToDisplayRow(fromRank)]?.[fromCol];
  if (!piece) return engineSquare(fromCol, fromRank) + engineSquare(toCol, toRank);

  const red = piece === piece.toUpperCase();
  const name = PIECE_NAME[piece];
  const type = piece.toUpperCase();

  // 同路线同名棋子消歧: 前/后 或 双数字
  const sameOnFile: number[] = [];
  for (let r = 1; r <= 10; ++r) {
    const p = grid[rankToDisplayRow(r)]?.[fromCol];
    if (p === piece) sameOnFile.push(r);
  }

  let prefix = name;
  let road: string;
  if (sameOnFile.length >= 2 && (type === 'R' || type === 'N' || type === 'C' || type === 'P')) {
    // 前后: 靠己方底线者为后
    if (red) {
      // 红 rank 小更靠己方
      const sorted = [...sameOnFile].sort((a, b) => a - b);
      const isFront = fromRank === sorted[sorted.length - 1];
      prefix = (isFront ? '前' : '后') + name;
      road = '';
    } else {
      const sorted = [...sameOnFile].sort((a, b) => a - b);
      const isFront = fromRank === sorted[0]; // 黑 rank 大更靠己方底
      prefix = (isFront ? '前' : '后') + name;
      road = '';
    }
  } else {
    road = red ? CN_NUM[colToRedRoad(fromCol)] : String(colToBlackRoad(fromCol));
  }

  // 进退平 (相对该方)
  let action: string;
  let dest: string;
  if (fromCol === toCol) {
    // 直线进退
    const forward = red ? toRank > fromRank : toRank < fromRank;
    action = forward ? '进' : '退';
    const steps = Math.abs(toRank - fromRank);
    dest = red ? CN_NUM[steps] : String(steps);
  } else if (fromRank === toRank) {
    action = '平';
    dest = red ? CN_NUM[colToRedRoad(toCol)] : String(colToBlackRoad(toCol));
  } else {
    // 马/象/士 斜走: 进/退 + 目标路
    const forward = red ? toRank > fromRank : toRank < fromRank;
    action = forward ? '进' : '退';
    dest = red ? CN_NUM[colToRedRoad(toCol)] : String(colToBlackRoad(toCol));
  }

  return `${prefix}${road}${action}${dest}`;
}

export function formatEngineMoveChinese(fen: string, engineMove: string): string {
  const { grid } = parseFen(fen);
  const mv = parseEngineMove(engineMove);
  if (!mv) return engineMove;
  return moveToChinese(grid, mv.from.col, mv.from.rank, mv.to.col, mv.to.rank);
}

export function formatPvChinese(fen: string, pv: string[]): string[] {
  let { grid, side } = parseFen(fen);
  const out: string[] = [];
  for (const m of pv) {
    const mv = parseEngineMove(m);
    if (!mv) {
      out.push(m);
      continue;
    }
    out.push(moveToChinese(grid, mv.from.col, mv.from.rank, mv.to.col, mv.to.rank));
    // 简易推演
    const fr = rankToDisplayRow(mv.from.rank);
    const tr = rankToDisplayRow(mv.to.rank);
    const p = grid[fr][mv.from.col];
    grid[fr][mv.from.col] = null;
    grid[tr][mv.to.col] = p;
    side = side === 'r' ? 'b' : 'r';
  }
  return out;
}

export function listPieces(grid: Grid): { code: PieceCode; col: number; rank: number; term: string }[] {
  const list: { code: PieceCode; col: number; rank: number; term: string }[] = [];
  for (let row = 0; row < 10; ++row) {
    for (let col = 0; col < 9; ++col) {
      const code = grid[row][col];
      if (!code) continue;
      const rank = displayRowToRank(row);
      list.push({ code, col, rank, term: pieceAtTerm(code, col, rank) });
    }
  }
  return list;
}
