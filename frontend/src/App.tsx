import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import Board from './Board';
import { streamAnalyze } from './api';
import type { InfoLine } from './types';
import {
  type Grid,
  type PieceCode,
  type Side,
  START_FEN,
  EMPTY_FEN,
  RED_PALETTE,
  BLACK_PALETTE,
  PIECE_GLYPH,
  PIECE_NAME,
  STANDARD_COUNT,
  remainingInBox,
  parseFen,
  toFen,
  listPieces,
  formatEngineMoveChinese,
  formatPvChinese,
  displayRowToRank,
  rankToDisplayRow,
} from './xiangqi';

const ENDGAME_FEN = '3k5/9/9/9/9/9/9/9/9/R3K4 w - - 0 1';
const DEMO_FEN = '5k3/3Na4/3a5/9/9/9/9/4K4/9/3A1A3 w - - 0 1';

function formatScore(info: InfoLine | null, side: Side): string {
  if (!info) return '—';
  const s = info.score;
  if (s.mate !== undefined) {
    const m = s.mate;
    if (m === 0) return '已杀';
    const who = m > 0 ? (side === 'r' ? '红' : '黑') : side === 'r' ? '黑' : '红';
    return `${who}杀 ${Math.abs(m)}`;
  }
  if (s.cp !== undefined) {
    const v = s.cp / 100;
    const sign = v > 0 ? '+' : '';
    return `${sign}${v.toFixed(2)}`;
  }
  return '—';
}

function softWarnings(grid: Grid): string[] {
  const w: string[] = [];
  let redK = 0;
  let blackK = 0;
  for (let row = 0; row < 10; ++row) {
    for (let col = 0; col < 9; ++col) {
      const p = grid[row][col];
      if (!p) continue;
      const rank = displayRowToRank(row);
      if (p === 'K') {
        ++redK;
        if (col < 3 || col > 5 || rank < 1 || rank > 3) w.push('红帅宜在九宫内');
      }
      if (p === 'k') {
        ++blackK;
        if (col < 3 || col > 5 || rank < 8 || rank > 10) w.push('黑将宜在九宫内');
      }
      if (p === 'A' && (col < 3 || col > 5 || rank > 3)) w.push('红仕宜在九宫内');
      if (p === 'a' && (col < 3 || col > 5 || rank < 8)) w.push('黑士宜在九宫内');
      if (p === 'B' && rank > 5) w.push('红相不过河');
      if (p === 'b' && rank < 6) w.push('黑象不过河');
    }
  }
  if (redK !== 1) w.push(redK === 0 ? '缺少红帅' : '红帅多于1枚');
  if (blackK !== 1) w.push(blackK === 0 ? '缺少黑将' : '黑将多于1枚');
  return [...new Set(w)];
}

function PieceChip({
  code,
  remain,
  selected,
  onDragStart,
}: {
  code: PieceCode;
  remain: number;
  selected: boolean;
  onDragStart: (code: PieceCode) => void;
}) {
  const red = code === code.toUpperCase();
  const disabled = remain <= 0;
  return (
    <button
      type="button"
      className={`chip ${red ? 'chip-red' : 'chip-black'}${selected ? ' chip-selected' : ''}${disabled ? ' chip-disabled' : ''}`}
      draggable={!disabled}
      disabled={disabled}
      title={`${PIECE_NAME[code]} 剩余${remain}/${STANDARD_COUNT[code]}`}
      onDragStart={(e) => {
        if (disabled) {
          e.preventDefault();
          return;
        }
        e.dataTransfer.setData('text/piece', code);
        e.dataTransfer.effectAllowed = 'copy';
        onDragStart(code);
      }}
      onClick={() => {
        if (!disabled) onDragStart(code);
      }}
    >
      <span className="chip-glyph">{PIECE_GLYPH[code]}</span>
      <span className="chip-name">{PIECE_NAME[code]}</span>
      <span className="chip-count">×{remain}</span>
    </button>
  );
}

