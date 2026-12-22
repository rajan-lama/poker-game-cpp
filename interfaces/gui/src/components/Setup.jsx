import { useState } from 'react';

const VARIANTS = [
  { id: 'holdem', label: "Texas Hold'em", note: 'No-Limit, 2 private cards' },
  { id: 'omaha', label: 'Omaha', note: 'Pot-Limit, 4 private cards' },
  { id: 'draw', label: 'Five-Card Draw', note: 'Fixed-Limit, exchange cards' },
];

export default function Setup({ onStart, busy, error }) {
  const [variant, setVariant] = useState('holdem');
  const [names, setNames] = useState(['Player 1', 'Player 2', 'Player 3']);
  const [chips, setChips] = useState(1000);

  const setName = (index, value) => setNames((current) => current.map((n, i) => (i === index ? value : n)));
  const canStart = names.length >= 2 && names.every((n) => n.trim().length > 0) && Number(chips) > 0;

  return (
    <form
      className="setup"
      onSubmit={(e) => {
        e.preventDefault();
        if (canStart) onStart({ variant, names: names.map((n) => n.trim()), chips: Number(chips) });
      }}
    >
      <h1>Poker</h1>
      <fieldset>
        <legend>Game</legend>
        {VARIANTS.map((v) => (
          <label key={v.id} className={`choice ${variant === v.id ? 'on' : ''}`}>
            <input type="radio" name="variant" checked={variant === v.id} onChange={() => setVariant(v.id)} />
            <span>{v.label}</span>
            <small>{v.note}</small>
          </label>
        ))}
      </fieldset>
      <fieldset>
        <legend>Players ({names.length})</legend>
        {names.map((name, index) => (
          <input
            key={index}
            value={name}
            maxLength={24}
            onChange={(e) => setName(index, e.target.value)}
            aria-label={`Player ${index + 1} name`}
          />
        ))}
        <div className="action-row">
          <button type="button" className="btn" disabled={names.length >= 9} onClick={() => setNames([...names, `Player ${names.length + 1}`])}>
            Add player
          </button>
          <button type="button" className="btn" disabled={names.length <= 2} onClick={() => setNames(names.slice(0, -1))}>
            Remove player
          </button>
        </div>
      </fieldset>
      <label className="field">
        Starting chips
        <input type="number" inputMode="numeric" min="1" value={chips} onChange={(e) => setChips(e.target.value)} />
      </label>
      {error && <div className="error" role="alert">{error}</div>}
      <button type="submit" className="btn primary big" disabled={busy || !canStart}>
        {busy ? 'Starting…' : 'Deal'}
      </button>
      <p className="hint">Hot-seat: pass the device between players when asked.</p>
    </form>
  );
}
