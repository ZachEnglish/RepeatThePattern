// Draws the devices and passes presses to the game code (games.js, built from bridge.cpp).
'use strict';

const HEARTS = [
  { name: 'red', cap: '#c12e1f', edge: '#7f1a10', group: 'Repeat' },
  { name: 'blue', cap: '#0a5fc4', edge: '#073c7e', group: 'Quick' },
  { name: 'green', cap: '#00ae42', edge: '#006f2a', group: 'Think' },
  { name: 'yellow', cap: '#f4ee2a', edge: '#b3a50f', group: 'Create' },
  { name: 'white', cap: '#ffffff', edge: '#b9abc9', group: 'Friends' },
];
const MODE = { Picker: 0, Settings: 1, Battery: 2, Lobby: 3, Playing: 4, Update: 5, Check: 6, Asleep: 7 };
const PAUSED = 3; // Party::State
const LETTER_GAMES = [20, 35];
const DEVICES = 5;
const $ = (id) => document.getElementById(id);

// ------------------------------------------------------------ Saved things

// A browser may refuse storage, for example in a private window. The games still work.
const saved = {
  get(key) {
    try { return JSON.parse(localStorage.getItem('rtp:' + key)); } catch { return null; }
  },
  set(key, value) {
    try { localStorage.setItem('rtp:' + key, JSON.stringify(value)); } catch { /* not kept */ }
  },
};
// What each device saves for itself. "picture", "music" and so on are the firmware's own names.
const KEYS = ['settings', 'scores', 'sign', 'friends', 'picture', 'music', 'word'];

// ------------------------------------------------------------ The drawing, in millimeters as on the case

const CASE = { x: -7, y: -39, w: 116, h: 149 };
const LIGHT_X = [20, 35, 50, 65, 80];
const LIGHT_Y = [32.95, 47.95, 62.95, 77.95];
const path = (pts) => 'M' + pts.map((p) => p.map((v) => v.toFixed(2)).join(' ')).join('L') + 'Z';

function starPoints(cx, cy, r, inner) {
  return Array.from({ length: 10 }, (_, i) => {
    const a = (-90 + i * 36) * Math.PI / 180, d = i % 2 ? r * inner : r;
    return [cx + d * Math.cos(a), cy + d * Math.sin(a)];
  });
}
function heartPath(cx, cy, w) {
  return path(Array.from({ length: 60 }, (_, i) => {
    const t = i / 30 * Math.PI, k = w / 32;
    const y = 13 * Math.cos(t) - 5 * Math.cos(2 * t) - 2 * Math.cos(3 * t) - Math.cos(4 * t);
    return [cx + 16 * Math.sin(t) ** 3 * k, cy - (y + 2.5) * k];
  }));
}
function sparkle(x, y, r) {
  const n = r * 0.12;
  return `M${x} ${y - r}Q${x + n} ${y - n} ${x + r} ${y}Q${x + n} ${y + n} ${x} ${y + r}Q${x - n} ${y + n} ${x - r} ${y}Q${x - n} ${y - n} ${x} ${y - r}Z`;
}
function mane(k) {
  return 'M' + Array.from({ length: 30 }, (_, i) => {
    const y = 24 + i * 2;
    return `${(1 + 3.1 * k + 1.5 * Math.sin(y / 7 + k * 0.5)).toFixed(2)} ${100 - y}`;
  }).join('L');
}

