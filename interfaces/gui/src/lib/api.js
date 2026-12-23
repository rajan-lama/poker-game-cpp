// Thin wrapper over the server's JSON API. Every failure becomes an Error carrying the server's error code.

export const LOGIN_KEY = 'poker.login';

/** The login token, or null. Kept in this browser until logout. */
export function loginToken() {
  return globalThis.localStorage?.getItem(LOGIN_KEY) ?? null;
}

let onLoginRequired = () => {};
/** Called when the server no longer accepts the login. */
export function whenLoginRequired(handler) {
  onLoginRequired = handler;
}

export class ApiError extends Error {
  constructor(code) {
    super(code);
    this.code = code;
  }
}

async function request(method, path, { token, body, query, signal } = {}) {
  const url = query ? `${path}?${new URLSearchParams(query)}` : path;
  let response;
  const session = loginToken();
  try {
    response = await fetch(url, {
      method,
      signal,
      headers: { ...(token ? { 'X-Player-Token': token } : {}), ...(session ? { 'X-Session-Token': session } : {}), ...(body ? { 'Content-Type': 'application/json' } : {}) },
      body: body ? JSON.stringify(body) : undefined,
    });
  } catch {
    throw new ApiError('network');
  }
  let data = null;
  try {
    data = await response.json();
  } catch {
    throw new ApiError('network');
  }
  if (!response.ok) {
    if (data?.error?.code === 'loginRequired') onLoginRequired();
    throw new ApiError(data?.error?.code ?? 'unknown');
  }
  return data;
}

export const api = {
  config: () => request('GET', '/api/config'),
  register: (username, password) => request('POST', '/api/auth/register', { body: { username, password } }),
  login: (username, password) => request('POST', '/api/auth/login', { body: { username, password } }),
  logout: () => request('POST', '/api/auth/logout'),
  me: () => request('GET', '/api/me'),
  myStats: () => request('GET', '/api/me/stats'),
  createGame: (settings) => request('POST', '/api/games', { body: settings }),
  // With wait > 0 the server holds the reply until something happens after `since`, up to that many seconds.
  state: (gameId, token, since = 0, { wait = 0, signal } = {}) =>
    request('GET', `/api/games/${gameId}`, { token, signal, query: { since: String(since), ...(wait ? { wait: String(wait) } : {}) } }),
  history: (gameId, token) => request('GET', `/api/games/${gameId}/history`, { token }),
  startHand: (gameId, token, since = 0) => request('POST', `/api/games/${gameId}/start`, { token, query: { since: String(since) } }),
  act: (gameId, token, action, since = 0) =>
    request('POST', `/api/games/${gameId}/action`, { token, body: action, query: { since: String(since) } }),
  draw: (gameId, token, discard, since = 0) =>
    request('POST', `/api/games/${gameId}/draw`, { token, body: { discard }, query: { since: String(since) } }),
};
