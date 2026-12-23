import { useState } from 'react';

const VARIANTS = [
  { id: 'holdem', label: "Texas Hold'em", note: 'No-Limit, 2 private cards' },
  { id: 'omaha', label: 'Omaha', note: 'Pot-Limit, 4 private cards' },
  { id: 'draw', label: 'Five-Card Draw', note: 'Fixed-Limit, exchange cards' },
];

export default function Setup({ onStart, busy, error }) {
  const [variant, setVariant] = useState('holdem');
  const [names, setNames] = useState(['Player 1', 'Player 2', 'Player 3']);
  const [bots, setBots] = useState(0);
  const [chips, setChips] = useState(1000);
  const [mode, setMode] = useState('hotseat');

  const setName = (index, value) => setNames((current) => current.map((n, i) => (i === index ? value : n)));
  const total = names.length + bots;
  const canStart = total >= 2 && total <= 9 && names.every((n) => n.trim().length > 0) && Number(chips) > 0;

  return (
    <form
      className="setup"
      onSubmit={(e) => {
        e.preventDefault();
        if (!canStart) return;
        const computers = Array.from({ length: bots }, (_, i) => `Computer ${i + 1}`);
        onStart({ variant, names: [...names.map((n) => n.trim()), ...computers], bots, chips: Number(chips) }, mode);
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
        <legend>Players ({total})</legend>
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
          <button type="button" className="btn" disabled={total >= 9} onClick={() => setNames([...names, `Player ${names.length + 1}`])}>
            Add player
          </button>
          <button type="button" className="btn" disabled={names.length <= 1} onClick={() => setNames(names.slice(0, -1))}>
            Remove player
          </button>
        </div>
        <label className="field">
          Computer players
          <select value={bots} onChange={(e) => setBots(Number(e.target.value))}>
            {Array.from({ length: Math.max(10 - names.length, bots + 1) }, (_, i) => (
              <option key={i} value={i}>{i}</option>
            ))}
          </select>
        </label>
      </fieldset>
      <fieldset>
        <legend>Playing on</legend>
        <label className={`choice ${mode === 'hotseat' ? 'on' : ''}`}>
          <input type="radio" name="mode" checked={mode === 'hotseat'} onChange={() => setMode('hotseat')} />
          <span>One shared device</span>
          <small>Pass it around; the screen hides cards between turns</small>
        </label>
        <label className={`choice ${mode === 'phones' ? 'on' : ''}`}>
          <input type="radio" name="mode" checked={mode === 'phones'} onChange={() => setMode('phones')} />
          <span>Each player on their own phone</span>
          <small>You get a personal link for every player</small>
        </label>
      </fieldset>
      <label className="field">
        Starting chips
        <input type="number" inputMode="numeric" min="1" value={chips} onChange={(e) => setChips(e.target.value)} />
      </label>
      {error && <div className="error" role="alert">{error}</div>}
      <button type="submit" className="btn primary big" disabled={busy || !canStart}>
        {busy ? 'Starting…' : mode === 'hotseat' ? 'Deal' : 'Create game'}
      </button>
      <p className="hint">{mode === 'hotseat' ? 'Pass the device between players when asked.' : 'After dealing, send each player their link.'}</p>
    </form>
  );
}