function toySvg(n) {
  const id = (s) => `${s}${n}`;
  const outline = `<rect x="-4" y="-4" width="108" height="108" rx="9"/>
    <path d="M5 2L9-22L33 1zM95 2L91-22L67 1zM40.5 0L50-34L59.5 0z" stroke-width="4.4" stroke-linejoin="round"/>`;
  const crown = [[-12.5, 0], [-11.5, 8], [-8.5, 5], [-5.8, 10], [-3, 6.5], [0, 13], [3, 6.5], [5.8, 10], [8.5, 5], [11.5, 8], [12.5, 0]]
    .map(([x, y]) => [50 + x, -1 - y]);
  const tips = [[-11.5, 8, 1.5], [-5.8, 10, 1.6], [0, 13, 1.9], [5.8, 10, 1.6], [11.5, 8, 1.5]];
  const sparks = [[7, 10, 4.6], [93, 43, 3], [7, 84, 3], [94, 86, 4.4], [91, 13, 4.6], [94, 27, 2.8],
    [27.5, 40, 2.3], [72.5, 40, 2.3], [27.5, 70, 2.3], [72.5, 70, 2.3], [42.5, 55, 2.3], [57.5, 55, 2.3]];
  const windows = LIGHT_Y.map((y) => LIGHT_X.map((x) => path(starPoints(x, y, 5.4, 0.6))).join('')).join('');
  return `<svg viewBox="${CASE.x} ${CASE.y} ${CASE.w} ${CASE.h}" role="group" aria-label="${n ? 'Friend ' + n : 'Your'} device">
    <defs>
      <linearGradient id="${id('case')}" gradientUnits="userSpaceOnUse" x1="20" y1="-20" x2="70" y2="104"><stop stop-color="#b9a2de"/><stop offset="1" stop-color="#9a82c6"/></linearGradient>
      <linearGradient id="${id('gold')}" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#f7dc8c"/><stop offset="1" stop-color="#c9963a"/></linearGradient>
    </defs>
    <g transform="translate(1.6 4.4)" fill="#1a0d29" stroke="#1a0d29">${outline}</g>
    <g transform="translate(.6 2)" fill="#6d5599" stroke="#6d5599">${outline}</g>
    <g fill="url(#${id('case')})" stroke="url(#${id('case')})">${outline.replace('/>', ' stroke="none"/>')}</g>
    <path d="M10.5-3.2L12-14.5L23-3.6zM89.5-3.2L88-14.5L77-3.6z" fill="#f5547c" stroke="#f5547c" stroke-width="1.6" stroke-linejoin="round"/>
    <path d="M41-2L50-34L59-2z" fill="#fff"/>
    <path d="M47.5-24.4L52.8-27l1 3.4L46.5-21zM45.3-17L54.9-20l1 3.4L44.3-13.5z" fill="url(#${id('gold')})"/>
    <path d="${path(crown)}" fill="url(#${id('gold')})" stroke="#9a82c6" stroke-width="1"/>
    ${tips.map(([x, y, r]) => `<circle cx="${50 + x}" cy="${-1 - y}" r="${r}" fill="#f5547c" stroke="url(#${id('gold')})" stroke-width=".9"/>`).join('')}
    <rect x="47.7" y="-6.9" width="4.6" height="4.6" rx="1.3" fill="#f5547c" stroke="#fff" stroke-width=".9"/>
    <g fill="none" stroke-width="1.9" stroke-linecap="round"><path d="${mane(0)}" stroke="url(#${id('gold')})"/><path d="${mane(1)}" stroke="#fff"/><path d="${mane(2)}" stroke="url(#${id('gold')})"/></g>
    <path d="${sparks.map((s) => sparkle(...s)).join('')}" fill="url(#${id('gold')})"/>
    <path d="${heartPath(94, 58, 7.4)}${heartPath(93, 73, 5.6)}" fill="#fff"/>
    <g fill="#fff" stroke="#c9963a" stroke-width="1.7" stroke-linejoin="round" paint-order="stroke" aria-hidden="true">
      <text x="47" y="11.4" text-anchor="middle">Repeat The</text>
      <text x="50" y="23.4" text-anchor="middle" style="font-size:11px">Pattern</text>
    </g>
    <path d="${windows}" fill="none" stroke="url(#${id('gold')})" stroke-width="4.4" stroke-linejoin="round"/>
    <path d="${windows}" fill="#3b2a54" stroke="#3b2a54" stroke-width="2" stroke-linejoin="round"/>
    ${HEARTS.map((h, i) => `<g class="heart" data-heart="${i}" tabindex="0" role="button" aria-label="${h.name} heart">
      <rect x="${LIGHT_X[i] - 7.5}" y="84.8" width="15" height="17" fill="transparent"/>
      <path class="ring" d="${heartPath(LIGHT_X[i], 92.5, 13.4)}" fill="#fff" stroke="#fff"/>
      <path d="${heartPath(LIGHT_X[i], 93, 10.8)}" fill="${h.edge}"/>
      <path class="cap" d="${heartPath(LIGHT_X[i], 91.7, 10.6)}" fill="${h.cap}" stroke="${h.edge}" stroke-width=".3"/>
    </g>`).join('')}
  </svg><canvas></canvas>`;
}

