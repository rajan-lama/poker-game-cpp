// Thin wrapper over the server's JSON API. Every failure becomes an Error carrying the server's error code.

export class ApiError extends Error {
  constructor(code) {
    super(code);
    this.code = code;
  }
}

async function request(method, path, { token, body, query } = {}) {
  const url = query ? `${path}?${new URLSearchParams(query)}` : path;
  let response;
  try {
    response = await fetch(url, {
      method,
      headers: { ...(token ? { 'X-Player-Token': token } : {}), ...(body ? { 'Content-Type': 'application/json' } : {}) },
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
  if (!response.ok) throw new ApiError(data?.error?.code ?? 'unknown');
  return data;
}

export const api = {
  createGame: (settings) => request('POST', '/api/games', { body: settings }),
  state: (gameId, token, since = 0) => request('GET', `/api/games/${gameId}`, { token, query: { since: String(since) } }),
  startHand: (gameId, token, since = 0) => request('POST', `/api/games/${gameId}/start`, { token, query: { since: String(since) } }),
  act: (gameId, token, action, since = 0) =>
    request('POST', `/api/games/${gameId}/action`, { token, body: action, query: { since: String(since) } }),
  draw: (gameId, token, discard, since = 0) =>
    request('POST', `/api/games/${gameId}/draw`, { token, body: { discard }, query: { since: String(since) } }),
};
