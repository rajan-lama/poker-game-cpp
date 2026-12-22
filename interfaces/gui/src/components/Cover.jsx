/** Shown between turns on a shared device so the next player's cards are never on screen for the wrong person. */
export default function Cover({ name, onReveal }) {
  return (
    <div className="cover">
      <h2>Pass the device to</h2>
      <div className="cover-name">{name}</div>
      <p>Everyone else, look away.</p>
      <button type="button" className="btn primary big" onClick={onReveal}>
        I'm {name}, show my cards
      </button>
    </div>
  );
}
