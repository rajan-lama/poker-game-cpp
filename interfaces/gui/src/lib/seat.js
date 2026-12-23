// Links that let each player open their own seat on their own device.

const JOIN = /^#\/join\/([0-9a-f]+)\/([0-9a-f]+)$/i;

/** The seat in a "#/join/<gameId>/<token>" fragment, or null. The token stays in the fragment, which browsers never send to the server. */
export function parseJoinHash(hash) {
  const match = JOIN.exec(hash ?? '');
  return match ? { gameId: match[1], token: match[2] } : null;
}

export function joinHash(gameId, token) {
  return `#/join/${gameId}/${token}`;
}

export function joinLink(origin, pathname, gameId, token) {
  return `${origin}${pathname}${joinHash(gameId, token)}`;
}

/** Phones cannot reach the host's "localhost", so links made from it will not work on other devices. */
export function isLocalHost(hostname) {
  return ['localhost', '127.0.0.1', '::1', '[::1]'].includes(hostname);
}

/** Seconds the server is asked to hold a state request while nothing changes. */
export const LONG_POLL_SECONDS = 25;

/**
 * How long to pause before the next poll. A reply that brought news, or that the server held, is followed at once.
 * A quick reply with nothing new means the server did not hold it, so pause: less when the tab is visible.
 */
export function pollDelay({ changed, elapsedMs, hidden }) {
  if (changed || elapsedMs >= 1000) return 0;
  return hidden ? 5000 : 1500;
}

/**
 * On a shared device: the index of the player it must be handed to before cards are shown, or null when
 * none is needed. `actorIndex` is who holds it now (-1 if nobody does). One human needs no handing over.
 */
export function coverFor(state, players, actorIndex = -1) {
  if (players.filter((p) => !p.bot).length < 2 || !state.handInProgress || state.currentPlayer === null) return null;
  const next = players.findIndex((p) => p.id === state.currentPlayer);
  return next >= 0 && next !== actorIndex ? next : null;
}
