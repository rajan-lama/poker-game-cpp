import { createContext, useContext, useEffect, useState } from 'react';

/** True when the optional card artwork is being served (public/cards, copied by `npm run assets`). */
export const ArtworkContext = createContext(false);
export const useArtwork = () => useContext(ArtworkContext);

export function useArtworkProbe() {
  const [available, setAvailable] = useState(false);
  useEffect(() => {
    let cancelled = false;
    fetch('/cards/sA.svg')
      .then((response) => {
        // The dev server answers unknown paths with index.html, so check the type as well as the status.
        const type = response.headers.get('content-type') ?? '';
        if (!cancelled) setAvailable(response.ok && type.includes('svg'));
      })
      .catch(() => {});
    return () => {
      cancelled = true;
    };
  }, []);
  return available;
}
