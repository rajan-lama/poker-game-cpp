// Card strings from the server look like "Ah", "Td", "7c" (rank then suit).

export const SUIT_SYMBOLS = { c: '♣', d: '♦', h: '♥', s: '♠' };
export const SUIT_NAMES = { c: 'clubs', d: 'diamonds', h: 'hearts', s: 'spades' };
const RANK_NAMES = { T: '10', J: 'J', Q: 'Q', K: 'K', A: 'A' };

export function parseCard(text) {
  if (typeof text !== 'string' || text.length !== 2) return null;
  const rank = text[0].toUpperCase();
  const suit = text[1].toLowerCase();
  if (!'23456789TJQKA'.includes(rank) || !(suit in SUIT_SYMBOLS)) return null;
  return { rank, suit };
}

export function rankLabel(card) {
  return RANK_NAMES[card.rank] ?? card.rank;
}

export function isRed(card) {
  return card.suit === 'h' || card.suit === 'd';
}

/** "Th" -> "h10.svg", "As" -> "sA.svg": the file naming of the optional card artwork. */
export function cardImageFile(text) {
  const card = parseCard(text);
  return card ? `${card.suit}${rankLabel(card)}.svg` : null;
}

export function cardDescription(text) {
  const card = parseCard(text);
  return card ? `${rankLabel(card)} of ${SUIT_NAMES[card.suit]}` : 'unknown card';
}
