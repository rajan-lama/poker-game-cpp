import { describe, expect, it } from 'vitest';
import { cardDescription, cardImageFile, isRed, parseCard, rankLabel } from './cards.js';
import { clampAmount, wagerOption } from './amounts.js';
import { narrate, narrateAll, nextLines, phaseTitle } from './events.js';
import { errorMessage } from './messages.js';

const players = [{ id: 1, name: 'Ann' }, { id: 2, name: 'Bob' }];

describe('cards', () => {
  it('parses rank and suit and rejects junk', () => {
    expect(parseCard('Ah')).toEqual({ rank: 'A', suit: 'h' });
    expect(parseCard('Td')).toEqual({ rank: 'T', suit: 'd' });
    for (const bad of ['', 'A', 'Ahh', 'Xh', 'Ax', null, undefined, 12]) expect(parseCard(bad)).toBeNull();
  });
  it('labels tens as 10 and picks the artwork file', () => {
    expect(rankLabel(parseCard('Th'))).toBe('10');
    expect(cardImageFile('Th')).toBe('h10.svg');
    expect(cardImageFile('As')).toBe('sA.svg');
    expect(cardImageFile('7c')).toBe('c7.svg');
    expect(cardImageFile('zz')).toBeNull();
  });
  it('knows the red suits and describes cards', () => {
    expect(isRed(parseCard('Qh'))).toBe(true);
    expect(isRed(parseCard('Qd'))).toBe(true);
    expect(isRed(parseCard('Qs'))).toBe(false);
    expect(cardDescription('Kc')).toBe('K of clubs');
  });
});

describe('amounts', () => {
  it('clamps into the legal range and survives bad input', () => {
    expect(clampAmount(5, 10, 100)).toBe(10);
    expect(clampAmount(500, 10, 100)).toBe(100);
    expect(clampAmount('42.9', 10, 100)).toBe(42);
    expect(clampAmount('abc', 10, 100)).toBe(10);
    expect(clampAmount('', 10, 100)).toBe(10);
  });
  it('offers a bet when no bet is open and a raise otherwise', () => {
    expect(wagerOption({ canBet: true, minBet: 10, maxBet: 90 })).toEqual({ type: 'bet', min: 10, max: 90, label: 'Bet' });
    expect(wagerOption({ canRaise: true, minRaiseTo: 40, maxRaiseTo: 80 })).toEqual({ type: 'raise', min: 40, max: 80, label: 'Raise to' });
    expect(wagerOption({ canFold: true })).toBeNull();
    expect(wagerOption(null)).toBeNull();
  });
});

describe('events', () => {
  it('narrates actions with names and amounts', () => {
    expect(narrate({ type: 'playerActed', player: 1, action: { type: 'raise', amount: 40 }, allIn: false }, players)).toBe('Ann raises to 40.');
    expect(narrate({ type: 'playerActed', player: 2, action: { type: 'call' }, allIn: true }, players)).toBe('Bob calls (all-in).');
    expect(narrate({ type: 'playerDrew', player: 2, count: 0 }, players)).toBe('Bob stands pat.');
    expect(narrate({ type: 'playerDrew', player: 2, count: 1 }, players)).toBe('Bob draws 1 card.');
    expect(narrate({ type: 'potAwarded', pot: 1, player: 1, amount: 60 }, players)).toBe('Ann wins 60 from side pot 1.');
  });
  it('skips bookkeeping events and unknown players do not crash', () => {
    expect(narrate({ type: 'playerToAct', player: 1 }, players)).toBeNull();
    expect(narrate({ type: 'phaseChanged' }, players)).toBeNull();
    expect(narrate({ type: 'eliminated', player: 9 }, players)).toBe('Someone is out of the game.');
    expect(narrateAll([{ seq: 1, type: 'playerToAct', player: 1 }, { seq: 2, type: 'eliminated', player: 1 }], players)).toEqual([
      { seq: 2, text: 'Ann is out of the game.' },
    ]);
  });
  it('labels board reveals with their street, even when several arrive at once', () => {
    const events = [
      { seq: 1, type: 'phaseChanged', to: 'flop' },
      { seq: 2, type: 'communityCards', cards: ['6d', '3h', '2d'] },
      { seq: 3, type: 'phaseChanged', to: 'turn' },
      { seq: 4, type: 'communityCards', cards: ['Kc'] },
      { seq: 5, type: 'phaseChanged', to: 'river' },
      { seq: 6, type: 'communityCards', cards: ['7d'] },
    ];
    expect(narrateAll(events, players).map((l) => l.text)).toEqual(['Flop: 6d 3h 2d', 'Turn: Kc', 'River: 7d']);
  });
  it('titles phases', () => {
    expect(phaseTitle('flop')).toBe('Flop');
    expect(phaseTitle('mystery')).toBe('mystery');
  });
});

