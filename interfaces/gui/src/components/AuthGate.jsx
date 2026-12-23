import { useCallback, useEffect, useState } from 'react';
import AuthForm from './AuthForm.jsx';
import Stats from './Stats.jsx';
import { api, LOGIN_KEY, loginToken, whenLoginRequired } from '../lib/api.js';
import { errorMessage } from '../lib/messages.js';

/** Games belong to whoever was logged in, so they are forgotten on logout. */
const GAME_KEYS = ['poker.session', 'poker.seat'];

/**
 * Shows the game at once when the server has no accounts; otherwise only after logging in. The address is
 * left untouched, so an invite link still opens its seat after the player logs in.
 */
export default function AuthGate({ children }) {
  const [state, setState] = useState({ status: 'loading' });

  const check = useCallback(async () => {
    try {
      const { accounts } = await api.config();
      if (!accounts) setState({ status: 'open' });
      else if (!loginToken()) setState({ status: 'login' });
      else setState({ status: 'in', username: (await api.me()).username });
    } catch (e) {
      setState(e.code === 'loginRequired' ? { status: 'login' } : { status: 'failed', error: errorMessage(e.code) });
    }
  }, []);

  useEffect(() => {
    whenLoginRequired(() => {
      localStorage.removeItem(LOGIN_KEY);
      setState({ status: 'login' });
    });
    check();
  }, [check]);

  const onLogin = ({ session, username }) => {
    localStorage.setItem(LOGIN_KEY, session);
    setState({ status: 'in', username });
  };

  const logout = async () => {
    try {
      await api.logout();
    } catch {
      // Forgetting the token here is what matters to this device.
    }
    for (const key of [LOGIN_KEY, ...GAME_KEYS]) localStorage.removeItem(key);
    window.history.replaceState(null, '', window.location.pathname);
    setState({ status: 'login' });
  };

  if (state.status === 'loading') return <div className="center">Loading…</div>;
  if (state.status === 'failed') {
    return (
      <div className="center column">
        <div className="error">{state.error}</div>
        <button type="button" className="btn" onClick={check}>Try again</button>
      </div>
    );
  }
  if (state.status === 'login') {
    return (
      <main className="app">
        <AuthForm onLogin={onLogin} />
      </main>
    );
  }
  return (
    <>
      {state.status === 'in' && (
        <div className="seat-bar">
          <span>
            Logged in as <strong>{state.username}</strong>
          </span>
          <Stats />
          <button type="button" className="link" onClick={logout}>Log out</button>
        </div>
      )}
      {children}
    </>
  );
}
