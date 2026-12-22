#!/usr/bin/env node
// Exercise the real play-viewer controls for all five small-set human decks without starting the engine.
'use strict';
const fs = require('fs');
const path = require('path');
let JSDOM;
try { ({ JSDOM } = require('jsdom')); }
catch (e) { console.log('SKIP: jsdom not installed (npm i in test/)'); process.exit(0); }

const ROOT = path.resolve(__dirname, '..');
const PLAY = path.join(ROOT, 'tools', 'play');
const duel = require(path.join(PLAY, 'duel.js'));
const small = duel.SMALL_SET;
const deckFile = name => name + '.cod';
const gauntlet = [...new Set(duel.GAUNTLET.concat(small))];
const info = {
  ee: { name: duel.EE_DECK, deck: deckFile(duel.EE_DECK) },
  humans: small.map(name => ({ name, deck: deckFile(name) })),
  opponents: gauntlet.map(name => ({ name, slug: duel.slug(name) })),
  maxTurns: 15, types: duel.DUEL_TYPES,
};
const decks = small.filter(n => n !== duel.EE_DECK)
  .map(name => ({ id: deckFile(name), deck: deckFile(name), name, hasProfile: true, tier: 'stable' }));
let html = fs.readFileSync(path.join(PLAY, 'index.html'), 'utf8');
for (const name of ['linebuild.js', 'duel.js']) {
  html = html.replace(`<script src="/${name}"></script>`,
                      () => '<script>\n' + fs.readFileSync(path.join(PLAY, name), 'utf8') + '\n</script>');
}
const requests = [];
const dom = new JSDOM(html, {
  runScripts: 'dangerously', url: 'http://localhost/',
  beforeParse(window) {
    window.fetch = async url => {
      requests.push(String(url));
      return { json: async () => String(url).includes('/api/decks')
        ? { decks, duel: info, binExists: true, serverApi: 7 }
        : { exists: false, seen: false } };
    };
  },
});
const win = dom.window, doc = win.document;
const access = doc.createElement('script');
access.textContent = 'window.__duelCfg = () => duelCfg(); window.__duelActive = () => duelActive();';
doc.body.appendChild(access);
let fails = 0;
function check(ok, message) {
  console.log((ok ? '  ok: ' : '  FAIL: ') + message);
  if (!ok) fails++;
}

(async () => {
  try {
    await win.loadDecks();
    const human = doc.getElementById('duelhuman');
    const opp = doc.getElementById('duelopp');
    check(human.options.length === 5 && human.value === duel.EE_DECK,
          'five human choices, with the legacy EE default');
    check([...opp.options].filter(o => o.value).length === 16 &&
          [...opp.options].some(o => o.value === 'Midrange Burn'),
          'EE retains its gauntlet and gains Midrange Burn');
    for (const h of small) {
      human.value = h;
      human.dispatchEvent(new win.Event('change'));
      const shown = [...opp.options].map(o => o.value).filter(Boolean);
      const allowed = duel.opponentsFor(h);
      check(shown.length === allowed.length && allowed.every(n => shown.includes(n)) && !shown.includes(h),
            `${h} shows exactly its permitted opponents`);
      for (const other of small.filter(n => n !== h)) {
        opp.value = other;
        opp.dispatchEvent(new win.Event('change'));
        const cfg = win.__duelCfg();
        check(cfg.deck === deckFile(h) && cfg.opponent === other && cfg.maxTurns === 15,
              `${h} vs ${other} sends the selected decks`);
      }
    }
    human.value = 'Merfolk'; human.dispatchEvent(new win.Event('change'));
    opp.value = 'Midrange Burn'; opp.dispatchEvent(new win.Event('change'));
    check(doc.getElementById('deck').disabled && win.__duelActive(), 'a selected opponent activates duel mode');
    requests.length = 0;
    await win.checkReference();
    check(requests.some(u => u.includes('deck=Merfolk.cod') && u.includes('opponent=Midrange%20Burn')),
          'the reference lookup includes both selected decks');
    human.value = 'Midrange Burn'; human.dispatchEvent(new win.Event('change'));
    check(!opp.value && !doc.getElementById('deck').disabled && !win.__duelActive(),
          'changing to the former opponent clears the invalid pairing');
  } catch (e) {
    console.log('  FAIL: ' + (e && e.stack || e)); fails++;
  } finally {
    win.close();
  }
  console.log(fails ? `viewer duel humans check: FAIL (${fails})` : 'viewer duel humans check: PASS');
  process.exit(fails ? 1 : 0);
})();
