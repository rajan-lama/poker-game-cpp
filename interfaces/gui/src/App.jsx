import { useCallback, useEffect, useRef, useState } from 'react';
import Cover from './components/Cover.jsx';
import SeatApp from './components/SeatApp.jsx';
import Setup from './components/Setup.jsx';
import Table from './components/Table.jsx';
import { ArtworkContext, useArtworkProbe } from './artwork.js';
import { api } from './lib/api.js';
import { nextLines } from './lib/events.js';
import { errorMessage } from './lib/messages.js';
import { joinHash, parseJoinHash } from './lib/seat.js';

const STORAGE_KEY = 'poker.session';
const SEAT_KEY = 'poker.seat';
const INVITES_KEY = 'poker.invites';

function loadSession() {
  try {
    return JSON.parse(localStorage.getItem(STORAGE_KEY)) ?? null;
  } catch {
    return null;
  }
}

function loadJson(key) {
  try {
    return JSON.parse(localStorage.getItem(key)) ?? null;
  } catch {
    return null;
  }
}

/** The seat this device plays: from a join link, else the one remembered from last time. */
function initialSeat() {
  const fromLink = parseJoinHash(window.location.hash);
  if (fromLink) {
    localStorage.setItem(SEAT_KEY, JSON.stringify(fromLink));
    return fromLink;
  }
  return loadJson(SEAT_KEY);
}

export default function App() {
  const artwork = useArtworkProbe();
  const [seat, setSeat] = useState(initialSeat);
  const [session, setSession] = useState(loadSession);
  const [viewerIndex, setViewerIndex] = useState(0);
  const [view, setView] = useState(null);
  const [lines, setLines] = useState([]);
  const [cover, setCover] = useState(null);   // index of the seat the device must be handed to
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState(null);
  const lastSeq = useRef(0);

  const seatIndexOf = (playerId, players = session?.players) => players.findIndex((p) => p.id === playerId);

  const ingest = useCallback((state) => {
    setView(state);
    lastSeq.current = state.lastSeq;
    setLines((current) => nextLines(current, state));
  }, []);

  const run = useCallback(async (job) => {
    setBusy(true);
    setError(null);
    try {
      return await job();
    } catch (e) {
      setError(errorMessage(e.code));
      return null;
    } finally {
      setBusy(false);
    }
  }, []);

  const forget = () => {
    localStorage.removeItem(STORAGE_KEY);
    setSession(null);
    setView(null);
    setLines([]);
    setCover(null);
    lastSeq.current = 0;
  };

  /** After a move: hand the device on if it is someone else's turn now. */
  const afterMove = (state, actorIndex, players = session.players) => {
    ingest(state);
    const next = state.handInProgress && state.currentPlayer !== null ? seatIndexOf(state.currentPlayer, players) : -1;
    setCover(next >= 0 && next !== actorIndex ? next : null);
  };

  const leaveSeat = () => {
    localStorage.removeItem(SEAT_KEY);
    if (seat) localStorage.removeItem(`${INVITES_KEY}.${seat.gameId}`);
    window.history.replaceState(null, '', window.location.pathname);
    setSeat(null);
  };

  const startGame = async (settings, mode = 'hotseat') => {
    const created = await run(() => api.createGame(settings));
    if (!created) return;
    const players = created.players;
    if (mode === 'phones') {
      // The host plays seat 1 on this device and keeps the other links to hand out.
      const host = { gameId: created.gameId, token: players[0].token };
      localStorage.setItem(`${INVITES_KEY}.${created.gameId}`, JSON.stringify(players));
      localStorage.setItem(SEAT_KEY, JSON.stringify(host));
      window.history.replaceState(null, '', `${window.location.pathname}${joinHash(host.gameId, host.token)}`);
      setSeat(host);
      return;
    }
    const started = await run(() => api.startHand(created.gameId, players[0].token));
    if (!started) return;
    const next = { gameId: created.gameId, players };
    localStorage.setItem(STORAGE_KEY, JSON.stringify(next));
    setSession(next);
    setLines([]);
    lastSeq.current = 0;
    setViewerIndex(0);
    ingest(started);
    setCover(seatIndexOf(started.currentPlayer, players));   // always cover the first deal
  };

  const dealNext = async () => {
    const token = session.players[viewerIndex].token;
    const started = await run(() => api.startHand(session.gameId, token, lastSeq.current));
    if (!started) return;
    ingest(started);
    setCover(seatIndexOf(started.currentPlayer));
  };

  const act = async (action) => {
    const token = session.players[viewerIndex].token;
    const state = await run(() => api.act(session.gameId, token, action, lastSeq.current));
    if (state) afterMove(state, viewerIndex);
  };

  const draw = async (discard) => {
    const token = session.players[viewerIndex].token;
    const state = await run(() => api.draw(session.gameId, token, discard, lastSeq.current));
    if (state) afterMove(state, viewerIndex);
  };

  const reveal = async () => {
    const index = cover;
    const state = await run(() => api.state(session.gameId, session.players[index].token, lastSeq.current));
    if (!state) return;
    setViewerIndex(index);
    ingest(state);
    setCover(null);
  };

  // Resuming a saved game after a reload: hand the device to whoever is up, without showing anyone's cards.
  useEffect(() => {
    if (!session || view || seat) return;
    (async () => {
      try {
        const state = await api.state(session.gameId, session.players[0].token, 0);
        ingest(state);
        setViewerIndex(0);
        const next = state.handInProgress ? seatIndexOf(state.currentPlayer) : -1;
        setCover(next >= 0 ? next : null);
      } catch (e) {
        setError(errorMessage(e.code));
        if (e.code === 'gameNotFound' || e.code === 'unauthorized') forget();
      }
    })();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  let screen;
  if (seat) {
    return (
      <ArtworkContext.Provider value={artwork}>
        <main className="app">
          <SeatApp
            key={`${seat.gameId}:${seat.token}`}
            gameId={seat.gameId}
            token={seat.token}
            invites={loadJson(`${INVITES_KEY}.${seat.gameId}`)}
            onLeave={leaveSeat}
          />
          <button type="button" className="link new-game" onClick={leaveSeat}>
            Leave game
          </button>
        </main>
      </ArtworkContext.Provider>
    );
  }
  if (!session) {
    screen = <Setup onStart={startGame} busy={busy} error={error} />;
  } else if (!view) {
    screen = <div className="center">{error ? <div className="error">{error}</div> : 'Loading…'}</div>;
  } else if (cover !== null) {
    screen = <Cover name={session.players[cover].name} onReveal={reveal} />;
  } else {
    const handOver = view.phase === 'completed';
    screen = (
      <>
        <Table
          view={view}
          lines={lines}
          busy={busy}
          onAct={act}
          onDraw={draw}
          loadHistory={() => api.history(session.gameId, session.players[viewerIndex].token)}
        />
        {error && <div className="toast error" role="alert">{error}</div>}
        {handOver && (
          <div className="result-bar">
            {view.sessionOver ? (
              <strong>Game over — {view.players.find((p) => p.seatStatus !== 'eliminated')?.name} wins!</strong>
            ) : (
              <button type="button" className="btn primary big" disabled={busy} onClick={dealNext}>
                Deal next hand
              </button>
            )}
          </div>
        )}
      </>
    );
  }

  return (
    <ArtworkContext.Provider value={artwork}>
      <main className="app">
        {screen}
        {session && (
          <button type="button" className="link new-game" onClick={forget}>
            New game
          </button>
        )}
      </main>
    </ArtworkContext.Provider>
  );
}