describe('messages', () => {
  it('has a friendly text for known codes and a fallback for the rest', () => {
    expect(errorMessage('cannotCheck')).toMatch(/cannot check/i);
    expect(errorMessage('somethingNew')).toMatch(/try again/i);
  });
});

describe('nextLines', () => {
  const state = (log) => ({ players, log });
  const acted = (seq, player) => ({ seq, type: 'playerActed', player, action: { type: 'check' }, allIn: false });

  it('appends new lines in order', () => {
    const first = nextLines([], state([acted(1, 1)]));
    const second = nextLines(first, state([acted(2, 2)]));
    expect(second.map((l) => l.text)).toEqual(['Ann checks.', 'Bob checks.']);
  });
  it('never shows the same event twice when responses overlap', () => {
    const first = nextLines([], state([acted(1, 1), acted(2, 2)]));
    const again = nextLines(first, state([acted(2, 2), acted(3, 1)]));
    expect(again.map((l) => l.seq)).toEqual([1, 2, 3]);
  });
  it('starts a fresh list when a hand starts and drops the previous hand tail in the same batch', () => {
    const old = nextLines([], state([acted(1, 1)]));
    const fresh = nextLines(old, state([acted(2, 2), { seq: 3, type: 'handStarted', hand: 2, dealer: 2 }, acted(4, 1)]));
    expect(fresh.map((l) => l.seq)).toEqual([3, 4]);
  });
  it('keeps only the most recent lines', () => {
    const many = Array.from({ length: 100 }, (_, i) => acted(i + 1, 1));
    expect(nextLines([], state(many), 10)).toHaveLength(10);
  });
});

import { isLocalHost, joinHash, joinLink, parseJoinHash, pollDelay } from './seat.js';

describe('seat links', () => {
  it('round-trips a join hash and rejects anything else', () => {
    const hash = joinHash('ab12', 'cd34');
    expect(hash).toBe('#/join/ab12/cd34');
    expect(parseJoinHash(hash)).toEqual({ gameId: 'ab12', token: 'cd34' });
    for (const bad of ['', '#', '#/join/ab12', '#/join//cd', '#/join/zz/cd', '#/join/ab12/cd34/extra', null, undefined]) {
      expect(parseJoinHash(bad)).toBeNull();
    }
  });
  it('builds absolute links for sharing', () => {
    expect(joinLink('http://192.168.1.5:8080', '/', 'ab', 'cd')).toBe('http://192.168.1.5:8080/#/join/ab/cd');
  });
  it('recognises hosts that other devices cannot reach', () => {
    expect(isLocalHost('localhost')).toBe(true);
    expect(isLocalHost('127.0.0.1')).toBe(true);
    expect(isLocalHost('192.168.1.5')).toBe(false);
  });
  it('polls again at once after news or a held reply, and pauses after a quick empty one', () => {
    expect(pollDelay({ changed: true, elapsedMs: 5, hidden: false })).toBe(0);
    expect(pollDelay({ changed: false, elapsedMs: 25000, hidden: true })).toBe(0);
    const visible = pollDelay({ changed: false, elapsedMs: 5, hidden: false });
    expect(visible).toBeGreaterThan(0);
    expect(visible).toBeLessThan(pollDelay({ changed: false, elapsedMs: 5, hidden: true }));
  });
});

import { historyLines } from './events.js';

describe('hand history', () => {
  it('lists the newest hand first and shows the own cards right after the deal', () => {
    const players = [{ id: 1, name: 'Ann' }];
    const hand = (n, seq) => ({
      hand: n,
      log: [
        { seq, type: 'handStarted', hand: n, dealer: 1 },
        { seq: seq + 1, type: 'privateCardsDealt', player: 1, cards: ['As', 'Kd'] },
        { seq: seq + 2, type: 'wonWithoutShowdown', player: 1 },
      ],
    });
    const result = historyLines([hand(1, 1), hand(2, 10)], players);
    expect(result.map((h) => h.hand)).toEqual([2, 1]);
    expect(result[1].lines[1].text).toBe('Your cards: As Kd');
    expect(result[1].lines).toHaveLength(3);
  });
});

import { coverFor } from './seat.js';

describe('handing over a shared device', () => {
  const state = { handInProgress: true, currentPlayer: 2 };
  const humans = [{ id: 1 }, { id: 2 }, { id: 3, bot: true }];
  it('covers when another human is up, and not otherwise', () => {
    expect(coverFor(state, humans, 0)).toBe(1);
    expect(coverFor(state, humans, 1)).toBeNull();
    expect(coverFor({ handInProgress: false, currentPlayer: null }, humans)).toBeNull();
  });
  it('never covers when only one player is human', () => {
    expect(coverFor({ handInProgress: true, currentPlayer: 1 }, [{ id: 1 }, { id: 2, bot: true }])).toBeNull();
  });
});
