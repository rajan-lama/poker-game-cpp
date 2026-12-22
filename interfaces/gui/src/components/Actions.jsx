import { useEffect, useState } from 'react';
import { clampAmount, wagerOption } from '../lib/amounts.js';

/** Betting controls built only from the server's legalActions; it decides nothing about the rules. */
export default function Actions({ legal, onAct, busy }) {
  const wager = wagerOption(legal);
  const [amount, setAmount] = useState(wager ? wager.min : 0);

  // When the legal range changes (new round, new turn), restart from the minimum.
  const min = wager?.min;
  const type = wager?.type;
  useEffect(() => {
    if (min !== undefined) setAmount(min);
  }, [min, type]);

  if (!legal) return null;
  const submitWager = () => onAct({ type: wager.type, amount: clampAmount(amount, wager.min, wager.max) });

  return (
    <div className="actions">
      <div className="action-row">
        {legal.canFold && (
          <button type="button" className="btn fold" disabled={busy} onClick={() => onAct({ type: 'fold' })}>
            Fold
          </button>
        )}
        {legal.canCheck && (
          <button type="button" className="btn" disabled={busy} onClick={() => onAct({ type: 'check' })}>
            Check
          </button>
        )}
        {legal.canCall && (
          <button type="button" className="btn primary" disabled={busy} onClick={() => onAct({ type: 'call' })}>
            Call {legal.callAmount}
          </button>
        )}
        {legal.canAllIn && (
          <button type="button" className="btn allin" disabled={busy} onClick={() => onAct({ type: 'allIn' })}>
            All-in {legal.allInTotal}
          </button>
        )}
      </div>
      {wager && (
        <div className="wager">
          {wager.min < wager.max && (
            <input
              type="range"
              min={wager.min}
              max={wager.max}
              value={clampAmount(amount, wager.min, wager.max)}
              onChange={(e) => setAmount(Number(e.target.value))}
              aria-label={`${wager.label} amount`}
            />
          )}
          <div className="wager-row">
            <input
              type="number"
              inputMode="numeric"
              min={wager.min}
              max={wager.max}
              value={amount}
              onChange={(e) => setAmount(e.target.value)}
              onBlur={() => setAmount(clampAmount(amount, wager.min, wager.max))}
              aria-label={`${wager.label} amount`}
            />
            <button type="button" className="btn primary" disabled={busy} onClick={submitWager}>
              {wager.label} {clampAmount(amount, wager.min, wager.max)}
            </button>
          </div>
          <div className="wager-range">
            min {wager.min} · max {wager.max}
          </div>
        </div>
      )}
    </div>
  );
}
