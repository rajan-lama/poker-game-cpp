// Friendly texts for the error codes the server returns. The server never sends display text it expects to be shown.

const MESSAGES = {
  unauthorized: 'This seat is not valid for the game any more. Start a new game.',
  gameNotFound: 'That game no longer exists. Start a new game.',
  notPlayersTurn: "It isn't your turn.",
  cannotCheck: 'You cannot check: there is a bet to match. Call or fold.',
  nothingToCall: 'There is nothing to call. Check instead.',
  betNotAllowed: 'Someone has already bet. Raise instead.',
  nothingToRaise: 'No one has bet yet. Bet instead.',
  invalidAmount: 'That amount does not make sense.',
  insufficientChips: "You don't have enough chips for that.",
  belowMinimum: 'That is below the minimum.',
  aboveMaximum: 'That is above the maximum allowed.',
  bettingNotReopened: 'You cannot raise: the last raise was too small to reopen the betting. Call or fold.',
  raiseCapReached: 'The raise limit for this round has been reached. Call or fold.',
  noActiveRound: 'There is no betting round right now.',
  noDrawInProgress: 'There is no draw right now.',
  tooManyDiscards: 'You cannot exchange that many cards.',
  duplicateDiscard: 'You picked the same card twice.',
  invalidDiscard: 'Pick cards from your own hand.',
  handInProgress: 'A hand is already being played.',
  sessionOver: 'The game is over: one player has all the chips.',
  invalidNames: 'Enter 2 to 9 names, each 1 to 24 characters.',
  invalidConfig: 'These settings are not valid for this variant.',
  invalidAmountField: 'Chip amounts must be whole numbers.',
  tooManyGames: 'The server is full. Try again later.',
  loginRequired: 'Please log in again.',
  badCredentials: 'Wrong username or password.',
  usernameTaken: 'That username is taken.',
  invalidUsername: 'Use 3 to 24 letters, digits, _ or -.',
  invalidPassword: 'The password must be 8 to 128 characters.',
  tooManyAttempts: 'Too many wrong passwords. Wait a minute and try again.',
  accountsUnavailable: 'Accounts are not available right now. Try again shortly.',
  network: 'Cannot reach the poker server. Is it running?',
};

export function errorMessage(code) {
  return MESSAGES[code] ?? 'That did not work. Please try again.';
}
