import { useCallback, useEffect, useRef, useState } from 'react';
import Invites from './Invites.jsx';
import Table from './Table.jsx';
import { api } from '../lib/api.js';
import { nextLines } from '../lib/events.js';
import { errorMessage } from '../lib/messages.js';
import { LONG_POLL_SECONDS, pollDelay } from '../lib/seat.js';

const FATAL = new Set(['unauthorized', 'gameNotFound']);

/** One player on their own device. It long-polls the server for changes and never shows anyone else's cards. */
export default function SeatApp({ gameId, token, invites, onLeave }) {
  const [view, setView] = useState(null);
  const [lines, setLines] = useState([]);
  const [error, setError] = useState(null);
  const [fatal, setFatal] = useState(null);
  const [online, setOnline] = useState(true);
  const [busy, setBusy] = useState(false);
  const [showInvites, setShowInvites] = useState(false);
  const lastSeq = useRef(0);
  const wasMyTurn = useRef(false);

  const ingest = useCallback((state) => {
    // A reply older than what is already shown (a slow poll overtaken by an action) must not roll the screen back.
    if (state.lastSeq < lastSeq.current) return;
    lastSeq.current = state.lastSeq;
    setView(state);
    setLines((current) => nextLines(current, state));
  }, []);

  // The poll loop: one held request at a time, stopped for good if the seat is invalid.
  useEffect(() => {
    let stopped = false;
    let timer = null;
    let joined = false;
    const abort = new AbortController();
    const tick = async () => {
      const since = lastSeq.current;
      const started = Date.now();
      let changed = false;
      try {
        // The first request must answer at once, so it asks for no wait.
        const state = await api.state(gameId, token, since, { wait: joined ? LONG_POLL_SECONDS : 0, signal: abort.signal });
        if (stopped) return;
        changed = !joined || state.lastSeq > since;
        joined = true;
        ingest(state);
        setOnline(true);
      } catch (e) {
        if (FATAL.has(e.code)) {
          stopped = true;
          setFatal(e.code);
          return;
        }
        if (stopped) return;
        setOnline(false);
        timer = setTimeout(tick, pollDelay({ changed: false, elapsedMs: 0, hidden: document.hidden }));
        return;
      }
      if (!stopped) timer = setTimeout(tick, pollDelay({ changed, elapsedMs: Date.now() - started, hidden: document.hidden }));
    };
    tick();
    return () => {
      stopped = true;
      clearTimeout(timer);
      abort.abort();
    };
  }, [gameId, token, ingest]);

  // Tell the player when it becomes their turn: the tab title, and a short vibration on phones that support it.
  const myTurn = Boolean(view?.you.isTurn);
  useEffect(() => {
    document.title = myTurn ? '● Your turn — Poker' : 'Poker';
    // Browsers only allow vibration after the page has been tapped; calling earlier just logs a warning.
    if (myTurn && !wasMyTurn.current && navigator.userActivation?.hasBeenActive) navigator.vibrate?.(200);
    wasMyTurn.current = myTurn;
    return () => {
      document.title = 'Poker';
    };
  }, [myTurn]);

  const run = async (job) => {
    setBusy(true);
    setError(null);
    try {
      ingest(await job());
    } catch (e) {
      if (FATAL.has(e.code)) setFatal(e.code);
      // Two players pressing "deal" together is harmless: the second is told a hand is running, and the poll shows it.
      else if (e.code !== 'handInProgress') setError(errorMessage(e.code));
    } finally {
      setBusy(false);
    }
  };
  const act = (action) => run(() => api.act(gameId, token, action, lastSeq.current));
  const draw = (discard) => run(() => api.draw(gameId, token, discard, lastSeq.current));
  const deal = () => run(() => api.startHand(gameId, token, lastSeq.current));

  if (fatal) {
    return (
      <div className="center">
        <div className="error">{errorMessage(fatal)}</div>
        <button type="button" className="btn" onClick={onLeave}>Back</button>
      </div>
    );
  }
  if (!view) return <div className="center">{online ? 'Joining…' : errorMessage('network')}</div>;

  const notStarted = view.hand === 0;
  const handOver = view.phase === 'completed';
  const winner = view.players.find((p) => p.seatStatus !== 'eliminated');

  return (
    <>
      <div className="seat-bar">
        <span>
          You are <strong>{view.you.name}</strong>
        </span>
        <span className={online ? 'conn ok' : 'conn bad'}>{online ? 'live' : 'reconnecting…'}</span>
        {invites && (
          <button type="button" className="link" onClick={() => setShowInvites((s) => !s)}>
            {showInvites ? 'Hide invites' : 'Invites'}
          </button>
        )}
      </div>
      {invites && (showInvites || notStarted) && <Invites gameId={gameId} players={invites} />}

      {notStarted ? (
        <div className="center column">
          <p>{invites ? 'When everyone has joined, deal the first hand.' : 'Waiting for the first hand to be dealt…'}</p>
          <ul className="roster">
            {view.players.map((p) => (
              <li key={p.id}>{p.name}</li>
            ))}
          </ul>
          <button type="button" className="btn primary big" disabled={busy} onClick={deal}>
            Deal first hand
          </button>
        </div>
      ) : (
        <Table view={view} lines={lines} busy={busy} onAct={act} onDraw={draw} loadHistory={() => api.history(gameId, token)} />
      )}

      {error && (
        <div className="toast error" role="alert">
          {error}
        </div>
      )}
      {handOver && (
        <div className="result-bar">
          {view.sessionOver ? (
            <strong>Game over — {winner?.name} wins!</strong>
          ) : (
            <button type="button" className="btn primary big" disabled={busy} onClick={deal}>
              Deal next hand
            </button>
          )}
        </div>
      )}
    </>
  );
}
