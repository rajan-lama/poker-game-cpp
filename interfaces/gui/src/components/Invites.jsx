import { useState } from 'react';
import { isLocalHost, joinLink } from '../lib/seat.js';

/** The host's list of personal links, one per player, to send to each phone. */
export default function Invites({ gameId, players }) {
  const [copied, setCopied] = useState(null);
  const local = isLocalHost(window.location.hostname);

  const copy = async (name, link) => {
    try {
      await navigator.clipboard.writeText(link);
      setCopied(name);
    } catch {
      window.prompt('Copy this link', link);
    }
  };

  return (
    <section className="invites">
      <h2>Invite players</h2>
      <p className="muted">
        Send each player their own link. It opens their seat, and only they see their cards. Keep the links private.
      </p>
      {local && (
        <div className="error" role="alert">
          You opened this page as <strong>{window.location.hostname}</strong>, which phones cannot reach. Start the server with
          <code> --host 0.0.0.0</code> and open it on this computer using its network address (for example
          <code> http://192.168.1.5:8080</code>), then create the game again.
        </div>
      )}
      <ul>
        {players.map((p) => {
          const link = joinLink(window.location.origin, window.location.pathname, gameId, p.token);
          return (
            <li key={p.id}>
              <span className="invite-name">{p.name}</span>
              <button type="button" className="btn" onClick={() => copy(p.name, link)}>
                {copied === p.name ? 'Copied' : 'Copy link'}
              </button>
            </li>
          );
        })}
      </ul>
    </section>
  );
}
