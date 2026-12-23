import CardView from './CardView.jsx';

function badges(player, isTurn) {
  const out = [];
  if (player.bot) out.push(['CPU', 'blind']);
  if (player.isDealer) out.push(['D', 'dealer']);
  if (player.isSmallBlind) out.push(['SB', 'blind']);
  if (player.isBigBlind) out.push(['BB', 'blind']);
  if (player.handStatus === 'folded') out.push(['Folded', 'folded']);
  if (player.handStatus === 'allIn') out.push(['All-in', 'allin']);
  if (player.seatStatus === 'eliminated') out.push(['Out', 'folded']);
  if (isTurn) out.push(['To act', 'turn']);
  return out;
}

/** One player at the table: name, chips, bet, status, and either face-down cards or revealed cards at showdown. */
export default function Seat({ player, isTurn, isYou }) {
  const classes = ['seat', isTurn && 'turn', isYou && 'you', player.handStatus === 'folded' && 'folded', player.seatStatus === 'eliminated' && 'out']
    .filter(Boolean)
    .join(' ');
  return (
    <div className={classes}>
      <div className="seat-name">{player.name}</div>
      <div className="seat-chips">{player.chips}</div>
      <div className="seat-badges">
        {badges(player, isTurn).map(([text, kind]) => (
          <span key={text} className={`badge ${kind}`}>{text}</span>
        ))}
      </div>
      {player.roundBet > 0 && <div className="seat-bet">bet {player.roundBet}</div>}
      <div className="seat-cards">
        {player.revealedCards
          ? player.revealedCards.map((c) => <CardView key={c} card={c} small />)
          : player.handStatus !== 'folded' && player.seatStatus !== 'eliminated' && !isYou
            ? Array.from({ length: player.cardCount }, (_, i) => <CardView key={i} faceDown small />)
            : null}
      </div>
    </div>
  );
}
