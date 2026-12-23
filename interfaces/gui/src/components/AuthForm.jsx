import { useState } from 'react';
import { api } from '../lib/api.js';
import { errorMessage } from '../lib/messages.js';

/** The login page and the register page: the same two fields, one mode each. */
export default function AuthForm({ onLogin }) {
  const [registering, setRegistering] = useState(false);
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [repeat, setRepeat] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState(null);

  const submit = async (event) => {
    event.preventDefault();
    if (registering && password !== repeat) {
      setError('The two passwords are different.');
      return;
    }
    setBusy(true);
    setError(null);
    try {
      const call = registering ? api.register : api.login;
      onLogin(await call(username.trim(), password));
    } catch (e) {
      setError(errorMessage(e.code));
    } finally {
      setBusy(false);
    }
  };

  const toggle = () => {
    setRegistering((r) => !r);
    setError(null);
  };

  return (
    <form className="setup" onSubmit={submit}>
      <h1>Poker</h1>
      <h2>{registering ? 'Create an account' : 'Log in'}</h2>
      <label className="field">
        Username
        <input value={username} onChange={(e) => setUsername(e.target.value)} autoComplete="username" maxLength={24} required />
      </label>
      <label className="field">
        Password
        <input
          type="password"
          value={password}
          onChange={(e) => setPassword(e.target.value)}
          autoComplete={registering ? 'new-password' : 'current-password'}
          minLength={registering ? 8 : undefined}
          maxLength={128}
          required
        />
      </label>
      {registering && (
        <label className="field">
          Repeat password
          <input type="password" value={repeat} onChange={(e) => setRepeat(e.target.value)} autoComplete="new-password" required />
        </label>
      )}
      {registering && (
        <p className="hint">Your username, login times and the hands you play are stored on this game server.</p>
      )}
      {error && <div className="error" role="alert">{error}</div>}
      <button type="submit" className="btn primary big" disabled={busy}>
        {registering ? 'Register' : 'Log in'}
      </button>
      <button type="button" className="link" onClick={toggle}>
        {registering ? 'I already have an account' : 'Create an account'}
      </button>
    </form>
  );
}
