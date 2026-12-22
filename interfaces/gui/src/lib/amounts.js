/** Keeps a typed amount inside what the server says is legal. The server still validates every action. */
export function clampAmount(value, min, max) {
  const n = Math.floor(Number(value));
  if (!Number.isFinite(n)) return min;
  return Math.min(Math.max(n, min), max);
}

/** The bet or raise the player can make, as one control: kind, bounds and label. Null if neither is legal. */
export function wagerOption(legal) {
  if (!legal) return null;
  if (legal.canBet) return { type: 'bet', min: legal.minBet, max: legal.maxBet, label: 'Bet' };
  if (legal.canRaise) return { type: 'raise', min: legal.minRaiseTo, max: legal.maxRaiseTo, label: 'Raise to' };
  return null;
}
