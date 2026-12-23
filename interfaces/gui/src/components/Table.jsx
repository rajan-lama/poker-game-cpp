import { phaseTitle } from '../lib/events.js';
import Actions from './Actions.jsx';
import CardView from './CardView.jsx';
import EventLog from './EventLog.jsx';
import Hand from './Hand.jsx';
import History from './History.jsx';
import Seat from './Seat.jsx';

const BOARD_SLOTS = 5;

export default function Table({ view, lines, busy, onAct, onDraw, loadHistory }) {
  const hasBoard = view.variant !== 'draw';
  const you = view.you;
  const drawing = view.phase === 'draw' && you.maxDiscards !== null;
  const myTurnToBet = you.isTurn && you.legalActions;
  const waitingFor = view.players.find((p) => p.id === view.currentPlayer)?.name;

  return (
    <div className="table-screen">
      <header className="status">
        <div>
          <strong>{phaseTitle(view.phase)}</strong>
          <span className="muted"> · hand {view.hand}</span>
        </div>
        <div className="pot">Pot {view.pot}{view.currentBet > 0 && <span className="muted"> · to match {view.currentBet}</span>}</div>
      </header>

      {hasBoard && (
        <div className="board" aria-label="Community cards">
          {Array.from({ length: BOARD_SLOTS }, (_, i) => (
            <CardView key={i} card={view.board[i] ?? null} />
          ))}
        </div>
      )}

      <div className="seats">
        {view.players.map((player) => (
          <Seat key={player.id} player={player} isTurn={player.id === view.currentPlayer} isYou={player.id === you.id} />
        ))}
      </div>

      <section className="you-panel" aria-label="Your hand">
        <div className="you-name">{you.name}</div>
        <Hand cards={you.cards} drawing={drawing} maxDiscards={you.maxDiscards ?? 0} onDraw={onDraw} busy={busy} />
        {myTurnToBet && <Actions legal={you.legalActions} onAct={onAct} busy={busy} />}
        {!you.isTurn && view.handInProgress && waitingFor && <p className="muted">Waiting for {waitingFor}…</p>}
      </section>

      <EventLog lines={lines} />
      <History load={loadHistory} players={view.players} version={`${view.hand}:${view.handInProgress}`} />
    </div>
  );
}
