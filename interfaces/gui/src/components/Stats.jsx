import { useState } from 'react';
import { api } from '../lib/api.js';
import { errorMessage } from '../lib/messages.js';

const signed = (n) => (n > 0 ? `+${n}` : String(n));

/** The logged-in player's recorded results. */
export default function Stats() {
  const [stats, setStats] = useState(null);
  const [error, setError] = useState(null);

  const toggle = async () => {
    setError(null);
    if (stats) {
      setStats(null);
      return;
    }
    try {
      setStats(await api.myStats());
    } catch (e) {
      setError(errorMessage(e.code));
    }
  };

  return (
    <>
      <button type="button" className="link" aria-expanded={Boolean(stats)} onClick={toggle}>
        {stats ? 'Hide my stats' : 'My stats'}
      </button>
      {error && <div className="error">{error}</div>}
      {stats && (
        <div className="log stats">
          <div>
            {stats.hands} hands, {stats.handsWon} won, {signed(stats.net)} chips
          </div>
          {stats.recent.map((r) => (
            <div key={`${r.playedAt}-${r.hand}-${r.net}`} className="log-line">
              {r.playedAt} · {r.variant} · hand {r.hand} · {signed(r.net)}
            </div>
          ))}
        </div>
      )}
    </>
  );
}