// ------------------------------------------------------------ Lights

const WINDOW = [0x3b, 0x2a, 0x54]; // a star window with its light off
const EYE = [0.45, 0.65, 0.88, 1]; // how bright each brightness setting looks
// The lights are linear and eyes are not, so half power looks about three quarters bright.
function lampColor([r, g, b, w]) {
  const top = Math.max(r + w, g + w * 0.88, b + w * 0.72);
  if (!top) return null;
  const lift = 0.05 * top; // the white plastic takes the edge off a pure color
  const ch = [r + w, g + w * 0.88, b + w * 0.72].map((v) => Math.round(255 * Math.min(1, (v + lift) / (top + lift)) ** 0.4545));
  return { rgb: ch, power: Math.min(1, top / 255) ** 0.4545 };
}

function drawLights(toy, px, brightness) {
  const g = toy.canvas.getContext('2d'), k = toy.canvas.width / CASE.w;
  g.setTransform(k, 0, 0, k, -CASE.x * k, -CASE.y * k);
  g.clearRect(CASE.x, CASE.y, CASE.w, CASE.h);
  g.lineJoin = 'round';
  g.lineWidth = 2;
  for (let i = 0; i < 20; i++) {
    const lamp = lampColor(px.subarray(i * 4, i * 4 + 4));
    if (!lamp) continue;
    const x = LIGHT_X[i % 5], y = LIGHT_Y[i / 5 | 0], p = lamp.power * EYE[brightness];
    const halo = g.createRadialGradient(x, y, 4, x, y, 11);
    halo.addColorStop(0, `rgba(${lamp.rgb},${p * 0.6})`);
    halo.addColorStop(1, `rgba(${lamp.rgb},0)`);
    g.fillStyle = halo;
    g.fillRect(x - 11, y - 11, 22, 22);
    g.fillStyle = g.strokeStyle = `rgb(${lamp.rgb.map((v, c) => Math.round(WINDOW[c] + (v - WINDOW[c]) * p))})`;
    g.fill(toy.stars[i]);
    g.stroke(toy.stars[i]);
    g.globalAlpha = p;
    const core = g.createRadialGradient(x, y, 0, x, y, 4.6);
    core.addColorStop(0, 'rgba(255,255,255,.75)');
    core.addColorStop(1, 'rgba(255,255,255,0)');
    g.fillStyle = core;
    g.fillRect(x - 5, y - 5, 10, 10);
    g.globalAlpha = 1;
  }
}

// ------------------------------------------------------------ Buzzers

const sound = {
  on: saved.get('sound') !== false,
  ctx: null,
  voices: [],
  // Browsers only allow sound after a press.
  unlock() {
    if (!this.ctx) {
      const Audio = window.AudioContext || window.webkitAudioContext;
      if (!Audio) return;
      this.ctx = new Audio();
    }
    if (this.ctx.state !== 'running') this.ctx.resume();
  },
  set(n, hz, volume) {
    if (!this.ctx) return;
    let v = this.voices[n];
    if (!v) {
      const osc = this.ctx.createOscillator(), soft = this.ctx.createBiquadFilter(), gain = this.ctx.createGain();
      osc.type = 'square';
      soft.type = 'lowpass';
      soft.frequency.value = 3800;
      gain.gain.value = 0;
      osc.connect(soft).connect(gain).connect(this.ctx.destination);
      osc.start();
      v = this.voices[n] = { osc, gain, hz: 0, level: 0 };
    }
    const level = this.on && hz ? [0, 0.015, 0.045, 0.11][volume] : 0, now = this.ctx.currentTime;
    if (hz && hz !== v.hz) v.osc.frequency.setValueAtTime(v.hz = hz, now);
    if (level !== v.level) v.gain.gain.setTargetAtTime(v.level = level, now, 0.004);
  },
  quiet() { this.voices.forEach((_, n) => this.set(n, 0, 0)); },
};

