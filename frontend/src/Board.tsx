import { useCallback, useRef, useState } from 'react';
import {
  type Grid,
  type PieceCode,
  PIECE_GLYPH,
  displayRowToRank,
  rankToDisplayRow,
  redRoadLabel,
  blackRoadLabel,
  parseEngineMove,
} from './xiangqi';

const CELL = 56;
const PAD = 40;
const FILES = 9;
const RANKS = 10;

export interface BoardProps {
  grid: Grid;
  mode?: 'view' | 'edit';
  bestMove?: string | null;
  pv?: string[];
  /** 盘上落子 (edit) */
  onPlace?: (col: number, rank: number, code: PieceCode | null) => void;
  /** 盘上移动 */
  onMovePiece?: (fromCol: number, fromRank: number, toCol: number, toRank: number) => void;
  /** 删除 */
  onRemove?: (col: number, rank: number) => void;
  /** 从棋盒拖入时的棋子 */
  dragCode?: PieceCode | null;
  hoverLabel?: string | null;
  onHover?: (label: string | null) => void;
}

function xy(col: number, row: number): [number, number] {
  return [PAD + col * CELL, PAD + row * CELL];
}

function snapToSquare(
  clientX: number,
  clientY: number,
  svg: SVGSVGElement,
): { col: number; rank: number; row: number } | null {
  const pt = svg.createSVGPoint();
  pt.x = clientX;
  pt.y = clientY;
  const ctm = svg.getScreenCTM();
  if (!ctm) return null;
  const sp = pt.matrixTransform(ctm.inverse());
  const col = Math.round((sp.x - PAD) / CELL);
  const row = Math.round((sp.y - PAD) / CELL);
  if (col < 0 || col > 8 || row < 0 || row > 9) return null;
  return { col, rank: displayRowToRank(row), row };
}

