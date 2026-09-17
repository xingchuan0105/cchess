export interface Score {
  cp?: number;
  mate?: number;
}

export interface InfoLine {
  type: 'info';
  depth: number;
  seldepth: number;
  nodes: number;
  nps: number;
  time: number;
  score: Score;
  pv: string[];
}

export type SseEvent =
  | InfoLine
  | { type: 'bestmove'; move: string }
  | { type: 'error'; message: string };

// 引擎坐标 -> 显示坐标 (fairy 约定: rank 1=红底, rank 10=黑顶)
// file a..i -> col 0..8 ; rank -> displayRow = 10 - rank (0=顶=黑)
export function parseSquare(uci2: string): { col: number; row: number } | null {
  if (uci2.length < 2) return null;
  const col = uci2.charCodeAt(0) - 97; // 'a'
  const rank = parseInt(uci2.slice(1), 10);
  if (isNaN(rank)) return null;
  return { col, row: 10 - rank };
}

export function sideToMove(fen: string): 'r' | 'b' {
  const parts = fen.trim().split(/\s+/);
  return parts[1] === 'b' ? 'b' : 'r';
}
