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

/** How long to wait before the next poll: quick while the tab is visible, slow when hidden. */
export function pollDelay(hidden) {
  return hidden ? 5000 : 1500;
}