export default function Board({
  grid,
  mode = 'view',
  bestMove,
  pv,
  onPlace,
  onMovePiece,
  onRemove,
  dragCode,
  onHover,
}: BoardProps) {
  const svgRef = useRef<SVGSVGElement>(null);
  const [dragging, setDragging] = useState<{
    code: PieceCode;
    fromCol: number;
    fromRank: number;
    x: number;
    y: number;
  } | null>(null);
  const [ghost, setGhost] = useState<{ col: number; row: number } | null>(null);

  const W = PAD * 2 + (FILES - 1) * CELL;
  const H = PAD * 2 + (RANKS - 1) * CELL + 18; // 底部路标空间

  let from: { col: number; row: number } | null = null;
  let to: { col: number; row: number } | null = null;
  if (bestMove && mode === 'view') {
    const m = parseEngineMove(bestMove);
    if (m) {
      from = { col: m.from.col, row: rankToDisplayRow(m.from.rank) };
      to = { col: m.to.col, row: rankToDisplayRow(m.to.rank) };
    }
  }

  const palaceLines: [number, number, number, number][] = [
    [3, 0, 5, 2],
    [5, 0, 3, 2],
    [3, 7, 5, 9],
    [5, 7, 3, 9],
  ];

  const pvSegments: { x1: number; y1: number; x2: number; y2: number }[] = [];
  if (pv && mode === 'view') {
    for (let i = 0; i < Math.min(pv.length, 6); ++i) {
      const m = parseEngineMove(pv[i]);
      if (!m) continue;
      const [x1, y1] = xy(m.from.col, rankToDisplayRow(m.from.rank));
      const [x2, y2] = xy(m.to.col, rankToDisplayRow(m.to.rank));
      pvSegments.push({ x1, y1, x2, y2 });
    }
  }

  const updateHover = useCallback(
    (col: number, rank: number) => {
      if (!onHover) return;
      const red = `${redRoadLabel(col)}路${rank}线`;
      const black = `${blackRoadLabel(col)}路${rank}线`;
      onHover(`红${red} / 黑${black}`);
    },
    [onHover],
  );

  const onPointerDownPiece = (e: React.PointerEvent, col: number, rank: number, code: PieceCode) => {
    if (mode !== 'edit') return;
    e.preventDefault();
    e.stopPropagation();
    (e.target as Element).setPointerCapture?.(e.pointerId);
    const svg = svgRef.current;
    if (!svg) return;
    const pt = svg.createSVGPoint();
    pt.x = e.clientX;
    pt.y = e.clientY;
    const ctm = svg.getScreenCTM();
    if (!ctm) return;
    const sp = pt.matrixTransform(ctm.inverse());
    setDragging({ code, fromCol: col, fromRank: rank, x: sp.x, y: sp.y });
  };

  const onPointerMove = (e: React.PointerEvent) => {
    const svg = svgRef.current;
    if (!svg) return;
    const sq = snapToSquare(e.clientX, e.clientY, svg);
    if (sq) {
      setGhost({ col: sq.col, row: sq.row });
      updateHover(sq.col, sq.rank);
    } else {
      setGhost(null);
      onHover?.(null);
    }
    if (dragging) {
      const pt = svg.createSVGPoint();
      pt.x = e.clientX;
      pt.y = e.clientY;
      const ctm = svg.getScreenCTM();
      if (!ctm) return;
      const sp = pt.matrixTransform(ctm.inverse());
      setDragging({ ...dragging, x: sp.x, y: sp.y });
    }
  };

  const onPointerUp = (e: React.PointerEvent) => {
    const svg = svgRef.current;
    if (!svg) return;
    const sq = snapToSquare(e.clientX, e.clientY, svg);

    if (dragging) {
      if (!sq) {
        // 拖出棋盘 → 删除
        onRemove?.(dragging.fromCol, dragging.fromRank);
      } else if (sq.col === dragging.fromCol && sq.rank === dragging.fromRank) {
        // 原位
      } else {
        onMovePiece?.(dragging.fromCol, dragging.fromRank, sq.col, sq.rank);
      }
      setDragging(null);
      setGhost(null);
      return;
    }

    // 从棋盒拖入 (外部 set dragCode + drop on board)
    if (mode === 'edit' && dragCode && sq) {
      onPlace?.(sq.col, sq.rank, dragCode);
      setGhost(null);
    }
  };

  const onDoubleClick = (e: React.MouseEvent, col: number, rank: number) => {
    if (mode !== 'edit') return;
    e.preventDefault();
    onRemove?.(col, rank);
  };

  // 外部棋盒 dragover/drop 用 HTML5, 棋盘也接受
  const onDragOver = (e: React.DragEvent) => {
    if (mode !== 'edit') return;
    e.preventDefault();
    const svg = svgRef.current;
    if (!svg) return;
    const sq = snapToSquare(e.clientX, e.clientY, svg);
    if (sq) {
      setGhost({ col: sq.col, row: sq.row });
      updateHover(sq.col, sq.rank);
    }
  };

  const onDrop = (e: React.DragEvent) => {
    if (mode !== 'edit') return;
    e.preventDefault();
    const code = (e.dataTransfer.getData('text/piece') || dragCode) as PieceCode | '';
    const svg = svgRef.current;
    if (!svg || !code) return;
    const sq = snapToSquare(e.clientX, e.clientY, svg);
    if (sq) onPlace?.(sq.col, sq.rank, code as PieceCode);
    setGhost(null);
  };

  return (
    <svg
      ref={svgRef}
      className={`board ${mode === 'edit' ? 'board-edit' : ''}`}
      viewBox={`0 0 ${W} ${H}`}
      width={W}
      height={H}
      role="img"
      aria-label="象棋棋盘"
      onPointerMove={onPointerMove}
      onPointerUp={onPointerUp}
      onPointerLeave={() => {
        setGhost(null);
        onHover?.(null);
      }}
      onDragOver={onDragOver}
      onDrop={onDrop}
    >
      <rect x={0} y={0} width={W} height={H} fill="#e8c48a" rx={8} />
      <rect
        x={PAD - 10}
        y={PAD - 10}
        width={(FILES - 1) * CELL + 20}
        height={(RANKS - 1) * CELL + 20}
        fill="#f3d7a0"
        stroke="#6b3f1d"
        strokeWidth={2}
        rx={4}
      />

      {/* 横线 */}
      {Array.from({ length: RANKS }, (_, r) => (
        <line
          key={`h${r}`}
          x1={PAD}
          y1={PAD + r * CELL}
          x2={PAD + (FILES - 1) * CELL}
          y2={PAD + r * CELL}
          stroke="#5a3a1a"
          strokeWidth={1.2}
        />
      ))}
      {/* 竖线 */}
      {Array.from({ length: FILES }, (_, f) => {
        const x = PAD + f * CELL;
        if (f === 0 || f === FILES - 1) {
          return (
            <line
              key={`v${f}`}
              x1={x}
              y1={PAD}
              x2={x}
              y2={PAD + (RANKS - 1) * CELL}
              stroke="#5a3a1a"
              strokeWidth={1.2}
            />
          );
        }
        return (
          <g key={`v${f}`}>
            <line x1={x} y1={PAD} x2={x} y2={PAD + 4 * CELL} stroke="#5a3a1a" strokeWidth={1.2} />
            <line
              x1={x}
              y1={PAD + 5 * CELL}
              x2={x}
              y2={PAD + 9 * CELL}
              stroke="#5a3a1a"
              strokeWidth={1.2}
            />
          </g>
        );
      })}

      {palaceLines.map(([c1, r1, c2, r2], i) => {
        const [x1, y1] = xy(c1, r1);
        const [x2, y2] = xy(c2, r2);
        return (
          <line key={`p${i}`} x1={x1} y1={y1} x2={x2} y2={y2} stroke="#5a3a1a" strokeWidth={1.2} />
        );
      })}

      <text
        x={PAD + 2 * CELL}
        y={PAD + 4.55 * CELL}
        textAnchor="middle"
        fontSize={18}
        fill="#6b3f1d"
        fontFamily="'Noto Serif SC', 'Songti SC', serif"
        opacity={0.75}
      >
        楚 河
      </text>
      <text
        x={PAD + 6 * CELL}
        y={PAD + 4.55 * CELL}
        textAnchor="middle"
        fontSize={18}
        fill="#6b3f1d"
        fontFamily="'Noto Serif SC', 'Songti SC', serif"
        opacity={0.75}
      >
        漢 界
      </text>

      {/* 红方路标 (底部, 右→左 一二…九) */}
      {Array.from({ length: 9 }, (_, col) => (
        <text
          key={`rl${col}`}
          x={PAD + col * CELL}
          y={PAD + 9 * CELL + 22}
          textAnchor="middle"
          fontSize={13}
          fill="#8b4513"
          fontWeight={600}
        >
          {redRoadLabel(col)}
        </text>
      ))}
      {/* 黑方路标 (顶部, 左→右 1…9) */}
      {Array.from({ length: 9 }, (_, col) => (
        <text
          key={`bl${col}`}
          x={PAD + col * CELL}
          y={PAD - 14}
          textAnchor="middle"
          fontSize={13}
          fill="#333"
          fontWeight={600}
        >
          {blackRoadLabel(col)}
        </text>
      ))}

      {/* PV / 最佳着 */}
      {pvSegments.map((s, i) => (
        <line
          key={`pv${i}`}
          x1={s.x1}
          y1={s.y1}
          x2={s.x2}
          y2={s.y2}
          stroke="#2a6fdb"
          strokeWidth={3}
          strokeOpacity={0.18 + i * 0.06}
          strokeLinecap="round"
        />
      ))}
      {from && (
        <circle
          cx={xy(from.col, from.row)[0]}
          cy={xy(from.col, from.row)[1]}
          r={CELL * 0.42}
          fill="none"
          stroke="#2a6fdb"
          strokeWidth={3}
        />
      )}
      {to && (
        <circle
          cx={xy(to.col, to.row)[0]}
          cy={xy(to.col, to.row)[1]}
          r={CELL * 0.42}
          fill="#2a6fdb"
          fillOpacity={0.22}
          stroke="#2a6fdb"
          strokeWidth={3}
        />
      )}
      {from && to && (() => {
        const [x1, y1] = xy(from.col, from.row);
        const [x2, y2] = xy(to.col, to.row);
        const dx = x2 - x1;
        const dy = y2 - y1;
        const len = Math.hypot(dx, dy) || 1;
        const sh = CELL * 0.38;
        return (
          <g>
            <defs>
              <marker id="arrow" markerWidth="8" markerHeight="8" refX="6" refY="3" orient="auto">
                <path d="M0,0 L6,3 L0,6 Z" fill="#2a6fdb" />
              </marker>
            </defs>
            <line
              x1={x1 + (dx / len) * sh}
              y1={y1 + (dy / len) * sh}
              x2={x2 - (dx / len) * sh}
              y2={y2 - (dy / len) * sh}
              stroke="#2a6fdb"
              strokeWidth={3.5}
              strokeLinecap="round"
              markerEnd="url(#arrow)"
            />
          </g>
        );
      })()}

      {/* 落点预览 */}
      {mode === 'edit' && ghost && (
        <circle
          cx={xy(ghost.col, ghost.row)[0]}
          cy={xy(ghost.col, ghost.row)[1]}
          r={CELL * 0.2}
          fill="#2a6fdb"
          opacity={0.35}
        />
      )}

      {/* 棋子 */}
      {grid.map((row, r) =>
        row.map((code, f) => {
          if (!code) return null;
          if (dragging && dragging.fromCol === f && dragging.fromRank === displayRowToRank(r)) {
            return null; // 拖动中原位隐藏
          }
          const [x, y] = xy(f, r);
          const red = code === code.toUpperCase();
          const r0 = CELL * 0.4;
          const rank = displayRowToRank(r);
          return (
            <g
              key={`p${r}${f}`}
              transform={`translate(${x},${y})`}
              style={{ cursor: mode === 'edit' ? 'grab' : 'default' }}
              onPointerDown={(e) => onPointerDownPiece(e, f, rank, code)}
              onDoubleClick={(e) => onDoubleClick(e, f, rank)}
            >
              <circle
                r={r0}
                fill={red ? '#fff8f0' : '#1a1a1a'}
                stroke={red ? '#c0392b' : '#222'}
                strokeWidth={2.5}
              />
              <circle
                r={r0 - 4}
                fill="none"
                stroke={red ? '#c0392b' : '#eee'}
                strokeWidth={1}
                opacity={0.55}
              />
              <text
                textAnchor="middle"
                dominantBaseline="central"
                fontSize={22}
                fontWeight={700}
                fill={red ? '#c0392b' : '#f5f5f5'}
                fontFamily="'Noto Serif SC', 'Songti SC', serif"
                style={{ pointerEvents: 'none' }}
              >
                {PIECE_GLYPH[code]}
              </text>
            </g>
          );
        }),
      )}

      {/* 拖动中的棋子 */}
      {dragging && (
        <g transform={`translate(${dragging.x},${dragging.y})`} opacity={0.9} style={{ pointerEvents: 'none' }}>
          <circle
            r={CELL * 0.4}
            fill={dragging.code === dragging.code.toUpperCase() ? '#fff8f0' : '#1a1a1a'}
            stroke={dragging.code === dragging.code.toUpperCase() ? '#c0392b' : '#222'}
            strokeWidth={2.5}
          />
          <text
            textAnchor="middle"
            dominantBaseline="central"
            fontSize={22}
            fontWeight={700}
            fill={dragging.code === dragging.code.toUpperCase() ? '#c0392b' : '#f5f5f5'}
            fontFamily="'Noto Serif SC', 'Songti SC', serif"
          >
            {PIECE_GLYPH[dragging.code]}
          </text>
        </g>
      )}
    </svg>
  );
}
