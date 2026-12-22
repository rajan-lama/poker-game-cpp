import { useState } from 'react';
import CardView from './CardView.jsx';

/** The viewer's own cards. During the draw a tap selects cards to exchange (up to the server's limit). */
export default function Hand({ cards, drawing, maxDiscards, onDraw, busy }) {
  const [selected, setSelected] = useState([]);

  const toggle = (index) => {
    setSelected((current) => {
      if (current.includes(index)) return current.filter((i) => i !== index);
      if (current.length >= maxDiscards) return current;
      return [...current, index];
    });
  };
  const submit = () => {
    onDraw([...selected].sort((a, b) => a - b));
    setSelected([]);
  };

  return (
    <div className="hand">
      <div className="hand-cards">
        {cards.map((card, index) => (
          <CardView
            key={card}
            card={card}
            selected={selected.includes(index)}
            onClick={drawing ? () => toggle(index) : undefined}
          />
        ))}
      </div>
      {drawing && (
        <div className="draw-controls">
          <p>
            Tap the cards to exchange (up to {maxDiscards}).
          </p>
          <div className="action-row">
            <button type="button" className="btn" disabled={busy} onClick={() => onDraw([])}>
              Stand pat
            </button>
            <button type="button" className="btn primary" disabled={busy || selected.length === 0} onClick={submit}>
              Exchange {selected.length}
            </button>
          </div>
        </div>
      )}
    </div>
  );
}
