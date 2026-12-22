import { useState } from 'react';
import { useArtwork } from '../artwork.js';
import { SUIT_SYMBOLS, cardDescription, cardImageFile, isRed, parseCard, rankLabel } from '../lib/cards.js';

/** One playing card. `card` is a string like "Ah"; faceDown shows the back. Falls back to a CSS card without artwork. */
export default function CardView({ card, faceDown = false, selected = false, onClick, small = false }) {
  const artwork = useArtwork();
  const [imageFailed, setImageFailed] = useState(false);
  const parsed = faceDown ? null : parseCard(card);
  const classes = ['card', small && 'small', selected && 'selected', onClick && 'clickable'].filter(Boolean).join(' ');
  const label = faceDown ? 'Face-down card' : cardDescription(card);
  const useImage = artwork && !imageFailed;

  let face;
  if (faceDown) {
    face = useImage ? (
      <img src="/cards/back.png" alt="" onError={() => setImageFailed(true)} />
    ) : (
      <div className="card-back" />
    );
  } else if (parsed && useImage) {
    face = <img src={`/cards/${cardImageFile(card)}`} alt="" onError={() => setImageFailed(true)} />;
  } else if (parsed) {
    face = (
      <div className={`card-face ${isRed(parsed) ? 'red' : 'black'}`}>
        <span className="rank">{rankLabel(parsed)}</span>
        <span className="suit">{SUIT_SYMBOLS[parsed.suit]}</span>
      </div>
    );
  } else {
    face = <div className="card-empty" />;
  }

  if (onClick) {
    return (
      <button type="button" className={classes} onClick={onClick} aria-label={label} aria-pressed={selected}>
        {face}
      </button>
    );
  }
  return (
    <div className={classes} role="img" aria-label={label}>
      {face}
    </div>
  );
}
