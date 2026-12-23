// Turns server events into sentences. Names come from the current player list; the client decides no game rules.

const PHASE_TITLES = {
  preFlop: 'Pre-flop',
  flop: 'Flop',
  turn: 'Turn',
  river: 'River',
  firstBettingRound: 'First betting round',
  draw: 'The draw',
  secondBettingRound: 'Second betting round',
  showdown: 'Showdown',
  completed: 'Hand complete',
  waiting: 'Waiting to deal',
};

export function phaseTitle(phase) {
  return PHASE_TITLES[phase] ?? phase;
}

function nameMap(players) {
  const names = new Map();
  for (const p of players) names.set(p.id, p.name);
  return (id) => names.get(id) ?? 'Someone';
}

function describeAction(action) {
  switch (action.type) {
    case 'fold': return 'folds';
    case 'check': return 'checks';
    case 'call': return 'calls';
    case 'bet': return `bets ${action.amount}`;
    case 'raise': return `raises to ${action.amount}`;
    case 'allIn': return 'goes all-in';
    default: return 'acts';
  }
}

/** One short line for an event, or null for events that need no text (bookkeeping). */
export function narrate(event, players) {
  const who = nameMap(players);
  switch (event.type) {
    case 'handStarted': return `Hand ${event.hand} — ${who(event.dealer)} has the button.`;
    case 'forcedBet': {
      const what = { ante: 'the ante', smallBlind: 'the small blind', bigBlind: 'the big blind' }[event.kind];
      return `${who(event.player)} posts ${what} (${event.amount}).`;
    }
    case 'communityCards': return `Board: ${event.cards.join(' ')}`;
    case 'playerActed': {
      const suffix = event.allIn && event.action.type !== 'allIn' ? ' (all-in)' : '';
      return `${who(event.player)} ${describeAction(event.action)}${suffix}.`;
    }
    case 'playerDrew':
      return event.count === 0
        ? `${who(event.player)} stands pat.`
        : `${who(event.player)} draws ${event.count} card${event.count === 1 ? '' : 's'}.`;
    case 'showdown':
      return event.hands.map((h) => `${who(h.player)}: ${h.cards.join(' ')} — ${h.handName}`).join('\n');
    case 'wonWithoutShowdown': return `${who(event.player)} wins; everyone else folded.`;
    case 'uncalledBetReturned': return `${event.amount} returned to ${who(event.player)}.`;
    case 'potAwarded': {
      const pot = event.pot === 0 ? 'the main pot' : `side pot ${event.pot}`;
      return `${who(event.player)} wins ${event.amount} from ${pot}.`;
    }
    case 'eliminated': return `${who(event.player)} is out of the game.`;
    default: return null;
  }
}

/** Narrates a batch of events in order, labelling each board reveal with its street (Flop, Turn, River). */
export function narrateAll(events, players) {
  const streets = { flop: 'Flop', turn: 'Turn', river: 'River' };
  let street = 'Board';
  const lines = [];
  for (const event of events) {
    if (event.type === 'phaseChanged' && streets[event.to]) street = streets[event.to];
    const text = event.type === 'communityCards' ? `${street}: ${event.cards.join(' ')}` : narrate(event, players);
    if (text) lines.push({ seq: event.seq, text });
  }
  return lines;
}

/**
 * Merges the events of a new state response into the narrated lines. A new hand starts a fresh list, and lines
 * that were already shown (the same events arriving in two overlapping responses) are not added twice.
 */
export function nextLines(current, state, maxLines = 80) {
  let log = state.log;
  const handStart = log.map((e) => e.type).lastIndexOf('handStarted');
  if (handStart >= 0) log = log.slice(handStart);
  const base = handStart >= 0 ? [] : current;
  const shown = base.length ? base[base.length - 1].seq : 0;
  const fresh = narrateAll(log, state.players).filter((line) => line.seq > shown);
  return [...base, ...fresh].slice(-maxLines);
}

/** Finished hands, newest first, as narrated lines. The server has already removed other players' cards. */
export function historyLines(hands, players) {
  return [...hands].reverse().map(({ hand, log }) => {
    const own = log.find((e) => e.type === 'privateCardsDealt');
    const cards = own ? [{ seq: own.seq, text: `Your cards: ${own.cards.join(' ')}` }] : [];
    const lines = [...cards, ...narrateAll(log, players)].sort((a, b) => a.seq - b.seq);
    return { hand, lines };
  });
}
