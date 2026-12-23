import { useEffect, useState } from 'react';
import { historyLines } from '../lib/events.js';
import { errorMessage } from '../lib/messages.js';

/** Earlier hands of this game, fetched only while open. `version` changes when another hand may have finished. */
export default function History({ load, players, version }) {
  const [open, setOpen] = useState(false);
  const [hands, setHands] = useState(null);
  const [error, setError] = useState(null);

  useEffect(() => {
    if (!open) return undefined;
    let stale = false;
    load().then(
      (data) => {
        if (stale) return;
        setHands(data.hands);
        setError(null);
      },
      (e) => !stale && setError(errorMessage(e.code)),
    );
    return () => {
      stale = true;
    };
    // `load` is a new function on every render; the hand counter says when to fetch again.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [open, version]);

  return (
    <section className="history">
      <button type="button" className="link" aria-expanded={open} onClick={() => setOpen((o) => !o)}>
        {open ? 'Hide hand history' : 'Hand history'}
      </button>
      {open && error && <div className="error">{error}</div>}
      {open && hands && (
        <div className="log">
          {hands.length === 0 && <div className="log-line">No hand has finished yet.</div>}
          {historyLines(hands, players).map(({ hand, lines }) => (
            <div key={hand}>
              <strong>Hand {hand}</strong>
              {lines.map((line) => (
                <div key={line.seq} className="log-line">{line.text}</div>
              ))}
            </div>
          ))}
        </div>
      )}
    </section>
  );
}
