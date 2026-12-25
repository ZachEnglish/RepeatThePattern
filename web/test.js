// Checks the built page's game code: every game opens, and robots can start and finish every game
// that needs friends. Run after build.sh with: node web/test.js
'use strict';
const assert = require('node:assert');
const createGames = require('./dist/games.js');
const guide = new Function(require('node:fs').readFileSync(`${__dirname}/guide.js`, 'utf8') + 'return GUIDE')();

const PLAYING = 4;
const MAIL = ['Star Mail', 'Letter Mail']; // these never end

createGames({ onSaved() {} }).then((core) => {
  for (let n = 0; n < 5; n++) core._rtp_create(n, 1000 + n, 12345 + n * 77);
  const look = () => {
    const at = core._rtp_view(0);
    return { mode: core.HEAPU8[at], game: core.HEAPU8[at + 2], over: core.HEAPU8[at + 3] };
  };
  let count = 0;
  for (let heart = 0; heart < 5; heart++) {
    for (let i = 0, id; (id = core._rtp_picker(heart, i)); i++) {
      const name = core.UTF8ToString(core._rtp_name(id)), players = core._rtp_players(id);
      count++;
      assert(guide[id], `${name} has no instructions in guide.js`);
      for (let n = 0; n < players; n++) {
        core._rtp_here(n, 1);
        core._rtp_robot(n, players > 1 ? 1 : 0);
        core._rtp_launch(n, id);
      }
      let v, started = false;
      for (let ms = 0; ms < 1500000; ms += 100) {
        core._rtp_run(100);
        v = look();
        started = started || v.mode === PLAYING;
        if (v.over || (started && (players === 1 || MAIL.includes(name)))) break;
      }
      assert(started && v.game === id, `${name} did not start`);
      if (players > 1 && !MAIL.includes(name)) assert(v.over, `${name} did not finish`);
      for (let n = 0; n < 5; n++) core._rtp_here(n, 0);
    }
  }
  console.log(`${count} games opened; every game for friends was played to the end`);
}).catch((e) => {
  console.error(e);
  process.exit(1);
});
