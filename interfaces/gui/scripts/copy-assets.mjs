// Copies the optional card artwork from the project's assets-bk folder into public/cards.
// The artwork is not part of the repository (see README, "Image assets"); without it the client draws CSS cards.
import { copyFileSync, existsSync, mkdirSync, readdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const source = join(here, '..', '..', '..', 'assets-bk', 'game');
const target = join(here, '..', 'public', 'cards');

if (!existsSync(join(source, 'cards-svg'))) {
  console.log(`No artwork at ${source}; the client will draw CSS cards.`);
  process.exit(0);
}
mkdirSync(target, { recursive: true });
let count = 0;
for (const file of readdirSync(join(source, 'cards-svg'))) {
  if (file.endsWith('.svg')) {
    copyFileSync(join(source, 'cards-svg', file), join(target, file));
    count += 1;
  }
}
if (existsSync(join(source, 'card_back.png'))) copyFileSync(join(source, 'card_back.png'), join(target, 'back.png'));
console.log(`Copied ${count} card faces and the card back to ${target}`);