// ------------------------------------------------------------ The page

const saves = {
  onSaved(n, key, bytes) {
    saved.set(`${n}:${key}`, [...bytes]);
    if (n === 0 && key === 'scores') showBest(bytes);
  },
};

createGames(saves).then((core) => {
  const toys = [];
  let devices = 1, borrowed = false, tab = 0, lastGame = 0, shownKey = '';
  const nameOf = (g) => core.UTF8ToString(core._rtp_name(g));
  const playersIn = (g) => core._rtp_players(g);

  for (let n = 0; n < DEVICES; n++) {
    let id = saved.get('id:' + n);
    // The lowest number leads a party and its settings count, so yours is always the lowest.
    if (!id) saved.set('id:' + n, id = n * 2 ** 28 + 1 + Math.floor(Math.random() * 2 ** 27));
    core._rtp_create(n, id, 1 + Math.floor(Math.random() * 2 ** 31));
    for (const key of KEYS) {
      const bytes = saved.get(`${n}:${key}`);
      if (Array.isArray(bytes))
        core.ccall('rtp_restore', null, ['number', 'string', 'array', 'number'], [n, key, bytes, bytes.length]);
    }
    toys.push(makeToy(n));
  }

  function read(n) {
    const at = core._rtp_view(n), m = core.HEAPU8;
    const [mode, selected, game, over, volume, brightness, held, party, linked, confirm, players, lo, hi] = m.subarray(at, at + 13);
    return { mode, selected, game, over, volume, brightness, held, party, linked, confirm, players, hz: lo | hi << 8,
      px: m.subarray(at + 13, at + 93), settings: m.subarray(at + 93, at + 100) };
  }

  // -------------------------------------------------- Devices

  function makeToy(n) {
    const el = document.createElement('figure');
    el.className = 'toy';
    el.innerHTML = `<div class="body">${toySvg(n)}</div>` + (n ? `<figcaption><span>Friend ${n}</span><button type="button"></button></figcaption>` : '');
    const canvas = el.querySelector('canvas');
    const toy = {
      n, el, canvas, robot: n > 0, latched: new Set(), last: '',
      hearts: [...el.querySelectorAll('.heart')],
      stars: Array.from({ length: 20 }, (_, i) => new Path2D(path(starPoints(LIGHT_X[i % 5], LIGHT_Y[i / 5 | 0], 5.4, 0.6)))),
    };
    new ResizeObserver(() => {
      canvas.width = Math.round(canvas.clientWidth * Math.min(3, devicePixelRatio || 1));
      canvas.height = Math.round(canvas.width * CASE.h / CASE.w);
      toy.last = '';
    }).observe(canvas);

    const press = (h, down) => { if (!toy.robot) core._rtp_press(n, h, down ? 1 : 0); };
    toy.press = press;
    toy.release = () => { toy.latched.clear(); for (let h = 0; h < 5; h++) press(h, false); };
    toy.hearts.forEach((heart, h) => {
      heart.addEventListener('pointerdown', (e) => {
        if (e.button) return;
        e.preventDefault();
        heart.setPointerCapture(e.pointerId);
        press(h, true);
      });
      const up = (e) => {
        if (e.shiftKey && e.pointerType === 'mouse') toy.latched.add(h);
        else if (!toy.latched.has(h)) press(h, false);
      };
      heart.addEventListener('pointerup', up);
      heart.addEventListener('pointercancel', up);
      heart.addEventListener('keydown', (e) => {
        if (e.key !== ' ' && e.key !== 'Enter') return;
        e.preventDefault();
        if (!e.repeat) press(h, true);
      });
      heart.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') press(h, false); });
      heart.addEventListener('blur', () => { if (!toy.latched.has(h)) press(h, false); });
    });
    el.addEventListener('contextmenu', (e) => e.preventDefault());
    if (n) el.querySelector('button').onclick = () => setRobot(toy, !toy.robot);
    return toy;
  }

  function setRobot(toy, on) {
    toy.release();
    toy.robot = on;
    core._rtp_robot(toy.n, on ? 1 : 0);
    layout();
  }

  function setDevices(count) {
    devices = count;
    borrowed = false;
    toys.forEach((toy) => {
      const here = toy.n < count;
      core._rtp_here(toy.n, here ? 1 : 0);
      if (here && !toy.el.isConnected) $(toy.n ? 'friends' : 'stage').append(toy.el);
      if (!here) toy.el.remove(), sound.set(toy.n, 0, 0);
    });
    layout();
  }

  function layout() {
    const friends = toys.slice(1, devices);
    const pair = friends.length === 1 && !friends[0].robot;
    $('stage').className = pair ? 'pair' : friends.length ? 'party' : '';
    document.querySelector('main').classList.toggle('wide', friends.length > 0);
    for (const toy of friends) {
      toy.el.classList.toggle('robot', toy.robot);
      toy.hearts.forEach((h) => { h.tabIndex = toy.robot ? -1 : 0; });
      const keys = !toy.robot && toy === friends.find((t) => !t.robot);
      toy.el.querySelector('span').textContent = `Friend ${toy.n}, ` + (toy.robot ? 'a robot' : keys ? 'keys 6 to 0' : 'a person');
      toy.el.querySelector('button').textContent = toy.robot ? 'Take over' : 'Make it a robot';
    }
    $('count').querySelectorAll('button').forEach((b, i) => b.setAttribute('aria-pressed', i + 1 === devices));
  }

  // -------------------------------------------------- Games

  // Everyone in a party opens the same game. Friends' devices follow yours.
  function gatherFriends(game) {
    if (devices < 2) setDevices(2), borrowed = true;
    for (let n = 1; n < devices; n++) {
      const v = read(n);
      if (v.game !== game && n < playersIn(game)) core._rtp_launch(n, game);
    }
  }
  // A friend who only came for one game leaves again when you play alone.
  function sayGoodbye(game) {
    if (borrowed && playersIn(game) === 1) setDevices(1);
  }
  function open(game) {
    toys[0].release();
    sayGoodbye(game);
    core._rtp_launch(0, game);
    lastGame = game;
    if (playersIn(game) > 1) gatherFriends(game);
    if ($('stage').getBoundingClientRect().top < 0 || innerWidth < 860) $('stage').scrollIntoView({ block: 'start' });
  }

  function follow(v) {
    if (v.game && v.game !== lastGame) {
      if (playersIn(v.game) > 1) gatherFriends(v.game);
      else sayGoodbye(v.game);
    }
    if (!v.game && lastGame && playersIn(lastGame) > 1)
      for (let n = 1; n < devices; n++) if (read(n).game) core._rtp_home(n);
    lastGame = v.game;
  }

  function lampDots(mask) {
    return HEARTS.map((h, i) => `<i${mask >> i & 1 ? ` style="background:${h.cap}"` : ''}></i>`).join('');
  }
  function codeCard() {
    const letters = Array.from({ length: 26 }, (_, i) => [String.fromCharCode(65 + i), core._rtp_letter(i), '']);
    const extra = [['space', 0b11011], ['pink heart', 0b10111], ['rub one out', 0b11101], ['finished', 0b11111]].map((e) => [...e, 'wide']);
    return `<ul class="code">${[...letters, ...extra].map(([t, m, c]) => `<li class="${c}"><span>${t}</span>${lampDots(m)}</li>`).join('')}</ul>`;
  }
  function dials(s) {
    const rows = [
      [0, 'Colors', s[0] + 2], [1, 'Pattern length', [4, 10, 15, 20][s[1]]],
      [2, 'Speed', ['slow', 'medium', 'fast', 'speeds up'][s[2]]], [3, 'Sound', ['off', 'soft', 'medium', 'loud'][s[3]]],
      [4, 'Brightness', ['night', 'low', 'medium', 'high'][s[4]]],
    ];
    const more = [[0, 'Where the pattern shows', ['above its heart', 'across the stars', 'one star'][s[5]]],
      [1, 'Seer and Maker', ['easy', 'medium', 'hard'][s[6]]]];
    const list = (r) => `<ul class="dials">${r.map(([h, t, val]) => `<li><span class="dot" style="background:${HEARTS[h].cap}"></span>${t}<b>${val}</b></li>`).join('')}</ul>`;
    return list(rows) + '<p style="margin:12px 0 4px">Press any two hearts together for the second page:</p>' + list(more);
  }

  // The panel only changes when something on it does, so buttons stay put under the pointer.
  function panel(v) {
    const game = v.game || v.selected;
    const key = [v.mode, game, v.over, v.party, v.linked, v.confirm, v.players, devices, v.mode === MODE.Settings ? v.settings.join() : ''].join('|');
    if (key === shownKey) return;
    shownKey = key;
    let title = nameOf(game), how = GUIDE[game], status = '', extra = '';
    switch (v.mode) {
      case MODE.Picker:
        status = 'Tap a heart to move down its column. Hold it to play.';
        break;
      case MODE.Lobby:
        status = !v.linked ? 'Looking for friends…'
          : playersIn(game) === 2 ? `Both devices show the same color. Press the ${HEARTS[v.confirm].name} heart to start.`
          : 'Press any heart when you are ready.';
        break;
      case MODE.Playing:
        if (v.party === PAUSED) status = 'Waiting for a friend to come back…';
        else if (v.over) status = 'Press any heart to play again.';
        break;
      case MODE.Settings:
        title = 'Settings', how = 'Press a heart to change its setting.', extra = dials(v.settings);
        break;
      case MODE.Battery: title = 'Battery', how = 'More green rows mean more charge. This one is always nearly full.'; break;
      case MODE.Update: title = 'Updates', how = 'Real devices get and share new versions here. This page always has the latest one.'; break;
      case MODE.Asleep: title = 'Fast asleep', how = 'Press a heart to wake it up.'; break;
    }
    if (LETTER_GAMES.includes(game) && [MODE.Picker, MODE.Lobby, MODE.Playing].includes(v.mode)) extra = codeCard();
    $('title').textContent = title;
    $('how').textContent = how;
    $('status').textContent = status;
    $('extra').innerHTML = extra;
    $('play').hidden = v.mode !== MODE.Picker;
    $('settings').hidden = v.mode !== MODE.Picker;
    $('home').hidden = v.mode === MODE.Picker || v.mode === MODE.Asleep;
    document.querySelectorAll('#columns button').forEach((b) => b.setAttribute('aria-current', +b.dataset.game === game));
  }

  const icon = (h) => `<svg viewBox="0 0 28 28" aria-hidden="true"><path d="${heartPath(14, 13.5, 23)}" fill="${h.cap}" stroke="${h.edge}" stroke-width="1.2"/></svg>`;
  function buildList() {
    $('tabs').innerHTML = HEARTS.map((h) => `<button type="button">${icon(h)}${h.group}</button>`).join('');
    $('columns').innerHTML = HEARTS.map((h, c) => {
      let items = '';
      for (let i = 0, g; i < 8 && (g = core._rtp_picker(c, i)); i++) {
        const p = playersIn(g);
        items += `<li><button type="button" data-game="${g}">${nameOf(g)}<small>${p > 2 ? `2 to ${p} devices` : p === 2 ? '2 devices' : ''}</small></button></li>`;
      }
      return `<section class="column"><h3>${icon(h)}${h.group}</h3><ol>${items}</ol></section>`;
    }).join('');
    const showTab = (t) => {
      tab = t;
      [...$('tabs').children].forEach((b, i) => b.setAttribute('aria-pressed', i === tab));
      [...$('columns').children].forEach((c, i) => c.classList.toggle('open', i === tab));
    };
    [...$('tabs').children].forEach((b, i) => { b.onclick = () => showTab(i); });
    showTab(0);
    $('columns').onclick = (e) => {
      const b = e.target.closest('button');
      if (b) open(+b.dataset.game);
    };
  }

  // -------------------------------------------------- Controls

  const pick = $('count').querySelector('.pick');
  pick.innerHTML = Array.from({ length: DEVICES }, (_, i) => `<button type="button">${i + 1}</button>`).join('');
  [...pick.children].forEach((b, i) => { b.onclick = () => setDevices(i + 1); });
  $('play').onclick = () => open(read(0).selected);
  $('home').onclick = () => { toys[0].release(); core._rtp_home(0); };
  // Holds blue, green and yellow for two seconds, as you would on the device.
  $('settings').onclick = () => core._rtp_hold(0, 0b01110, 2100);
  const showSound = () => {
    $('sound').textContent = sound.on ? 'Sound on' : 'Sound off';
    $('sound').setAttribute('aria-pressed', sound.on);
  };
  $('sound').onclick = () => { saved.set('sound', sound.on = !sound.on); showSound(); };
  showSound();

  const heartKey = (e) => {
    const m = /^(?:Digit|Numpad)(\d)$/.exec(e.code);
    if (!m) return null;
    const k = (+m[1] + 9) % 10; // 1 is the first heart, 0 the tenth
    const toy = k < 5 ? toys[0] : toys.slice(1, devices).find((t) => !t.robot);
    return toy && { toy, h: k % 5 };
  };
  addEventListener('keydown', (e) => {
    if (e.repeat || e.ctrlKey || e.metaKey || e.altKey) return;
    const k = heartKey(e);
    if (k) sound.unlock(), k.toy.press(k.h, true);
  });
  addEventListener('keyup', (e) => {
    const k = heartKey(e);
    if (k) k.toy.press(k.h, false);
    if (e.key === 'Shift') toys.forEach((t) => { if (t.latched.size) t.release(); });
  });
  addEventListener('blur', () => toys.forEach((t) => t.release()));
  for (const type of ['pointerdown', 'pointerup', 'keydown']) addEventListener(type, () => sound.unlock(), true);
  document.addEventListener('visibilitychange', () => { if (document.hidden) sound.quiet(); });

  // -------------------------------------------------- Go

  buildList();
  const best = saved.get('0:scores');
  if (best) showBest(best);
  toys.slice(1).forEach((t) => core._rtp_robot(t.n, 1));
  setDevices(1);

  let before = performance.now(), owed = 0;
  function frame(now) {
    // A hidden or stalled page pauses the game instead of rushing to catch up.
    owed += Math.min(100, Math.max(0, now - before));
    before = now;
    const ms = Math.floor(owed / 10) * 10;
    if (ms) {
      owed -= ms;
      core._rtp_run(ms);
      follow(read(0));
      for (let n = 0; n < devices; n++) {
        const v = read(n), toy = toys[n];
        const look = v.brightness + ':' + v.px.join();
        if (look !== toy.last) toy.last = look, drawLights(toy, v.px, v.brightness);
        toy.hearts.forEach((h, i) => h.classList.toggle('down', !!(v.held >> i & 1)));
        // Robots play silently, so that only your own notes guide you.
        if (!toy.robot) sound.set(n, v.hz, v.volume);
      }
      panel(read(0));
    }
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}).catch((e) => {
  console.error(e);
  $('title').textContent = 'The games did not start';
  $('how').textContent = 'Please try again in an up-to-date browser.';
});

function showBest(scores) {
  document.querySelectorAll('#columns button').forEach((b) => {
    const s = scores[+b.dataset.game];
    // In Memory Match the score is the number of turns, so fewer is better.
    if (s) b.querySelector('small').textContent = b.dataset.game === '14' ? `Best: ${s} turns` : `Best: ${s}`;
  });
}