export default function App() {
  const init = parseFen(EMPTY_FEN);
  const [grid, setGrid] = useState<Grid>(init.grid);
  const [side, setSide] = useState<Side>('r');
  const [mode, setMode] = useState<'view' | 'edit'>('edit');
  const [depth, setDepth] = useState(14);
  const [analyzing, setAnalyzing] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [info, setInfo] = useState<InfoLine | null>(null);
  const [bestMove, setBestMove] = useState<string | null>(null);
  const [history, setHistory] = useState<InfoLine[]>([]);
  const [dragCode, setDragCode] = useState<PieceCode | null>(null);
  const [hoverLabel, setHoverLabel] = useState<string | null>(null);
  const [fenText, setFenText] = useState(EMPTY_FEN);
  const abortRef = useRef<AbortController | null>(null);

  const fen = useMemo(() => toFen(grid, side), [grid, side]);
  const warnings = useMemo(() => softWarnings(grid), [grid]);
  const pieceList = useMemo(() => listPieces(grid), [grid]);

  const bestMoveCn = useMemo(
    () => (bestMove ? formatEngineMoveChinese(fen, bestMove) : null),
    [bestMove, fen],
  );
  const pvCn = useMemo(
    () => (info?.pv?.length ? formatPvChinese(fen, info.pv) : []),
    [info, fen],
  );

  const loadFen = useCallback((f: string) => {
    try {
      const { grid: g, side: s } = parseFen(f);
      setGrid(g);
      setSide(s);
      setFenText(toFen(g, s));
      setInfo(null);
      setBestMove(null);
      setHistory([]);
      setError(null);
    } catch {
      setError('FEN 解析失败');
    }
  }, []);

  const syncFenText = useCallback(() => {
    setFenText(toFen(grid, side));
  }, [grid, side]);

  const stop = useCallback(() => {
    abortRef.current?.abort();
    abortRef.current = null;
    setAnalyzing(false);
  }, []);

  const analyze = useCallback(async () => {
    stop();
    setError(null);
    setInfo(null);
    setBestMove(null);
    setHistory([]);
    setMode('view');
    setAnalyzing(true);
    const ac = new AbortController();
    abortRef.current = ac;
    const f = toFen(grid, side);
    setFenText(f);
    try {
      await streamAnalyze(
        f,
        depth,
        (e) => {
          if (e.type === 'info') {
            setInfo(e);
            setHistory((h) => {
              const next = [...h, e];
              return next.length > 40 ? next.slice(-40) : next;
            });
            if (e.pv[0]) setBestMove(e.pv[0]);
          } else if (e.type === 'bestmove') {
            setBestMove(e.move);
          } else if (e.type === 'error') {
            setError(e.message);
          }
        },
        ac.signal,
      );
    } catch (err) {
      if ((err as Error).name !== 'AbortError') {
        setError((err as Error).message || '分析失败');
      }
    } finally {
      setAnalyzing(false);
      abortRef.current = null;
    }
  }, [grid, side, depth, stop]);

  const onPlace = useCallback((col: number, rank: number, code: PieceCode | null) => {
    setGrid((g) => {
      const next = g.map((row) => [...row]);
      const row = rankToDisplayRow(rank);
      const prev = next[row][col];
      // 从棋盒放入: 受标准数量限制; 覆盖己方同种不占额外名额
      if (code) {
        const remain = remainingInBox(g, code);
        // 若落点原是同种, 等于换位到自己, 允许; 否则需 remain>0
        if (prev !== code && remain <= 0) return g;
      }
      next[row][col] = code;
      return next;
    });
    setDragCode(null);
    setInfo(null);
    setBestMove(null);
  }, []);

  const onMovePiece = useCallback(
    (fromCol: number, fromRank: number, toCol: number, toRank: number) => {
      setGrid((g) => {
        const next = g.map((row) => [...row]);
        const fr = rankToDisplayRow(fromRank);
        const tr = rankToDisplayRow(toRank);
        const p = next[fr][fromCol];
        if (!p) return g;
        // 盘内移动: 吃子会释放被吃方名额, 不增加己方名额
        next[fr][fromCol] = null;
        next[tr][toCol] = p;
        return next;
      });
      setInfo(null);
      setBestMove(null);
    },
    [],
  );

  const onRemove = useCallback((col: number, rank: number) => {
    setGrid((g) => {
      const next = g.map((row) => [...row]);
      next[rankToDisplayRow(rank)][col] = null;
      return next;
    });
    setInfo(null);
    setBestMove(null);
  }, []);

  const [lang, setLang] = useState<'zh' | 'en'>(() => {
    try {
      const s = localStorage.getItem('cos.site.lang');
      return s === 'en' ? 'en' : 'zh';
    } catch {
      return 'zh';
    }
  });
  const t = (zh: string, en: string) => (lang === 'zh' ? zh : en);
  useEffect(() => {
    document.documentElement.lang = lang === 'zh' ? 'zh-CN' : 'en';
    try {
      localStorage.setItem('cos.site.lang', lang);
    } catch {
      /* ignore */
    }
  }, [lang]);

  return (
    <>
    <header className="cos-chrome">
      <a className="cos-chrome-brand" href="https://contextlm.top">
        <img
          src="/brand/context-os-mark.svg"
          alt=""
          width={28}
          height={28}
          className="cos-chrome-mark"
        />
        <span>Context-OS</span>
      </a>
      <nav className="cos-chrome-nav" aria-label={t('产品家族', 'Product family')}>
        <a href={`https://app.contextlm.top/login?next=${encodeURIComponent('/dashboard')}`}>
          {t('应用', 'App')}
        </a>
        <a href="https://app.contextlm.top/desktop">{t('客户端', 'Client')}</a>
        <a href="https://blog.contextlm.top">{t('博客', 'Blog')}</a>
        <a href="https://whyimright.contextlm.top">Why I Am Right</a>
        <span className="active">{t('象棋', 'Xiangqi')}</span>
        <span className="cos-lang-switch" role="group" aria-label="Language">
          <button type="button" className={lang === 'zh' ? 'active' : ''} onClick={() => setLang('zh')}>
            中文
          </button>
          <button type="button" className={lang === 'en' ? 'active' : ''} onClick={() => setLang('en')}>
            EN
          </button>
        </span>
      </nav>
    </header>
    <div className="app">
      <header className="header">
        <h1>{t('象棋残局破解器', 'Xiangqi endgame solver')}</h1>
        <p className="sub">
          {t('拖拽布棋 · 标准术语坐标 · 引擎分析', 'Drag pieces · standard notation · engine analysis')}
        </p>
      </header>

      <main className="main">
        <section className="board-col">
          <div className="board-panel">
            <Board
              grid={grid}
              mode={mode}
              bestMove={bestMove}
              pv={info?.pv}
              onPlace={onPlace}
              onMovePiece={onMovePiece}
              onRemove={onRemove}
              dragCode={dragCode}
              onHover={setHoverLabel}
            />
          </div>
          <div className="coord-bar">
            <span className="coord-hint">
              路标：底边红方「一→九」（右→左），顶边黑方「1→9」（左→右）
            </span>
            {hoverLabel && <span className="hover-sq">当前交叉点：{hoverLabel}</span>}
          </div>

          {mode === 'edit' && (
            <div className="palette card">
              <div className="palette-row">
                <span className="palette-label">红方棋盒</span>
                {RED_PALETTE.map((c) => (
                  <PieceChip
                    key={c}
                    code={c}
                    remain={remainingInBox(grid, c)}
                    selected={dragCode === c}
                    onDragStart={setDragCode}
                  />
                ))}
              </div>
              <div className="palette-row">
                <span className="palette-label">黑方棋盒</span>
                {BLACK_PALETTE.map((c) => (
                  <PieceChip
                    key={c}
                    code={c}
                    remain={remainingInBox(grid, c)}
                    selected={dragCode === c}
                    onDragStart={setDragCode}
                  />
                ))}
              </div>
              <p className="palette-tip">
                标准一副：1帅/将·2仕士·2相象·2马·2车·2炮·5兵卒。拖到交叉点落子；盘上拖动改位；
                <strong>拖出棋盘或双击</strong>均可删除。
                {dragCode && remainingInBox(grid, dragCode) > 0 && (
                  <strong>
                    {' '}
                    已选：{PIECE_NAME[dragCode]}（剩余{remainingInBox(grid, dragCode)}，点交叉点或拖入）
                  </strong>
                )}
              </p>
            </div>
          )}
        </section>

        <section className="side-panel">
          <div className="card">
            <div className="row between">
              <span className="label" style={{ margin: 0 }}>
                模式
              </span>
              <div className="row" style={{ margin: 0 }}>
                <button
                  type="button"
                  className={`btn ${mode === 'edit' ? 'primary' : 'ghost'}`}
                  onClick={() => {
                    stop();
                    setMode('edit');
                    setDragCode(null);
                  }}
                  disabled={analyzing}
                >
                  布棋
                </button>
                <button
                  type="button"
                  className={`btn ${mode === 'view' ? 'primary' : 'ghost'}`}
                  onClick={() => {
                    setMode('view');
                    setDragCode(null);
                    syncFenText();
                  }}
                >
                  分析
                </button>
              </div>
            </div>
            <div className="row">
              <button type="button" className="btn ghost" onClick={() => loadFen(START_FEN)}>
                初始局面
              </button>
              <button type="button" className="btn ghost" onClick={() => loadFen(EMPTY_FEN)}>
                清空
              </button>
              <button type="button" className="btn ghost" onClick={() => loadFen(ENDGAME_FEN)}>
                单车胜单将
              </button>
              <button type="button" className="btn ghost" onClick={() => loadFen(DEMO_FEN)}>
                马仕例
              </button>
            </div>
            <div className="row between">
              <span className="label" style={{ margin: 0 }}>
                行棋方
              </span>
              <div className="row" style={{ margin: 0 }}>
                <button
                  type="button"
                  className={`btn ${side === 'r' ? 'primary' : 'ghost'}`}
                  onClick={() => setSide('r')}
                >
                  红先
                </button>
                <button
                  type="button"
                  className={`btn ${side === 'b' ? 'primary' : 'ghost'}`}
                  onClick={() => setSide('b')}
                >
                  黑先
                </button>
              </div>
            </div>
          </div>

          <div className="card">
            <label className="label" htmlFor="fen-input">局面 FEN（可粘贴）</label>
            <textarea
              id="fen-input"
              className="fen-input"
              rows={3}
              value={mode === 'edit' ? fen : fenText}
              onChange={(e) => setFenText(e.target.value)}
              onBlur={() => {
                if (fenText.trim() !== fen) loadFen(fenText);
              }}
              spellCheck={false}
            />
            <div className="row">
              <button
                type="button"
                className="btn ghost"
                onClick={() => {
                  void navigator.clipboard?.writeText(fen);
                }}
              >
                复制 FEN
              </button>
              <button type="button" className="btn ghost" onClick={() => loadFen(fenText)}>
                应用 FEN
              </button>
            </div>
          </div>

          {warnings.length > 0 && (
            <div className="card warn-card">
              <label className="label">局面提示（不阻止分析）</label>
              <ul className="warn-list">
                {warnings.map((x) => (
                  <li key={x}>{x}</li>
                ))}
              </ul>
            </div>
          )}

          <div className="card">
            <label className="label">盘面棋子（标准术语）</label>
            <div className="piece-list">
              {pieceList.length === 0 && <span className="muted">空棋盘</span>}
              {pieceList.map((p) => (
                <span key={`${p.code}${p.col}${p.rank}`} className="piece-tag">
                  {p.term}
                </span>
              ))}
            </div>
          </div>

          <div className="card">
            <div className="row between">
              <label className="label" style={{ margin: 0 }}>
                搜索深度
                <input
                  className="depth"
                  type="number"
                  min={1}
                  max={40}
                  value={depth}
                  onChange={(e) => setDepth(Number(e.target.value) || 1)}
                />
              </label>
              <span className="side-badge" data-side={side}>
                {side === 'r' ? '红方行棋' : '黑方行棋'}
              </span>
            </div>
            <div className="row">
              {!analyzing ? (
                <button type="button" className="btn primary" onClick={analyze}>
                  开始分析
                </button>
              ) : (
                <button type="button" className="btn danger" onClick={stop}>
                  停止
                </button>
              )}
            </div>
            {error && <div className="error">{error}</div>}
          </div>

          <div className="card stats">
            <div className="stat">
              <span className="stat-label">评分</span>
              <span className="stat-value score">{formatScore(info, side)}</span>
            </div>
            <div className="stat">
              <span className="stat-label">深度</span>
              <span className="stat-value">
                {info ? `${info.depth}${info.seldepth ? `/${info.seldepth}` : ''}` : '—'}
              </span>
            </div>
            <div className="stat">
              <span className="stat-label">节点</span>
              <span className="stat-value">{info ? info.nodes.toLocaleString() : '—'}</span>
            </div>
            <div className="stat">
              <span className="stat-label">最佳着</span>
              <span className="stat-value">
                {bestMoveCn ?? '—'}
                {bestMove && <span className="mono muted small"> ({bestMove})</span>}
              </span>
            </div>
          </div>

          <div className="card">
            <label className="label">主变（中式记谱）</label>
            <div className="pv">
              {pvCn.length
                ? pvCn.map((m, i) => (
                    <span key={`${m}-${i}`} className="pv-move">
                      {m}
                    </span>
                  ))
                : <span className="muted">分析后显示</span>}
            </div>
          </div>

          <div className="card">
            <label className="label">迭代加深历史</label>
            <div className="history">
              {history.length === 0 && <span className="muted">暂无</span>}
              {[...history].reverse().map((h, i) => (
                <div key={`${h.depth}-${h.nodes}-${i}`} className="hist-row">
                  <span className="mono">d{h.depth}</span>
                  <span className="mono">{formatScore(h, side)}</span>
                  <span className="muted">
                    {h.pv[0] ? formatEngineMoveChinese(fen, h.pv[0]) : ''}
                  </span>
                </div>
              ))}
            </div>
          </div>
        </section>
      </main>
    </div>
    <footer className="cos-chrome-footer" aria-label={t('站点页脚', 'Site footer')}>
      <span className="cos-chrome-footer-brand">{t('象棋 · Context-OS', 'Xiangqi · Context-OS')}</span>
      <nav className="cos-chrome-footer-nav">
        <a href="https://contextlm.top">{t('主页', 'Home')}</a>
        <a href={`https://app.contextlm.top/login?next=${encodeURIComponent('/dashboard')}`}>
          {t('应用', 'App')}
        </a>
        <a href="https://app.contextlm.top/desktop">{t('客户端', 'Client')}</a>
        <a href="https://blog.contextlm.top">{t('博客', 'Blog')}</a>
        <a href="https://whyimright.contextlm.top">Why I Am Right</a>
      </nav>
    </footer>
    </>
  );
}
