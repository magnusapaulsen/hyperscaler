// One page, three modes picked by the URL hash: #hud, #tray, #laptop.
// The game calls G(state) to push data in; clicks go back through window.ue.game.call(cmd).
const MODE = (location.hash || '#laptop').slice(1);
const stage = document.getElementById('stage');
let S = null, last = '';
let app = 'desk';

function fit() {
  const k = innerHeight / 1080;
  stage.style.transform = 'scale(' + k + ')';
  stage.style.width = (innerWidth / k) + 'px';
}
addEventListener('resize', fit); fit();

// a soft tick under every button that does something
document.addEventListener('pointerdown', e => {
  const b = e.target.closest('button');
  if (b && !b.disabled && !b.closest('.lights button:not(:first-child)')) send('click');
}, true);
function send(cmd) {
  if (window.ue && window.ue.game) window.ue.game.call(cmd);
  else console.log('cmd:', cmd);
}
const esc = s => String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const money = v => (v < 0 ? '-$' : '$') + Math.round(Math.abs(v)).toLocaleString('en-US');
const rate = v => '$' + v.toFixed(2) + '/s';
// 64, 1,500, $20k and 2.5m are all numbers
function readNum(t) {
  const m = String(t).toLowerCase().replace(/[$,\s%]/g, '').match(/^(\d*\.?\d+)([kmb]?)$/);
  return m ? +m[1] * ({ k: 1e3, m: 1e6, b: 1e9 }[m[2]] || 1) : NaN;
}
// A number you can click into and type over. What you typed goes where the # is in the command.
const num = (cmd, value, more) => '<input type="text" inputmode="numeric" autocomplete="off" spellcheck="false" class="num" data-num="' + cmd + '" value="' + value + '" ' + (more || '') + '>';
function commit(el) {
  const v = el.dataset.text !== undefined ? el.value.trim() : readNum(el.value), was = el.getAttribute('value');
  if (el.dataset.text === undefined && isNaN(v)) { el.value = was || ''; return; }
  if (el.dataset.num) send(el.dataset.num.replace('#', v));
}
const thumb = id => '../Thumbs/' + id + '.png';

// Updates the page in place. Numbers on screen change many times a second while you mine, and a button
// that is replaced between mouse-down and mouse-up never gets its click.
function morph(from, to) {
  const a = [...from.childNodes], b = [...to.childNodes];
  b.forEach((n, i) => {
    const o = a[i];
    if (!o) from.appendChild(n);
    else if (o.nodeType !== n.nodeType || o.nodeName !== n.nodeName) from.replaceChild(n, o);
    else if (o.nodeType !== 1) { if (o.nodeValue !== n.nodeValue) o.nodeValue = n.nodeValue; }
    else {
      for (const at of [...o.attributes]) if (!n.hasAttribute(at.name)) o.removeAttribute(at.name);
      for (const at of [...n.attributes]) if (o.getAttribute(at.name) !== at.value) o.setAttribute(at.name, at.value);
      if (o.nodeName === 'INPUT' && o !== document.activeElement && n.hasAttribute('value') && o.value !== n.getAttribute('value')) o.value = n.getAttribute('value');
      morph(o, n);
    }
  });
  for (let i = a.length - 1; i >= b.length; i--) a[i].remove();
}
function paint(el, html) {
  if (el._html === html) return false;
  if (el._html == null) el.innerHTML = html;
  else { const t = el.cloneNode(false); t.innerHTML = html; morph(el, t); }
  el._html = html; return true;
}

/* ------------------------------------------------------------- HUD */
// Inked lettering, like the menu: an outline layer with a hard shadow, and a two-tone fill on top of it.
const ink = (t, size, cls) => '<div class="ink ' + (cls || '') + '" d="' + esc(t) + '" style="font-size:' + size + 'px"><span>' + esc(t) + '</span></div>';
function keys(line) {
  // "[E] Put it down     [Scroll] Rotate" -> a slanted key and what it does. E is the one that glows amber.
  const out = [], re = /\[([^\]]+)\]\s*([^\[]*)/g;
  let m, first = line.indexOf('[');
  if (first !== 0) out.push('<div class="k">' + ink((first < 0 ? line : line.slice(0, first)).trim(), 28, 's') + '</div>');
  while ((m = re.exec(line))) out.push('<div class="k"><kbd' + (m[1] === 'E' ? ' class="hot"' : '') + '>' + esc(m[1]) + '</kbd>' + (m[2].trim() ? ink(m[2].trim(), 28, 's') : '') + '</div>');
  return out.join('');
}
const STAT = {
  power: '<path d="M14 0 L-12 24 L2 24 L-10 50 L22 18 L7 18 Z" fill="#f6b53c" stroke="#0b0b0d" stroke-width="9" stroke-linejoin="round"/><path d="M14 0 L-12 24 L2 24 L-10 50 L22 18 L7 18 Z" fill="#f6b53c"/>',
  heat: '<path d="M-7 -2 a7 7 0 0 1 14 0 V26 a13 13 0 1 1 -14 0 Z" fill="#f4efe4" stroke="#0b0b0d" stroke-width="5"/><circle cy="37" r="8" fill="#d9452f"/><path d="M0 37 V10" stroke="#d9452f" stroke-width="6"/>',
  train: '<path d="M0 -2 L7 18 L27 25 L7 32 L0 52 L-7 32 L-27 25 L-7 18 Z" fill="#f4efe4" stroke="#0b0b0d" stroke-width="5" stroke-linejoin="round"/>'
};
// a row of ten cells; part is 0..1, tone is ok, warn or bad
function stat(kind, part, tone, text) {
  const n = part > 0 ? Math.max(1, Math.min(10, Math.round(part * 10))) : 0;
  let c = '';
  for (let i = 0; i < 10; i++) c += '<i class="' + (i < n ? 'on' : '') + '"></i>';
  return '<div class="stat ' + tone + '"><svg width="50" height="46" viewBox="-30 -8 60 66">' + STAT[kind] + '</svg><div class="cells">' + c + '</div>' + ink(text, 25, 's' + (tone === 'bad' ? ' red' : '')) + '</div>';
}

// The cash counter rolls to its new value, and what came in or went out pops up beside it.
const purse = { real: null, shown: 0, sum: 0, since: 0 };
function pop(v) {
  const el = document.getElementById('pop'); if (!el) return;
  el.innerHTML = ink((v < 0 ? '-$' : '+$') + Math.abs(Math.round(v)).toLocaleString('en-US'), 42, v < 0 ? 'red' : 'green');
}
function countCash(s) {
  const now = performance.now();
  if (purse.real === null) { purse.real = purse.shown = s.cash; purse.since = now; return; }
  const d = s.cash - purse.real;
  purse.real = s.cash;
  if (Math.abs(d) > 5 + Math.abs(s.income - s.cost) * 3) { pop(d); return; }  // bought or sold something
  purse.sum += d;                                                              // steady earnings, added up for a while
  if (now - purse.since > 4000 && Math.abs(purse.sum) >= 1) { pop(purse.sum); purse.sum = 0; purse.since = now; }
}
function rollCash() {
  const el = document.getElementById('cash');
  if (!el || purse.real === null) return;
  const d = purse.real - purse.shown;
  purse.shown = Math.abs(d) < 1 ? purse.real : purse.shown + d * 0.25;
  paint(el, ink(money(purse.shown), 88, 'num'));
}

function initHud() {
  stage.innerHTML = '<div id="hud"><div id="world">'
    + '<div id="money"><div class="top"><div id="cash" class="strip"></div><div id="pop"></div></div><div id="stats"></div></div>'
    + '<div id="right"><div id="goal"></div></div><div id="where"></div>'
    + '<div id="cross"></div><div id="prompt"></div><div id="held"></div>'
    + '<div id="f1"><kbd>F1</kbd>' + ink('Controls', 22, 's') + '</div><div id="help"></div></div>'
    + '<div id="coach"></div><div id="flash"></div></div>';
  const t = document.createElement('div'); t.id = 'toasts';
  document.getElementById('right').appendChild(t);
  setInterval(rollCash, 40);
  setTimeout(() => { const f = document.getElementById('f1'); if (f) f.classList.add('gone'); }, 240000);  // you know it by now
}
const toastEls = new Map();
let wasAt = '';
function renderHud(s) {
  const $ = id => document.getElementById(id);
  const b = s.build;
  $('world').style.display = b ? 'none' : '';
  countCash(s);

  const load = s.cap > 0 ? s.watts / s.cap : 0, w = v => Math.round(v).toLocaleString('en-US');
  let stats = stat('power', s.tripped ? 1 : load, s.tripped || load > .95 ? 'bad' : load > .8 ? 'warn' : 'ok',
    s.tripped ? 'Breaker tripped!' : w(s.watts) + ' of ' + w(s.cap) + ' W');
  // 30 degrees, where machines start to slow down, is seven cells
  if (s.temp !== undefined) stats += stat('heat', (s.temp - 10) / 30 + .03, s.slow > 0 ? 'bad' : s.temp >= 27 ? 'warn' : 'ok',
    s.temp + '\u00b0C' + (s.slow > 0 ? ', earning ' + s.slow + '% less' : ''));
  if (s.training) { const m = /(\d+)%/.exec(s.training); stats += stat('train', m ? m[1] / 100 : 0, 'ok', s.training.replace(/\s+/g, ' ')); }
  paint($('stats'), stats);

  $('goal').style.display = s.hints ? '' : 'none';
  paint($('goal'), '<div class="tag">Next</div><div class="strip">' + ink(s.goalTitle, 32) + '</div>');
  if (s.place !== wasAt) { wasAt = s.place; $('where').innerHTML = ink(s.place, 72); }

  $('cross').className = s.prompt ? 'on' : '';
  paint($('prompt'), s.prompt ? '<div class="keys">' + keys(s.prompt) + '</div>' + (s.prompt2 ? '<div class="info">' + s.prompt2.split(/\s{2,}[-|]\s{2,}/).map(t => ink(t.trim(), 20, 's')).join('') + '</div>' : '') : '');
  $('held').style.display = s.held ? '' : 'none';
  if (s.held) paint($('held'), ink(s.held, 28, 's'));
  $('help').style.display = s.help ? '' : 'none';
  if (s.help) paint($('help'), '<h2>Controls</h2><div class="g">' + [
      ['WASD', 'Walk'], ['Shift', 'Run'], ['E', 'Pick up, put down, use'], ['Scroll', 'Rotate while placing'],
      ['G', 'Drop'], ['R', 'Open a finished PC'], ['Esc', 'Pause and settings'], ['Space', 'Jump'], ['Esc', 'Leave laptop or build mode'],
      ['[  ]', 'Mouse sensitivity'], ['F1', 'Close this'], ['M', 'Sound on / off'], ['F8', 'Cheat: free PC kit'], ['F9', 'Cheat: +$100k'], ['F10', 'Cheat: next location']
    ].map(k => '<div class="l"><kbd>' + k[0] + '</kbd>' + k[1] + '</div>').join('')
    + '</div><div class="now"><b>' + esc(s.goalTitle) + '</b>' + esc(s.goal) + '</div>');

  $('coach').style.display = b ? '' : 'none';
  if (b) {
    paint($('coach'), '<div class="strip">' + (b.fitting
      ? ink(b.progress + '%', 38, 'num') + '<div>' + ink(b.text, 25, 's') + ink('Esc or right-click to put the part back', 18, 's dim') + '</div>'
      : icon(b.ok ? 'check' : 'bolt', 38) + '<div>' + ink(b.text, 25, 's') + ink('Pick a part from the tray. Esc to step away.', 18, 's dim') + '</div>') + '</div>');
  }
  const f = $('flash');
  f.style.display = b && b.flash ? '' : 'none';
  if (b && b.flash) paint(f, ink(b.flash, 40));

  const box = $('toasts');
  const seen = new Set();
  for (const t of s.toasts.slice(-4)) {
    const key = t.id; seen.add(key);
    let el = toastEls.get(key);
    if (!el) { el = document.createElement('div'); el.className = 'toast'; el.innerHTML = ink(t.text, 23, 's flat'); box.appendChild(el); toastEls.set(key, el); }
    el.style.opacity = t.alpha;
  }
  for (const [k, el] of toastEls) if (!seen.has(k)) { el.remove(); toastEls.delete(k); }
}

/* ------------------------------------------------------------- parts tray */
function initTray() {
  stage.innerHTML = '<div id="tray"><h2>Parts</h2><p>Click a part to fit it</p><div class="list" id="list"></div><div class="foot" id="foot"></div></div>';
  stage.addEventListener('click', e => {
    const b = e.target.closest('[data-cmd]');
    if (b && !b.disabled) send(b.dataset.cmd);
  });
}
function renderTray(s) {
  const t = s.tray; if (!t) return;
  paint(document.getElementById('list'), t.parts.length ? t.parts.map(p =>
    '<button class="part' + (p.current ? ' cur' : '') + (p.why ? ' no' : '') + '" data-cmd="fit ' + p.key + '">'
    + '<img src="' + thumb(p.id) + '"><div><b>' + esc(p.name) + '</b><span>' + esc(p.why || p.cat + (p.boxed ? ', still boxed' : '')) + '</span></div></button>'
  ).join('') : '<div class="empty">No parts nearby.<br>Order some on the laptop.</div>');
  const dis = c => c ? ' disabled' : '';
  document.querySelector('#tray p').textContent = t.known ? 'You know this one. Click a part and it goes straight in.' : 'Click a part to fit it';
  paint(document.getElementById('foot'), (t.known ? '<button class="auto" data-cmd="fitall"' + dis(t.fitting || !t.parts.length) + '>Fit all parts</button>' : '')
    + (t.techs > 0 ? '<button class="auto" data-cmd="staffbuild"' + dis(t.fitting) + '>Have a technician build it</button>' : '') +
      '<button class="go" data-cmd="power"' + dis(t.fitting) + '>' + icon('check', 28) + 'Finish build</button>'
    + '<button class="wide" data-cmd="remove"' + dis(t.fitting || !t.hasParts) + '>' + icon('undo', 22) + 'Take out last part</button>'
    + '<button data-cmd="pickup"' + dis(t.fitting) + '>Pick up case</button><button data-cmd="done">Done</button>');
}

/* ------------------------------------------------------------- laptop */
const SITES = [
  { id: 'shop', name: 'PartHaus', icon: 'cart', url: 'parthaus.com' },
  { id: 'coin', name: 'CoinBay', icon: 'chart', url: 'coinbay.io' },
  { id: 'crew', name: 'CrewUp', icon: 'people', url: 'crewup.work' },
  { id: 'space', name: 'SpaceFinder', icon: 'home', url: 'spacefinder.estate' },
  { id: 'lab', name: 'Lab', icon: 'spark', url: 'your.lab' }
];
const CATS = [['Servers', 'Servers'], ['Prebuilt', 'Prebuilt'], ['Case', 'Cases'], ['Motherboard', 'Motherboards'], ['CPU', 'Processors'], ['Cooler', 'Coolers'], ['RAM', 'Memory'], ['Storage', 'Storage'], ['GPU', 'Graphics cards'], ['PSU', 'Power supplies'], ['Cable', 'Cables'], ['Cooling', 'Cooling'], ['Rack', 'Rack gear'], ['Sell', 'Sell parts']];
const HERO = {
  Servers: ['Servers', 'Design a server and the rack around it, then order as many as you want.'],
  Sell: ['Sell parts', 'Loose parts sell for 60% of what they cost. To sell a part that is inside a PC, open the PC and take it out first.'],
  Cooling: ['Cooling', 'Every watt your machines draw ends up as heat. Above 30 degrees they slow down and earn less.'],
  Cable: ['Cables', 'A PC needs two: power to an outlet and ethernet to the network box. A rack needs a rack power cable and a fiber cable.'],
  Prebuilt: ['Prebuilt', 'PCs that come ready built. You pay a bit more than the parts cost, and skip picking them and putting them together.'],
  Case: ['Cases', 'Towers for normal PCs. The open frame is for rigs with lots of graphics cards.'],
  Motherboard: ['Motherboards', 'The motherboard decides how many graphics cards you can run.'],
  CPU: ['Processors', 'Any desktop processor fits any desktop motherboard. For web hosting this is what earns the money, together with memory and storage.'],
  Cooler: ['Coolers', 'A PC won\u2019t boot without one.'],
  RAM: ['Memory', 'Normal RAM for PCs, server RAM for servers.'],
  Storage: ['Storage', 'Every PC needs at least one drive. The standard PC has room for 2 SSDs and 2 hard drives, the small one and the open rig for 1 SSD and 2 hard drives. A server takes up to 4 server SSDs.'],
  GPU: ['Graphics cards', 'Crypto can run well on cheap cards. AI wants lots of VRAM on one card. Rendering wants raw speed.'],
  PSU: ['Power supplies', 'It has to supply more watts than all your parts draw together.'],
  Rack: ['Rack gear', 'One rack, one switch, up to eight servers. AI servers move a lot of data, so match the switch to the job.']
};
let cat = 'Motherboard', batch = 8;
const places = ['', 'Warehouse', 'Datacenter', 'Gigafactory'];

function spark(h, w, ht, color) {
  if (!h || h.length < 2) return '';
  const lo = Math.min(...h), hi = Math.max(...h), r = (hi - lo) || 1;
  const pts = h.map((v, i) => (i / (h.length - 1) * w).toFixed(1) + ',' + (ht - 4 - (v - lo) / r * (ht - 8)).toFixed(1)).join(' ');
  return '<svg class="spark" width="' + w + '" height="' + ht + '"><polyline points="' + pts + '" fill="none" stroke="' + color + '" stroke-width="3" stroke-linejoin="round" stroke-linecap="round"/></svg>';
}

function desk() { return ''; }

// Draw up a server and the rack around it, then order it by the rack or one at a time
let svTab = 'design', rackN = 1, svBy = 'rack';
function rackGroups(s, d) {
  const g = d.groups || [];
  if (!g.length) return '<div class="ph-empty">No racks yet. Design a server, then order it by the rack.</div>';
  const act = (cmd, label, off) => '<button data-cmd="' + cmd + '"' + (off ? ' disabled' : '') + '>' + label + '</button>';
  return '<p class="sv-hint">Racks that are the same are listed together, and a change goes for all of them.</p>' + g.map(x => {
    const gap = (8 - x.servers) * x.racks, own = Math.min(d.liquidOwn || 0, x.racks), cost = (x.racks - own) * d.liquidPrice;
    return '<div class="rk"><div class="rk-n"><b class="num">' + x.racks + '</b>' + (x.racks === 1 ? 'rack' : 'racks') + '</div><div class="rk-b"><h3>' + (x.servers ? x.servers + ' of 8 servers, ' + esc(x.holds) + ' each' : 'Empty') + '</h3>'
      + '<p>' + (x.plan ? 'Only for <b>' + esc(x.plan) + '</b>.' : 'Takes any server.') + ' ' + (x.watts / 1000 / x.racks).toFixed(0) + ' kW per rack. ' + (x.liquid ? 'Liquid cooled.' : 'Cooled by air, so all its heat goes into the room.') + (x.slow ? ' <em>The switch is too slow for what these servers do.</em>' : '') + '</p>'
      + '<div class="rk-a">' + (x.liquid ? '' : act('racks liquid ' + x.key, 'Add liquid cooling, ' + (cost ? money(cost) : 'you have the kits'), d.liquidPrice > s.cash && !own))
      + d.switches.filter(w => w.id !== x.switch).map(w => { const each = w.price - (x.switchBack || 0); return act('racks switch ' + x.key + ' ' + w.id, esc(w.name) + ', ' + (each < 0 ? 'get ' + money(-each * x.racks) + ' back' : money(each * x.racks)), each > s.cash); }).join('')
      + (gap > 0 ? act('racks fill ' + x.key, 'Order ' + gap + ' × ' + esc(x.plan || d.name || 'the server on your drawing board')) : '')
      + (x.plan ? act('racks free ' + x.key, 'Let any server in') : act('racks plan ' + x.key, 'Only for ' + esc(d.name || 'the server on your drawing board'))) + '</div></div></div>';
  }).join('');
}
function serverPage(s) {
  const d = s.design, w = s.crew || {};
  if (!d) return '';
  const of = c => d.choices.filter(x => x.cat === c);
  const pick = (list, on, cmd, sub) => '<div class="sv-pick">' + list.map(p => '<button class="' + (p.id === on ? 'on' : '') + '" data-cmd="' + cmd + ' ' + p.id + '"><img src="' + thumb(p.id) + '"><b>' + esc(p.name) + '</b><span>' + sub(p) + '</span><em class="num">' + money(p.price) + '</em></button>').join('') + '</div>';
  const count = (n, cmd, from, to, zero) => '<div class="sv-n">' + Array.from({ length: to - from + 1 }, (_, i) => i + from).map(i => '<button class="' + (i === n ? 'on' : '') + (i === 0 ? ' w' : '') + '" data-cmd="' + cmd + ' ' + i + '">' + (i === 0 ? zero : i) + '</button>').join('') + '</div>';
  const row = (title, text, right) => '<div class="sv-row"><h2>' + title + (text ? '<span>' + text + '</span>' : '') + '</h2>' + (right || '') + '</div>';
  const miss = w.missing || [], racks = (d.groups || []).reduce((n, g) => n + g.racks, 0);
  const stat = (n, v) => '<div>' + n + '<b class="num">' + v + '</b></div>';
  const tb = gb => gb >= 1000 ? (gb / 1000) + ' TB' : gb + ' GB';
  const top = (w.need ? '<div class="sv-need"><p><b>Your engineers are waiting.</b> ' + esc(w.need) + '</p>' + (miss.length ? '<button data-cmd="cart racks 0">Add ' + miss.map(m => m.count + ' \u00d7 ' + esc(m.name)).join(', ') + ' to the cart</button>' : '') + '</div>' : '')
    + '<div class="sv-tabs"><button data-svtab="design" class="' + (svTab === 'design' ? 'on' : '') + '">Design a rack</button><button data-svtab="racks" class="' + (svTab === 'racks' ? 'on' : '') + '">Racks you have <span class="num">' + racks + '</span></button></div>';
  if (svTab === 'racks') return top + rackGroups(s, d);
  const sw = d.switches.find(x => x.id === d.switch) || { gbps: 0 }, slow = sw.gbps < d.rackNeeds;
  const byRack = svBy === 'rack', nServ = batch;
  const want = (n, price, spaces) => d.err ? 'It can\u2019t start like this' : spaces !== undefined && n > spaces ? (spaces ? 'Room for ' + spaces + ' more racks' : 'No rack space left') : s.cash < price ? 'You need ' + money(price - s.cash) + ' more' : '';
  const pBuilt = d.rackBuilt * rackN, pParts = d.rackParts * rackN, pServ = d.price * nServ;
  const bBuilt = want(rackN, pBuilt, d.spaces), bParts = want(rackN, pParts, d.spaces), bServ = want(nServ, pServ);
  return top
    + '<div class="sv-saved">' + d.saved.map((x, i) => '<div class="' + (x.name === d.name ? 'on' : '') + '"><button data-cmd="design load ' + i + '"><b>' + esc(x.name) + '</b><span>' + esc(x.text) + '</span><em class="num">' + money(x.price) + '</em></button><button class="x" title="Delete" data-cmd="design delete ' + i + '">\u00d7</button></div>').join('')
    + '<div><button data-cmd="design new">+ New design</button></div></div>'
    + row('Graphics cards', 'per server', count(d.gpus, 'design gpus', 1, 8)) + pick(of('gpu'), d.gpu, 'design gpu', p => p.gb + ' GB, ' + p.watts + ' W')
    + row('Processor') + pick(of('cpu'), d.cpu, 'design cpu', p => 'Hosting score ' + p.score + ', ' + p.watts + ' W')
    + row('Processor cooler') + pick(of('cooler'), d.cooler, 'design cooler', p => 'Cools up to ' + p.watts + ' W')
    + row('Memory', d.ramGb + ' GB in all', count(d.rams, 'design rams', 1, 8)) + pick(of('ram'), d.ram, 'design ram', p => p.gb + ' GB each')
    + row('Storage', tb(d.diskGb) + ' in all', count(d.drives, 'design drives', 1, 4)) + pick(of('drive'), d.drive, 'design drive', p => tb(p.gb) + ' each')
    + row('Power supplies', d.psuPick ? '' : 'Auto puts in ' + d.psus, count(d.psuPick, 'design psus', 0, 4, 'Auto')) + pick(of('psu'), d.psu, 'design psu', p => p.watts + ' W each')
    + row('Chassis and motherboard', 'there is one of each') + pick(of('chassis').concat(of('board')), d.chassis, 'design none', p => 'Comes with every server').replace(/ data-cmd="design none [a-z_]+"/g, ' disabled')
    + '<div class="sv-rack">' + row('The rack', 'steel, power and fiber cables come with it', '<div class="sv-c"><span>Servers in each</span>' + count(d.perRack, 'design perrack', 1, 8) + '</div>')
    + pick(d.switches, d.switch, 'design switch', p => p.gbps + ' Gbps') + (slow ? '<p class="sv-err">Training AI in all of them at once needs ' + Math.round(d.rackNeeds) + ' Gbps. With this switch they get in line for the network.</p>' : '')
    + row('Cooling') + '<div class="sv-pick two"><button class="' + (d.liquid ? 'on' : '') + '" data-cmd="design liquid 1"><img src="' + thumb('rack_liquid') + '"><b>Liquid</b><span>' + (d.rackWatts * .04 / 1000).toFixed(1) + ' kW of heat into the room per rack</span><em class="num">' + money(d.liquidPrice) + '</em></button><button class="' + (d.liquid ? '' : 'on') + '" data-cmd="design liquid 0"><img src="' + thumb('rack_42') + '"><b>Air</b><span>' + (d.rackWatts / 1000).toFixed(0) + ' kW of heat into the room per rack</span><em class="num">$0</em></button></div></div>'
    + '<div class="sv-buy"><div class="sv-sum">' + stat('One server', money(d.price)) + stat('Draws', (d.watts / 1000).toFixed(1) + ' kW') + stat('Earns', d.rate > 0 ? money(d.rate) + '/s' : '-') + stat('Best at', d.job ? esc(d.job) : '-') + stat('One full rack', money(d.rackBuilt)) + stat('Rack draws', (d.rackWatts / 1000).toFixed(0) + ' kW') + '</div>'
    + (d.err ? '<p class="sv-err">' + esc(d.err) + '</p>' : '')
    + '<div class="sv-order"><label>Name<input type="text" maxlength="24" spellcheck="false" autocomplete="off" data-text data-num="design name #" value="' + esc(d.name) + '" placeholder="Give it a name"></label><button class="save" data-cmd="design save">Save design</button>'
    + '<div class="sv-by"><button data-svby="rack" class="' + (byRack ? 'on' : '') + '">Racks</button><button data-svby="one" class="' + (byRack ? '' : 'on') + '">Single servers</button></div>'
    + '<label>How many<input type="text" class="num" inputmode="numeric" autocomplete="off" maxlength="3" data-' + (byRack ? 'rackn' : 'batch') + ' value="' + (byRack ? rackN : batch) + '"></label>'
    + (byRack ? '<button class="go alt" data-cmd="design racks ' + rackN + ' parts"' + (bParts ? ' disabled' : '') + '>' + (bParts ? esc(bParts) : 'In parts, ' + money(pParts)) + '<em>' + (w.staff && w.staff.length ? 'Your engineers build the servers' : 'Somebody has to build them') + '</em></button>'
        + '<button class="go" data-cmd="design racks ' + rackN + ' built"' + (bBuilt ? ' disabled' : '') + '>' + (bBuilt ? esc(bBuilt) : 'Ready built, ' + money(pBuilt)) + '<em>Runs when it arrives</em></button>'
      : '<button class="go" data-cmd="design order ' + nServ + '"' + (bServ ? ' disabled' : '') + '>' + (bServ ? esc(bServ) : 'Order ' + nServ + ' for ' + money(pServ)) + '<em>In parts, for racks you already have</em></button>')
    + '</div><div class="sv-foot"><span>' + (byRack ? 'The hall has ' + d.spaces + ' free rack spaces.' : 'You have room for ' + Math.max(0, w.slots - w.coming - w.boxes - w.building - w.waiting) + ' more servers in your racks.') + '</span></div></div>';
}

// What the truck is still holding
function truckBox(s) {
  const t = s.truck || [];
  if (!t.length) return '';
  return '<div class="ph-truck"><h5>' + icon('truck', 20) + 'Waiting in the truck</h5><p>There is no room for these yet. They come in by themselves when there is.</p>'
    + t.map(l => '<div><span><b class="num">' + l.count + '</b> ' + esc(l.name) + '</span><button data-cmd="truck back ' + l.id + '">Send back, ' + money(l.price * l.count) + '</button></div>').join('') + '</div>';
}

function prebuiltCards(s) {
  const d = s.designs || [];
  if (!d.length) return '<div class="ph-empty">Nothing here yet. Put together one PC yourself first, then you can order them ready built.</div>';
  return '<div class="ph-grid">' + d.map(p => '<div class="card"><div class="pic"><img src="' + thumb(p.id) + '"></div>'
    + '<div class="body"><h3>' + esc(p.name) + '</h3><div class="badge">' + esc(p.badge) + '</div><div class="line">' + esc(p.line) + '</div>'
    + '<div class="buy"><span class="price num">' + money(p.price) + '</span><button data-cmd="prebuilt ' + p.i + '"' + (s.cash < p.price ? ' disabled' : '') + '>' + (s.cash < p.price ? 'Too pricey' : 'Order') + '</button><button data-cmd="prebuilt ' + p.i + ' 5"' + (s.cash < p.price * 5 ? ' disabled' : '') + '>Order 5</button></div></div></div>').join('') + '</div>';
}

let sellAsk = '';
function sellCards(s) {
  const d = s.sell || [], pcs = s.computers || [];
  const list = !pcs.length ? '' : '<h2 class="ph-h">Your computers</h2><div class="ph-pcs">' + pcs.map(m => '<div class="ph-pc"><b>' + esc(m.name) + '</b><span>' + esc(m.summary) + '</span><em class="num">' + money(m.price) + '</em>'
    + (sellAsk === m.id ? '<button class="sure" data-cmd="sellpc ' + m.id + '">Yes, sell it</button>' : '<button data-sellask="' + m.id + '">Sell</button>') + '</div>').join('') + '</div>';
  if (!d.length) return list || '<div class="ph-empty">You have nothing to sell.</div>';
  return list + (list ? '<h2 class="ph-h">Loose parts</h2>' : '') + '<div class="ph-grid">' + d.map(p => '<div class="card"><div class="pic"><img src="' + thumb(p.id) + '"></div>'
    + '<div class="body"><h3>' + esc(p.name) + '</h3><div class="badge">You have ' + p.count + '</div><div class="line">' + (p.inUse ? (p.inUse === p.count ? (p.count === 1 ? 'Set up in the room' : 'All set up in the room') : p.inUse + ' set up in the room. Spare ones sell first.') : '') + '</div>'
    + '<div class="buy"><span class="price num">' + money(p.price) + '</span><button data-cmd="sellpart ' + p.id + '">Sell one</button>' + (p.count > 1 ? '<button data-cmd="sellpart ' + p.id + ' ' + p.count + '">Sell all</button>' : '') + '</div></div></div>').join('') + '</div>';
}
function bars(p) {
  if (!p.bars) return '';
  return '<div class="bars">' + (p.barNames || ['Crypto', 'Rendering', 'AI']).map((n, i) => '<div class="b b' + i + '"><span>' + n + '</span><u><i style="width:' + Math.max(4, p.bars[i]) + '%"></i></u>' + '' + '</div>').join('') + '</div>';
}
function cartBox(s) {
  const c = s.cart || [], wait = s.pending ? '<div class="ph-way">' + icon('truck', 20) + s.pending + (s.pending > 1 ? ' orders are' : ' order is') + ' on the way</div>' : '';
  if (!c.length) return '<div class="ph-cart empty"><h4>' + icon('cart', 22) + 'Your cart</h4><p>Add what you need, then order it all at once. It comes in one package.</p>' + wait + truckBox(s) + '</div>';
  const poor = s.cash < s.cartTotal;
  return '<div class="ph-cart"><h4>' + icon('cart', 22) + 'Your cart</h4><div class="ph-lines">'
    + c.map(l => '<div class="ph-line"><span>' + esc(l.name) + '</span><div><button data-cmd="cart sub ' + l.id + '">\u2212</button>' + num('cart set ' + l.id + ' #', l.count, 'maxlength="4" aria-label="How many"') + '<button data-cmd="cart add ' + l.id + '">+</button><i class="num">' + money(l.price * l.count) + '</i></div></div>').join('')
    + '</div><div class="ph-total"><span>Total</span><b class="num">' + money(s.cartTotal) + '</b></div>'
    + '<button class="ph-order" data-cmd="cart order"' + (poor ? ' disabled' : '') + '>' + (poor ? 'You need ' + money(s.cartTotal - s.cash) + ' more' : 'Order it all') + '</button>'
    + '<button class="ph-clear" data-cmd="cart clear">Empty the cart</button>' + wait + truckBox(s) + '</div>';
}

function partHaus(s) {
  if (cat === 'Servers' && !s.design) cat = 'Motherboard';
  const list = s.parts.filter(p => p.cat === cat).sort((a, b) => a.stage - b.stage || a.price - b.price);
  const inCart = {}; for (const l of s.cart || []) inCart[l.id] = l.count;
  return '<div class="ph-site"><div class="ph-side"><div class="ph-logo">Part<i>Haus</i></div>'
    + CATS.filter(c => (c[0] !== 'Servers' || s.design) && !(c[0] === 'Prebuilt' && s.design)).map(c => '<button class="ph-cat' + (c[0] === cat ? ' on' : '') + '" data-cat="' + c[0] + '">' + icon(c[0] === 'Servers' ? 'Rack' : c[0], 25) + c[1] + '</button>').join('')
    + '</div>'
    + '<div class="ph-main"><div class="ph-hero"><h1>' + HERO[cat][0] + '</h1><p>' + HERO[cat][1] + '</p></div>' + (cat === 'Servers' ? serverPage(s) : cat === 'Prebuilt' ? prebuiltCards(s) : cat === 'Sell' ? sellCards(s) : '<div class="ph-grid">'
    + list.map(p => {
      const locked = p.stage > s.stage, n = inCart[p.id] || 0;
      return '<div class="card' + (locked ? ' locked' : '') + '"><div class="pic"' + (locked ? '' : ' data-cmd="cart add ' + p.id + '"') + '><img src="' + thumb(p.id) + '">'
        + (locked ? '<div class="lockb">' + icon('lock', 16) + places[p.stage] + '</div>' : '') + '</div>'
        + '<div class="body"><h3>' + esc(p.name) + '</h3><div class="badge">' + esc(p.badge) + '</div>' + bars(p) + '<div class="line">' + esc(p.line) + '</div>'
        + '<div class="buy"><span class="price num">' + money(p.price) + '</span><button data-cmd="cart add ' + p.id + '"' + (locked ? ' disabled' : '') + '>' + (locked ? 'Locked' : n ? 'In cart: ' + n + '  +' : 'Add to cart') + '</button></div></div></div>';
    }).join('') + '</div>') + '</div>' + cartBox(s) + '</div>';
}

let coinSel = 0;
const KEV = [5, 10, 15, 25, 50, 75, 100];
function coinBay(s) {
  const L = s.coinList || [], k = Math.min(coinSel, L.length - 1), C = L[k]; if (!C) return '';
  const h = C.hist && C.hist.length ? C.hist : [C.price];
  const prev = h.length > 10 ? h[h.length - 10] : C.price, chg = (C.price / (prev || 1) - 1) * 100, up = chg >= 0;
  const c = up ? '#2ee6a6' : '#ff6b78', W = 1000, H = 400;
  let lo = Math.min(...h, C.price), hi = Math.max(...h, C.price); const pad = (hi - lo) * .12 + C.price * .01; lo -= pad; hi += pad;
  const X = i => i / Math.max(1, h.length - 1) * (W - 62), Y = v => (hi - v) / (hi - lo) * H;
  const line = h.map((v, i) => X(i).toFixed(1) + ',' + Y(v).toFixed(1)).join(' ');
  let grid = '';
  for (let g = 1; g < 5; g++) { const v = hi - (hi - lo) * g / 5; grid += '<line x1="0" x2="' + (W - 62) + '" y1="' + H * g / 5 + '" y2="' + H * g / 5 + '" stroke="rgba(255,255,255,.06)"/><text x="' + (W - 52) + '" y="' + (H * g / 5 + 5) + '" fill="#6f8d81" font-size="15">' + (v < 40 ? v.toFixed(1) : Math.round(v)) + '</text>'; }
  const ex = X(h.length - 1), ey = Y(h[h.length - 1]);
  const svg = '<svg viewBox="0 0 ' + W + ' ' + H + '" preserveAspectRatio="none">'
    + grid + '<polyline points="' + line + '" fill="none" stroke="' + c + '" stroke-width="2" stroke-linejoin="round"/>'
    + '<circle cx="' + ex + '" cy="' + ey + '" r="5" fill="' + c + '"/></svg>';
  const off = c => c ? ' disabled' : '';
  const own = (cmd, label, no) => '<span class="own"><u>$</u><input type="text" class="num" inputmode="decimal" autocomplete="off" placeholder="Custom" data-own="' + cmd + ' # ' + k + '"' + off(no) + '><button data-ownbtn' + off(no) + '>' + label + '</button></span>';
  const worth = C.held * C.price, none = C.held < .000001;
  const trade = (cmd, label, have) => [100, 1000, 10000].map(v => '<button data-cmd="' + cmd + ' ' + v + ' ' + k + '"' + off(have < v) + '>' + money(v) + '</button>').join('')
    + [50, 100].map(v => '<button data-cmd="' + cmd + ' ' + v + '% ' + k + '"' + off(have < .01) + '>' + v + '%</button>').join('') + own(cmd, label, have < .01);
  const vs = v => v > 4 ? v + '% above its usual price' : v < -4 ? -v + '% below its usual price' : 'about its usual price';
  const best = L.reduce((b, x) => x.pays > b.pays ? x : b, L[0]);
  const rich = L.filter(x => x.vs >= s.kevAt && x.held * x.price > 1);
  const kev = s.trader
    ? '<div class="cb-box cb-kev"><small>Kev says' + (s.kevTotal > 0 ? '<span class="num">has sold for ' + money(s.kevTotal) + '</span>' : '') + '</small><p>' + (best.mining ? '<b>' + esc(best.name) + '</b> pays best right now, and that\u2019s what you\u2019re mining.' : '<b>' + esc(best.name) + '</b> pays best to mine right now.')
      + ' ' + (rich.length ? 'I\u2019d sell your <b>' + rich.map(x => esc(x.name)).join('</b> and <b>') + '</b>, it\u2019s expensive today.' : 'Nothing you hold is worth rushing to sell.') + '</p>'
      + '<div class="cb-sw"><button data-cmd="kev mine" class="' + (s.autoMine ? 'on' : '') + '"><i></i>Switch my miners to the best coin</button>'
      + '<button data-cmd="kev sell" class="' + (s.autoSell ? 'on' : '') + '"><i></i>Sell for me when a price is high</button></div>'
      + '<div class="cb-slide' + (s.autoSell ? '' : ' off') + '"><p>Sell when a coin is <b class="num" id="kevat">' + s.kevAt + '%</b> above its usual price</p><input type="range" min="5" max="100" step="1" data-kev value="' + s.kevAt + '">'
      + '<div class="ticks">' + KEV.map(v => '<button style="left:' + ((v - 5) / 95 * 100) + '%" data-cmd="kev above ' + v + '" class="' + (v === s.kevAt ? 'on' : '') + '">' + v + '</button>').join('') + '</div></div>'
      + '<div class="cb-at"><span>Or sell all ' + esc(C.name) + ' at</span><span class="own"><u>$</u>' + num('kev price ' + k + ' #', C.sellAt > 0 ? C.sellAt : '', 'placeholder="No price set"') + (C.sellAt > 0 ? '<button data-cmd="kev price ' + k + ' 0">Clear</button>' : '') + '</span></div></div>'
    : '';
  // each machine can be on a coin of its own, so count them
  const all = s.miners || 0, mineDone = all ? C.miners === all : C.next;
  const mineText = !all ? (C.next ? 'New miners start on this coin' : 'Start new miners on ' + esc(C.name))
    : C.miners === all ? (all === 1 ? 'Your miner is on this coin' : 'All ' + all + ' miners are on this coin')
    : C.miners ? C.miners + ' of ' + all + ' miners are here. Move the rest' : all === 1 ? 'Move your miner to ' + esc(C.name) : 'Move all ' + all + ' miners to ' + esc(C.name);
  return '<div class="cb-site"><div><div class="cb-tabs">' + L.map((x, i) => '<button data-coin="' + i + '" class="' + (i === k ? 'on' : '') + '"><b>' + esc(x.name) + '</b><span class="num">$' + (x.price < 40 ? x.price.toFixed(2) : Math.round(x.price)) + (x.mining ? ' (mining)' : '') + '</span></button>').join('') + '</div>'
    + '<div class="cb-price"><b class="num">$' + C.price.toFixed(2) + '</b><span class="cb-chg num ' + (up ? 'up' : 'down') + '">' + (up ? '▲ ' : '▼ ') + Math.abs(chg).toFixed(1) + '%</span><em>' + vs(C.vs) + '</em></div>'
    + '<div class="cb-chart">' + svg + '</div>'
    + '<div class="cb-news"><b>News</b>' + esc(s.news || 'Markets are quiet. Suspiciously quiet.') + '</div>'
    + '<div class="cb-dig"><p class="cb-blurb"><b>Mining.</b> ' + esc(C.blurb) + ' Mining it pays <b>' + C.pays + '%</b> of the normal rate right now.</p>'
    + '<button class="cb-mine" data-cmd="mine ' + k + '"' + (mineDone ? ' disabled' : '') + '>' + mineText + '</button></div></div>'
    + '<div class="cb-side"><div class="cb-box"><small>Your ' + esc(C.name) + '</small><div class="big num">' + C.held.toFixed(3) + ' ' + esc(C.sym) + '</div><div class="worth num">worth ' + money(worth) + '</div>'
    + '<div class="cb-btns sell">' + trade('coinsell', 'Sell', worth) + '</div></div>'
    + '<div class="cb-box"><small>Buy with your ' + money(s.cash) + '</small><div class="cb-btns buy">' + trade('coinbuy', 'Buy', s.cash) + '</div></div>'
    + kev + '</div></div>';
}

const gbps = m => (m / 1000) + ' Gbps';
function netText(n) {
  if (!n) return '';
  return 'Your PCs share a ' + gbps(n.mbps) + ' line and want ' + (n.need / 1000).toFixed(1) + ' Gbps right now.' + (n.need > n.mbps ? ' The line is full, so they earn less.' : '') + ' Racks use their own switches instead.';
}
// A logo for each company, drawn in one colour on its own ground
const LOGO = {
  norse: ['#24405e', '#f2d9a0', '<path d="M9 8h30v13H9z"/><path d="M21 21h6v20h-6z"/><path d="M19 39h10v3H19z"/><path d="M13 12h22" stroke="#24405e" stroke-width="2"/>'],
  greek: ['#f3ede0', '#1f4fa3', '<path d="M24 6 42 17H6z"/><path d="M9 20h5v16H9zM21.500 20h5v16h-5zM34 20h5v16h-5zM6 38h36v4H6z"/>'],
  liberty: ['#1c2c5b', '#ffffff', '<path d="m24 5 4.600 13.200 14 .3-11.200 8.400 4.100 13.400L24 32.300l-11.500 8 4.100-13.400L5.400 18.500l14-.3z"/>'],
  space: ['#17131f', '#ff8a5c', '<circle cx="24" cy="24" r="11"/><ellipse cx="24" cy="24" rx="20" ry="6" fill="none" stroke="#ffe3d3" stroke-width="2.600" transform="rotate(-22 24 24)"/><path d="M13.800 28.100a11 11 0 0 1 20.400-8.200z"/>'],
  ocean: ['#0c6b78', '#e9fbf6', '<path d="M24 40c0-9-1-13-6-17C13 19 8 19 5 12c8 0 15 2 19 8 4-6 11-8 19-8-3 7-8 7-13 11-5 4-6 8-6 17z"/>'],
  coffee: ['#f0d9bd', '#5b2f1a', '<path d="M8 18h26v10a12 12 0 0 1-12 12h-2A12 12 0 0 1 8 28z"/><path d="M34 21h3a5 5 0 0 1 0 10h-4" fill="none" stroke="#5b2f1a" stroke-width="3"/><path d="M15 14c-3-3 3-5 0-9M23 14c-3-3 3-5 0-9" fill="none" stroke="#5b2f1a" stroke-width="2.600" stroke-linecap="round"/>'],
  dino: ['#d9e46a', '#26401f', '<path d="M24 43c-7 0-10-5-9-11 .6-3.500 1-5-1.500-9L6 11l10 6 1-12 6 12h2l6-12 1 12 10-6-7.500 12c-2.500 4-2.100 5.500-1.500 9 1 6-2 11-9 11z"/>'],
  camelot: ['#7a1730', '#f3c64e', '<path d="M7 7h34v17c0 10-8 15-17 19C15 39 7 34 7 24z"/><path d="M22 12h4v7h7v4h-7v13h-4V23h-7v-4h7z" fill="#7a1730"/>']
};
const logo = (id, size) => { const l = LOGO[id] || LOGO.norse; return '<svg class="logo" width="' + size + '" height="' + size + '" viewBox="0 0 48 48"><rect width="48" height="48" fill="' + l[0] + '"/><g fill="' + l[1] + '">' + l[2] + '</g></svg>'; };

let foundSel = 0, foundName = '', labSel = -1, labStop = -1, labOpen = -1;
// The first thing the lab asks is what the company is called
function labFound(s, L) {
  const T = L.themes[foundSel], show = ['t1', 't2', 't3', 't4', 't5', 'i1', 'v1', 'a1', 'r1', 'g1', 'agi', 'asi'];
  return '<div class="lf"><h1>Start an AI company</h1><p>Every model you train is named after the theme you pick. You can change the company name, and the name of any model.</p>'
    + '<div class="lf-grid">' + L.themes.map((t, i) => '<button data-theme="' + i + '" class="' + (i === foundSel ? 'on' : '') + '">' + logo(t.id, 92) + '<b>' + esc(t.company) + '</b><span>' + esc(t.text) + '</span></button>').join('') + '</div>'
    + '<div class="lf-names">' + T.names.filter(n => show.includes(n.key)).map(n => '<div><span>' + esc(n.job) + '</span><b>' + esc(n.name) + '</b></div>').join('') + '</div>'
    + '<div class="lf-go"><label>Company name<input type="text" maxlength="28" spellcheck="false" autocomplete="off" data-foundname value="' + esc(foundName || T.company) + '"></label><button class="lab-go" data-found>Start ' + esc(foundName || T.company) + '</button></div></div>';
}

const COL = 120, ROW = 84, NW = 108, NH = 54;
const KIND = { Language: '#7aa2ff', Reasoning: '#c79bff', Images: '#ff9f5a', Video: '#ff7183', Audio: '#4fd1c0', Agents: '#f0d05a', Multimodal: '#ffffff', General: '#ffffff', Special: '#8f97a3' };
const nx = n => n.x * COL + NW / 2 + 8, ny = n => n.y * ROW + NH / 2 + 8;
// Arrows only go between neighbours: what is already implied by a longer way round is left out
function labEdges(M) {
  const above = M.map(() => new Set());
  const up = i => { if (above[i].done) return above[i]; above[i].done = true; for (const j of M[i].needs) { above[i].add(j); for (const k of up(j)) above[i].add(k); } return above[i]; };
  M.forEach((_, i) => up(i));
  const out = [];
  M.forEach((n, i) => n.needs.forEach(j => {
    if (n.needs.some(k => k !== j && above[k].has(j))) return;
    const a = M[j], x1 = nx(a), y1 = ny(a) + NH / 2, x2 = nx(n), y2 = ny(n) - NH / 2 - 7, gap = ROW - NH, r = y2 - y1;
    let d;
    if (n.y - a.y <= 1) d = 'M' + x1 + ' ' + y1 + 'C' + x1 + ' ' + (y1 + r * .6) + ' ' + x2 + ' ' + (y1 + r * .4) + ' ' + x2 + ' ' + y2;
    else {
      // go straight down the column that is empty, and change column in the gap between two rows
      const blocked = M.some(o => o.y > a.y && o.y < n.y && Math.abs(o.x - a.x) < .9);
      d = blocked ? 'M' + x1 + ' ' + y1 + 'C' + x1 + ' ' + (y1 + gap * .7) + ' ' + x2 + ' ' + (y1 + gap * .3) + ' ' + x2 + ' ' + (y1 + gap) + 'L' + x2 + ' ' + y2
        : 'M' + x1 + ' ' + y1 + 'L' + x1 + ' ' + (y2 - gap) + 'C' + x1 + ' ' + (y2 - gap * .3) + ' ' + x2 + ' ' + (y2 - gap * .7) + ' ' + x2 + ' ' + y2;
    }
    out.push('<path class="' + (a.done ? 'lit' : '') + '" d="' + d + '" marker-end="url(#' + (a.done ? 'ar1' : 'ar0') + ')"/>');
  }));
  return out.sort((a, b) => a.includes('lit') - b.includes('lit')).join('');
}
function labMap(L, sel) {
  const M = L.map, H = Math.max(...M.map(n => n.y)) * ROW + NH + 16;
  return '<div class="lm-scroll"><div class="lm" style="height:' + H + 'px"><svg width="970" height="' + H + '"><defs>' + ['ar0', 'ar1'].map((a, i) => '<marker id="' + a + '" viewBox="0 0 8 8" refX="4" refY="4" markerWidth="8" markerHeight="8" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0 8 4 0 8z" fill="' + (i ? '#e9e6df' : '#4a4e57') + '"/></marker>').join('') + '</defs>' + labEdges(M) + '</svg>'
    + M.map((n, i) => {
      const run = L.runs.find(r => r.node === i), st = run ? 'run' : n.done ? 'done' : n.can ? 'can' : 'lock';
      return '<button class="ln ' + st + (n.end && i < M.length && n.kind !== 'General' ? ' end' : '') + (i === sel ? ' sel' : '') + '" data-node="' + i + '" style="left:' + (nx(n) - NW / 2) + 'px;top:' + (ny(n) - NH / 2) + 'px;--k:' + (KIND[n.kind] || '#fff') + '"><b>' + esc(n.name) + '</b><span>' + esc(n.job) + '</span>'
        + (run ? '<u><i style="width:' + Math.min(100, run.progress * 100) + '%"></i></u>' : '') + '</button>';
    }).join('') + '<p class="lm-key"><span><i></i>leads to something bigger</span><span><i class="end"></i>dead end, good for money</span></p></div></div>';
}
// The loss never falls in a straight line
function lossAt(x, seed) {
  const n = Math.sin(x * 61 + seed) * .5 + Math.sin(x * 143 + seed * 2.1) * .3 + Math.sin(x * 317 + seed * .7) * .2;
  return 4.1 * Math.exp(-x * 3.1) + .62 + n * .16 * Math.exp(-x * 1.5);
}
function lossPlot(p, seed) {
  const W = 560, H = 110, N = 160, Y = v => H - 8 - v / 4.7 * (H - 14), pts = [], n = Math.floor(N * Math.min(1, p / 2));
  for (let i = 0; i <= n; i++) pts.push((i / N * W).toFixed(1) + ',' + Y(lossAt(i / N * 2, seed)).toFixed(1));
  return '<svg class="lp-plot" viewBox="0 0 ' + W + ' ' + H + '" preserveAspectRatio="none"><line x1="' + W / 2 + '" x2="' + W / 2 + '" y1="0" y2="' + H + '"/>' + (pts.length > 1 ? '<polyline points="' + pts.join(' ') + '" vector-effect="non-scaling-stroke"/>' : '') + '</svg><div class="lp-axis"><span>start</span><span>works</span><span>best it can be</span></div>';
}
const dur = t => t < 0 ? 'paused' : t < 90 ? Math.ceil(t) + ' s' : t < 5400 ? Math.ceil(t / 60) + ' min' : (t / 3600).toFixed(1) + ' h';
// How many servers work on it: never fewer than it fits on, and anything up to all that are free
function serverPick(cmd, min, most, want, free) {
  const now = want > 0 ? Math.max(min, want) : Math.max(min, most), top = Math.max(min, most), off = most < min ? ' disabled' : '';
  return '<div class="lp-sv"><input type="range" min="' + min + '" max="' + top + '" value="' + now + '" data-sv="' + cmd + '"' + off + '><label>' + num(cmd + ' #', now, 'maxlength="4" aria-label="Servers"' + off) + 'servers</label>'
    + '<button data-cmd="' + cmd + ' ' + min + '" class="' + (want > 0 && now === min ? 'on' : '') + '"' + off + '>Fewest (' + min + ')</button><button data-cmd="' + cmd + ' 0" class="' + (want === 0 ? 'on' : '') + '"' + off + '>All that are free (' + Math.max(0, most) + ')</button></div>';
}
function labPanel(s, L, sel) {
  const M = L.map, n = M[sel], p = L.plan, mine = L.models.map((m, i) => [m, i]).filter(x => x[0].node === sel), runs = L.runs.map((m, i) => [m, i]).filter(x => x[0].node === sel);
  const leads = M.filter(o => o.needs.includes(sel)).map(o => esc(o.name));
  const stat = (k, v, bad) => '<div' + (bad ? ' class="bad"' : '') + '>' + k + '<b>' + v + '</b></div>';
  let h = '<div class="lp-top" style="--k:' + (KIND[n.kind] || '#fff') + '"><h1>' + esc(n.name) + '</h1><p>' + esc(n.job) + ', ' + esc(n.label) + '</p></div><p class="lp-blurb">' + esc(n.blurb) + '</p>'
    + '<p class="lp-leads">' + (leads.length ? 'Leads to ' + leads.join(', ') + '.' : sel === M.length - 1 || n.kind === 'General' ? 'Nothing comes after this.' : 'Dead end. It earns money, but nothing builds on it.') + '</p>';
  if (n.needs.length) h += '<div class="lp-needs">' + n.needs.map(j => '<button data-node="' + j + '" class="' + (M[j].done ? 'ok' : '') + '">' + icon(M[j].done ? 'check' : 'lock', 17) + esc(M[j].name) + '<span>' + esc(M[j].job) + '</span></button>').join('') + '</div>';
  for (const [m, i] of runs) {
    const ok = m.progress >= 1, full = m.progress >= 2;
    h += '<section class="lp-run"><h2>' + esc(m.name) + '<em>' + (m.paused ? 'waiting for ' + m.min + ' free servers' : full ? 'as good as it gets' : ok ? 'works, best version in ' + dur(m.eta) : 'works in ' + dur(m.eta)) + '</em></h2>' + lossPlot(m.progress, m.name.length * 31 + m.name.charCodeAt(0) + 7)
      + '<div class="lab-stats num">' + stat(ok ? 'polished' : 'trained', Math.floor((ok ? Math.min(1, m.progress - 1) : m.progress) * 100) + '%') + stat('working on it', m.servers) + (ok ? stat('quality', m.quality + '%') : '') + '</div>'
      + serverPick('train servers ' + i, m.min, m.most, m.want, 0)
      + (ok ? '<div class="lp-rel"><button data-cmd="train release ' + i + ' closed"><b>Sell access</b><em class="num">' + money(m.ifNow) + '/s</em><span>Only paying customers get to use it. The most money, and nobody learns anything from you.</span></button>'
        + '<button data-cmd="train release ' + i + ' open"><b>Release the weights</b><em class="num">' + money(m.ifOpen) + '/s</em><span>Anyone can run it. You get known for it, so your other models earn more, and outsiders help you train faster. But it undercuts a closed model of yours of the same kind that isn\u2019t better. You can\u2019t take it back.</span></button></div>' : '')
      + (labStop === i ? '<button class="lp-stop sure" data-cmd="train cancel ' + i + '">Yes, throw it away</button>' : '<button class="lp-stop" data-labstop="' + i + '">Stop this run</button>') + '</section>';
  }
  for (const [m, i] of mine)
    h += '<section class="lp-out"><div><h2>' + esc(m.name) + '</h2><p>' + (m.open ? 'Open weights' : 'Closed') + ', quality ' + m.quality + '%' + (m.moe ? ', mixture of experts' : '') + (m.undercut ? '. <em>An open model of yours does the same job for free.</em>' : '') + '</p></div><b class="num">' + money(m.earns) + '/s</b>'
      + (m.open ? '' : labOpen === i ? '<button class="sure" data-cmd="train open ' + i + '">Yes, for good</button>' : '<button data-labopen="' + i + '">Open it up</button>') + '</section>';
  if (runs.length) return h;
  if (!n.can) return h + '<p class="lab-warn">' + (n.needs.some(j => !M[j].done) ? 'Release the models it needs first.' : 'You can\u2019t train this yet.') + '</p>';
  if (p.node !== sel) return h;
  const opt = (cmd, i, on, title, text, side, lock) => '<button class="' + (on ? 'on' : '') + '" data-cmd="train ' + cmd + ' ' + i + '"' + (lock ? ' disabled' : '') + '><b>' + esc(title) + (side ? '<em class="num">' + side + '</em>' : '') + '</b><span>' + esc(lock ? 'Needs ' + lock + ' first.' : text) + '</span></button>';
  return h + '<section class="lp-new"><h3>' + (n.done ? 'Train a better one' : 'Train it') + '</h3><div class="lab-o">' + p.datas.map((x, i) => opt('data', i, i === p.data, x.name, x.text, money(x.cost), x.lock)).join('') + '</div>'
    + (p.canMoe ? '<div class="lab-o two">' + opt('moe', 0, !p.moe, 'One big network', 'All of it works on every word.') + opt('moe', 1, p.moe, 'Mixture of experts', 'Trains in under half the time, but needs twice the servers.') + '</div>' : '')
    + '<h3>Servers</h3>' + serverPick('train want', p.servers, L.free, p.want, L.free)
    + '<div class="lab-stats num">' + stat('costs', money(p.cost), s.cash < p.cost) + stat('works in', p.eta < 0 ? '-' : dur(p.eta)) + stat('quality', p.quality + '%') + stat('earns from', money(p.pays) + '/s') + '</div>'
    + (p.why ? '<div class="lab-warn">' + esc(p.why) + '</div>' : '')
    + '<div class="lab-ctl"><input type="text" maxlength="24" spellcheck="false" autocomplete="off" aria-label="Name" data-text data-num="train name #" value="' + esc(p.name) + '" placeholder="' + esc(p.auto) + '"><button class="lab-go" data-cmd="train start"' + (p.why ? ' disabled' : '') + '>Start training</button></div></section>';
}
function lab(s) {
  const L = s.lab;
  if (!L.company) return labFound(s, L);
  if (labSel < 0 || !L.map[labSel]) labSel = L.runs.length ? L.runs[0].node : L.plan.node;
  return '<div class="lab2"><div class="lab-head">' + logo(L.theme, 54) + '<h1>' + esc(L.company) + '</h1>'
    + '<div class="lh"><b class="num">' + money(L.royalties) + '/s</b>from your models</div><div class="lh"><b class="num">' + L.free + ' of ' + L.ready + '</b>training servers free</div>'
    + (L.fame || L.help ? '<div class="lh"><b class="num">+' + L.fame + '% income, +' + L.help + '% speed</b>from your open models</div>' : '')
    + '<div class="lh-runs">' + L.runs.map(r => '<button data-node="' + r.node + '" class="' + (r.progress >= 1 ? 'ok' : '') + '">' + esc(r.name) + '<em class="num">' + (r.progress >= 1 ? 'ready' : r.paused ? 'paused' : Math.floor(r.progress * 100) + '%') + '</em></button>').join('') + '</div></div>'
    + (L.won ? '<div class="lab-won">It started with one PC in your parents\u2019 garage. Now superintelligence runs on machines you built.</div>' : '')
    + '<div class="lab-two">' + labMap(L, labSel) + '<div class="lp">' + labPanel(s, L, labSel) + '</div></div></div>';
}
function crewUp(s) {
  const person = (img, name, role, text, price, unit, act) => '<div class="cu-row"><img src="crew_' + img + '.png"><div class="who"><h3>' + esc(name) + ' <span>' + role + '</span></h3><p>' + text + '</p></div>'
    + '<div class="cost"><b class="num">' + price + '</b><span>' + unit + '</span></div><div class="act">' + act + '</div></div>';
  const no = c => c ? ' disabled' : '';
  const garage = s.stage < 1;
  const hireBtn = (cmd, cost, label) => garage ? '<button disabled>No room in a garage</button>' : '<button data-cmd="' + cmd + '"' + no(s.cash < cost) + '>' + label + '</button>';
  const priya = person('priya', 'Priya', s.techs > 0 ? s.techs + ' of 5 hired' : '',
    (s.stage === 2 ? 'Unpacks deliveries, builds the servers you ordered, racks them and cables up the racks. Brings a workbench.' : 'Builds your computers, carries them into place and cables them up. Your machines earn 15% more.'), money(s.techCost), 'one time',
    (s.techs >= 5 ? '<button disabled>Team is full</button>' : hireBtn('hire 1', s.techCost, s.techs > 0 ? 'Hire another' : 'Hire')) + (s.techs > 0 ? '<button class="ghost" data-cmd="hire -1">Let one go</button>' : ''));
  const kev = person('kev', 'Kev', s.trader ? 'On your team' : '', 'Keeps your miners on the coin that pays best, and can sell for you when a price is high.', money(s.traderCost), 'one time',
    s.trader ? '<button class="ghost" data-cmd="trader">Let Kev go</button>' : hireBtn('trader', s.traderCost, 'Hire'));
  const dale = person('dale', 'Dale', '', 'Brings more power into the building. You get ' + Math.round(s.elecAdd).toLocaleString('en-US') + ' W more to use.', money(s.elecCost), 'per job',
    (s.elecLeft === 0 ? '<button disabled>Wiring is maxed out</button>' : '<button data-cmd="electrician"' + no(s.cash < s.elecCost) + '>Book</button>'));
  const more = s.net && s.net.next;
  const nina = person('nina', 'Nina', '', netText(s.net), more ? money(s.net.cost) : '', more ? 'one time' : '',
    more ? '<button data-cmd="netplan"' + no(s.cash < s.net.cost) + '>Get ' + gbps(s.net.next) + '</button>' : '<button disabled>Fastest there is</button>');
  const C = s.cool;
  const cold = C ? '<div class="cu-row cool"><div class="cu-kw"><b class="num">' + C.temp + '°</b></div><div class="who"><h3>Hall cooling</h3><p>' + (C.load / 1000).toFixed(0) + ' kW of heat, room for ' + (C.cap / 1000).toFixed(0) + ' kW. ' + Math.min(C.on, 8) + ' of 8 cooling units are running' + (C.on > 8 ? ', and ' + (C.on - 8) + ' of 8 chillers' : '') + '. Liquid cooled racks give off almost nothing to the room.</p></div><div class="cost"><b class="num">' + (C.on < C.max ? money(C.cost) : '') + '</b><span>' + (C.on < C.max ? 'for ' + (C.add / 1000) + ' kW more' : '') + '</span></div><div class="act">' + (C.on < C.max ? '<button data-cmd="crah"' + no(s.cash < C.cost) + '>' + (C.on < 8 ? 'Switch on a unit' : 'Add a chiller') + '</button>' : '<button disabled>All of it is running</button>') + '</div></div>' : '';
  const cat = (cls, title, sub, row) => '<section class="cu-cat ' + cls + '"><header><h2>' + title + '</h2><span>' + sub + '</span></header>' + row + '</section>';
  return '<div class="cu-site"><div class="cu-head"><h1>Crew<i>Up</i></h1></div><div class="cu-list">'
    + cat('tech', 'Engineers', 'Staff who work with your hardware', priya + (s.crew && s.crew.staff.length ? '<div class="cu-now">' + (s.crew.need ? '<p>' + esc(s.crew.need) + '</p>' : '') + s.crew.staff.map((t, i) => '<div><b>' + (i + 1) + '</b>' + esc(t) + '</div>').join('') + '</div>' : '')) + cat('trade', 'Trading', 'Staff who work with your coins', kev)
    + (C ? cat('cold', 'Cooling', 'Keeps the hall under 30°', cold) : '') + cat('elec', 'Electrical', 'Call someone out for more power', dale) + cat('net', 'Internet', 'Call someone out for more bandwidth', nina) + '</div></div>';
}

function spaceFinder(s) {
  const L = [
    ["Mum and dad's garage", ['Household wiring', 'Room for a few tower PCs', 'Rent: doing the dishes']],
    ['Unit 7, Harbour Industrial', ['Loading dock', 'Open rigs with 8 graphics cards', 'Outlets along every wall']],
    ['Lumen Data Campus, Floor B3', ['White halls, no windows', 'Servers and AI cards', 'Power on every aisle']]
  ];
  return '<div class="sf-site"><div class="sf-head"><h1>Space<i>Finder</i></h1><p>Your machines and parts move with you.</p></div><div class="sf-grid">'
    + L.map((l, i) => {
      let flag = 'Coming up', btn = '<button class="go" disabled>Move into the warehouse first</button>', bar = '', cls = '';
      if (i < s.stage) { flag = 'Outgrown'; btn = '<button class="go" disabled>You outgrew this</button>'; }
      else if (i === s.stage) { flag = 'You are here'; cls = ' here'; btn = '<button class="go" disabled>' + icon('check', 24) + 'Home</button>'; }
      else if (i === s.stage + 1) {
        flag = 'Available';
        const k = Math.min(1, s.cash / s.upCost);
        bar = '<div class="bar"><i style="width:' + (k * 100) + '%"></i></div>';
        btn = '<button class="go" data-cmd="move"' + (s.cash < s.upCost ? ' disabled' : '') + '>Move in for ' + money(s.upCost) + '</button>';
      }
      return '<div class="sf-card' + cls + '"><div class="pic" style="background-image:url(room' + i + '.png);background-color:' + ['#cbbfae', '#9aa7b8', '#dde5f2'][i] + '"><div class="flag">' + flag + '</div></div><div class="body"><h3>' + l[0] + '</h3><ul>'
        + l[1].map(t => '<li>' + icon('check', 20) + t + '</li>').join('') + '</ul>' + bar + btn + '</div></div>';
    }).join('') + '</div></div>';
}

// Tab completion and command history for the terminal
let past = [], pastAt = 0;
const COINS = ['garagecoin', 'pizzatoken', 'moonrock'];
function complete(text) {
  const w = text.toLowerCase().split(/\s+/), last = w[w.length - 1], cmd = w[0];
  const names = (S.machines || []).map(m => m.handle);
  let from = [];
  if (w.length === 1) from = ['help', 'ls', 'set', 'stop', 'name', 'wallet', 'sell', 'clear'];
  else if (w.length === 2 && ['set', 'stop'].includes(cmd)) from = names.concat('all');
  else if (w.length === 2 && cmd === 'name') from = names;
  else if (w.length === 3 && cmd === 'set') from = ['hosting', 'render', 'mine', 'rent', 'inference', 'training'];
  else if (w.length === 4 && cmd === 'set' && w[2] === 'mine') from = COINS;
  const hits = from.filter(x => x.startsWith(last));
  if (!hits.length) return text;
  let same = hits[0];
  for (const h of hits) while (!h.startsWith(same)) same = same.slice(0, -1);
  w[w.length - 1] = same;
  return w.join(' ') + (hits.length === 1 ? ' ' : '');
}

function initLaptop() {
  stage.innerHTML = '<div id="laptop"><div id="screen"><div id="os"><div id="bar"></div><div id="content"></div><div id="dock"></div></div></div></div>';
  stage.addEventListener('click', e => {
    const b = e.target.closest('button, [data-cmd]');
    if (!b || b.disabled) return;
    // clicking the dock icon of the app that is already open closes it
    if (b.dataset.app) open_(b.closest('#dock') && b.dataset.app === app ? 'desk' : b.dataset.app);
    else if (b.dataset.cat) { cat = b.dataset.cat; renderLaptop(S); for (const p of document.querySelectorAll('#page, .ph-main')) p.scrollTop = 0; }
    else if (b.dataset.coin) { coinSel = +b.dataset.coin; renderLaptop(S); }
    else if (b.dataset.node) { labSel = +b.dataset.node; labStop = labOpen = -1; send('train node ' + labSel); renderLaptop(S); const q = document.querySelector('.lp'); if (q) q.scrollTop = 0; }
    else if (b.dataset.theme) { foundSel = +b.dataset.theme; foundName = ''; renderLaptop(S); }
    else if (b.dataset.found !== undefined) { const t = S.lab.themes[foundSel]; labSel = -1; send('train company ' + foundSel + ' ' + (foundName.trim() || t.company)); }
    else if (b.dataset.labopen) { labOpen = +b.dataset.labopen; renderLaptop(S); }
    else if (b.dataset.svtab) { svTab = b.dataset.svtab; renderLaptop(S); }
    else if (b.dataset.svby) { svBy = b.dataset.svby; renderLaptop(S); }
    else if (b.dataset.labstop) { labStop = +b.dataset.labstop; renderLaptop(S); }
    else if (b.dataset.setbatch) { batch = +b.dataset.setbatch; renderLaptop(S); }
    else if (b.dataset.ownbtn !== undefined) goOwn(b.parentNode.querySelector('input'));
    else if (b.dataset.sellask) { sellAsk = b.dataset.sellask; renderLaptop(S); }
    else if (b.dataset.cmd) { labOpen = -1; if (b.dataset.cmd.startsWith('train')) labStop = -1; send(b.dataset.cmd); }
  });
  // typed numbers: Enter or clicking somewhere else sends them
  const goOwn = el => { const v = readNum(el.value); if (v > 0) { send(el.dataset.own.replace('#', v)); el.value = ''; } };
  stage.addEventListener('focusin', e => { if (e.target.matches('input[type=text]')) { e.target._sent = e.target.value; e.target.select(); } });
  stage.addEventListener('keydown', e => {
    const t = e.target;
    if (!t.matches('input[type=text]') || t.id === 'cmd') return;
    if (e.key !== 'Enter') return;
    if (t.dataset.own) { goOwn(t); return; }
    if (t.dataset.num) { t._sent = t.value; commit(t); }
    t.blur();
  });
  stage.addEventListener('focusout', e => { const t = e.target; if (t.dataset.num && t.value !== t._sent) { t._sent = t.value; commit(t); } });
  stage.addEventListener('input', e => {
    const t = e.target;
    if (t.dataset.batch !== undefined) { const v = Math.round(readNum(t.value)); if (v > 0) { batch = Math.min(v, 999); renderLaptop(S); } }
    if (t.dataset.rackn !== undefined) { const v = Math.round(readNum(t.value)); if (v > 0) { rackN = Math.min(v, 128); renderLaptop(S); } }
    if (t.dataset.foundname !== undefined) { foundName = t.value; renderLaptop(S); }
    if (t.dataset.sv !== undefined) t.parentNode.querySelector('input[type=text]').value = t.value;
    if (t.dataset.kev !== undefined) {
      const near = KEV.find(v => Math.abs(v - t.value) <= 2);
      if (near) t.value = near;
      document.getElementById('kevat').textContent = t.value + '%';
    }
  });
  stage.addEventListener('change', e => { if (e.target.dataset.sv !== undefined) { send(e.target.dataset.sv + ' ' + e.target.value); e.target.blur(); } if (e.target.dataset.kev !== undefined) { send('kev above ' + e.target.value); e.target.blur(); } });
}
function open_(id) { app = id; renderLaptop(S); }
let shown = null, opens = 0, back = 0;
function renderLaptop(s) {
  if (!s) return;
  if (s.opens !== undefined && s.opens !== opens) {
    opens = s.opens;
    clearTimeout(back);
    if (app !== 'desk') { const was = app; app = 'desk'; back = setTimeout(() => { if (app === 'desk') open_(was); }, 260); }
  }
  paint(document.getElementById('bar'), '<span class="os">garageOS</span><div class="r"><span class="bank num">' + money(s.cash) + '</span></div>');
  const dockApps = [['shop', 'a-shop', 'cart', 'PartHaus'], ['coin', 'a-coin', 'chart', 'CoinBay'], ['crew', 'a-crew', 'people', 'CrewUp'], ['space', 'a-space', 'home', 'SpaceFinder'], ['lab', 'a-lab', 'spark', 'Lab'], ['term', 'a-term', 'term', 'Terminal']];
  paint(document.getElementById('dock'), dockApps.map(a => '<button class="app ' + a[1] + (app === a[0] ? ' on' : '') + '" data-app="' + a[0] + '">' + icon(a[2], 32) + '<i>' + a[3] + '</i></button>').join('')
    + '<div class="sep"></div><button class="app a-off" data-cmd="close">' + icon('power', 32) + '<i>Close laptop</i></button>');
  const c = document.getElementById('content');
  const kind = app === 'desk' ? 'desk' : app === 'term' ? 'term' : 'web';
  if (shown !== kind) {
    shown = kind; c._html = null;
    if (kind === 'web') c.innerHTML = '<div id="win"><div id="title"></div><div id="page"></div></div>';
    else if (kind === 'term') {
      c.innerHTML = '<div id="win" style="background:#000"><div class="tm"><div class="tm-title"><button data-app="desk" title="Close">×</button>Terminal</div>'
        + '<div class="tm-body" id="body"><div class="tm-log" id="log"></div><label class="tm-in">&gt;<input id="cmd" spellcheck="false" autocomplete="off"></label></div></div></div>';
      const i = document.getElementById('cmd');
      i.addEventListener('keydown', e => {
        if (e.key === 'Enter' && i.value.trim()) { send('term ' + i.value.trim()); past.push(i.value.trim()); pastAt = past.length; i.value = ''; }
        else if (e.key === 'Tab') { e.preventDefault(); e.stopPropagation(); i.value = complete(i.value); }
        else if (e.key === 'ArrowUp') { e.preventDefault(); if (pastAt > 0) i.value = past[--pastAt]; }
        else if (e.key === 'ArrowDown') { e.preventDefault(); if (pastAt < past.length) i.value = past[++pastAt] || ''; }
      });
      document.getElementById('body').addEventListener('mouseup', () => { if (!String(getSelection())) i.focus(); });
      setTimeout(() => i.focus(), 60);
    } else c.innerHTML = '';
  }
  if (kind === 'desk') paint(c, desk(s));
  else if (kind === 'term') {
    const log = document.getElementById('log');
    const lines = ['garageOS 1.0', 'Type help to see the commands.', ''].concat(s.term);
    if (paint(log, lines.map(l => '<div class="' + (l.startsWith('>') ? 'cmd' : '') + '">' + (esc(l) || '&nbsp;') + '</div>').join(''))) { const b = document.getElementById('body'); b.scrollTop = b.scrollHeight; }
  } else {
    const site = SITES.find(x => x.id === app);
    paint(document.getElementById('title'), '<div class="lights"><button data-app="desk" title="Close">×</button><button></button><button></button></div>'
      + '<span>' + icon(site.icon, 19) + site.name + '</span>');
    paint(document.getElementById('page'), ({ shop: partHaus, coin: coinBay, crew: crewUp, space: spaceFinder, lab: lab })[app](s));
  }
}

/* ------------------------------------------------------------- menus */
let view = 'home', lastMenu = 0;
function initMenu() {
  stage.innerHTML = '<div id="dip"></div><div id="menu"></div>';
  stage.addEventListener('click', e => {
    const b = e.target.closest('button');
    if (!b) return;

    if (b.dataset.view) { view = b.dataset.view; renderMenu(S); }
    else if (b.dataset.cmd) { view = 'home'; send(b.dataset.cmd); }
  });
  stage.addEventListener('input', e => {
    if ('hints' in e.target.dataset) { send('menu hints ' + (e.target.checked ? 1 : 0)); return; }
    const k = e.target.dataset.set;
    if (!k) return;
    document.getElementById('v-' + k).textContent = e.target.value;
    e.target.style.setProperty('--v', (e.target.value - e.target.min) / (e.target.max - e.target.min));
    send('menu ' + k + ' ' + e.target.value);
  });
}
function renderMenu(s) {
  if (!s) return;
  if (s.menu !== lastMenu) { lastMenu = s.menu; view = 'home'; }
  const m = document.getElementById('menu'), main = s.menu === 1;
  m.className = main ? 'main' : 'pause';
  document.getElementById('dip').style.opacity = main ? s.dip : 0;
  if (view === 'settings') {
    // drawn once, so the sliders are not replaced while they are being dragged
    if (m.querySelector('.set')) return;
    const row = (k, name, min, v) => '<label class="set"><span>' + name + '<b class="num" id="v-' + k + '">' + v + '</b></span><input type="range" min="' + min + '" max="100" value="' + v + '" data-set="' + k + '" style="--v:' + (v - min) / (100 - min) + '"></label>';
    m._html = null;
    m.innerHTML = '<div class="box"><h2>Settings</h2>' + row('volume', 'Volume', 0, s.volume) + row('sens', 'Mouse sensitivity', 5, s.sens) + '<label class="set check"><span>Show hints</span><input type="checkbox" data-hints' + (s.hints ? ' checked' : '') + '></label>' + '<button data-view="home">Back</button></div>';
    return;
  }
  if (view === 'new') {
    paint(m, '<div class="box"><h2>Start over?</h2><p>You will be back in the garage with $600. Your current game is kept as a backup file, but it will no longer load by itself.</p><button class="danger" data-cmd="menu new">Start a new game</button><button data-view="home">Keep my game</button></div>');
    return;
  }
  paint(m, '<div class="box">' + (main
      ? '<div class="logo"><b>HYPERSCALER</b><span>HYPER<i>SCALER</i></span></div>'
        + (s.started ? '<div class="save"><span>' + esc(s.place) + '</span><b class="num">' + money(s.cash) + '</b></div>' : '')
        + '<button class="go" data-cmd="menu resume">' + (s.started ? 'Continue' : 'Play') + '</button>' + (s.started ? '<button data-view="new">New game</button>' : '')
      : '<h2>Paused</h2><button class="go" data-cmd="menu resume">Resume</button><button data-cmd="menu main">Main menu</button>')
    + '<button data-view="settings">Settings</button><button data-cmd="menu quit">Save and quit</button></div>');
}

/* ------------------------------------------------------------- boot */
({ hud: initHud, tray: initTray, laptop: initLaptop, menu: initMenu })[MODE]();
const render = { hud: renderHud, tray: renderTray, laptop: renderLaptop, menu: renderMenu }[MODE];
window.G = s => { S = s; render(s); };
if (MODE !== 'hud') document.addEventListener('keydown', e => {
  const typing = e.target.tagName === 'INPUT';
  if (MODE === 'menu') {
    if (e.key !== 'Escape') return;
    e.preventDefault();
    if (view !== 'home') { view = 'home'; renderMenu(S); }
    else if (S && S.menu === 2) send('menu resume');
    return;
  }
  if (e.key === 'Escape') { e.preventDefault(); send(MODE === 'tray' ? 'back' : 'close'); }
  else if (e.key === 'Tab') { e.preventDefault(); send(MODE === 'tray' ? 'back' : 'close'); }
  else if (MODE === 'laptop' && !typing && (e.key === 'e' || e.key === 'E')) send('close');
});

// Opened in a normal browser: fill with sample data so the design can be checked.
if (location.protocol.startsWith('http') || location.search.includes('mock')) {
  let walk = 140, seed = 7; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
  const hist = Array.from({ length: 120 }, () => walk *= 1 + (rnd() - .485) * (rnd() < .1 ? .16 : .06));
  const P_ = (id, c, name, price, st, badge, line) => ({ id, cat: c, name, price, stage: st, badge, line });
  const job = (ok, r, why) => ({ ok, rate: r, why });
  window.G({
    cash: 2480, income: 14.62, cost: 0.31, place: 'Garage', stage: 0, watts: 812, cap: 5000, tripped: false, wallet: 743, autoMine: true, trader: true, coinList: [
      { name: 'GarageCoin', sym: 'GRG', blurb: 'The original.', price: 176.4, held: 4.213, pays: 176, vs: 22, mining: true, hist },
      { name: 'PizzaToken', sym: 'PZA', blurb: 'Boring and steady.', price: 11.2, held: 0, pays: 93, vs: -6, hist: hist.map(v => v / 12) },
      { name: 'MoonRock', sym: 'MOON', blurb: 'Completely unhinged.', price: 910, held: .2, pays: 142, vs: 3, hist: hist.map(v => v * 6) }],
    kevAt: 25, autoSell: true, news: 'Major pizza chain now accepts GarageCoin.', pending: 2, techs: 1, techCost: 15000, traderCost: 10000, hints: true, net: { mbps: 1000, need: 640, next: 2500, cost: 900 }, trader: false, elecCost: 400, elecAdd: 500, upCost: 3500,
    parts: [P_('mb_a320', 'Motherboard', 'Small mATX motherboard', 55, 0, 'Takes 1 graphics card', '2 sticks of RAM, any desktop processor'),
      P_('mb_b450', 'Motherboard', 'Standard ATX motherboard', 85, 0, 'Takes 2 graphics cards', '4 sticks of RAM, any desktop processor'),
      P_('mb_mining', 'Motherboard', 'Open rig motherboard', 240, 1, 'Takes 8 graphics cards', '2 sticks of RAM, any desktop processor'),
      P_('mb_server', 'Motherboard', 'Server motherboard', 900, 2, 'Takes 8 graphics cards', '8 sticks of server RAM, server processors')],
    machines: [{ handle: 'pc1', name: 'PC 01', summary: 'Ryzen 5 5600 + RTX 3060', income: 9.61, watts: 274, status: 'running', job: 2,
      jobs: [job(1, 2.1), job(1, 3.9), job(1, 9.6), job(0, 0, 'Warehouse'), job(0, 0, 'Datacenter'), job(0, 0, 'Datacenter')] },
      { handle: 'pc2', name: 'PC 02', summary: 'Athlon 3000G', income: 0, watts: 0, status: 'no power', job: -1,
      jobs: [job(1, 0.6), job(0, 0, 'Needs a GPU'), job(0, 0, 'Needs a GPU'), job(0, 0, 'Warehouse'), job(0, 0, 'Datacenter'), job(0, 0, 'Datacenter')] }],
    term: ['> ls', '  MACHINE      JOB                  EARNS       STATUS           BEST', '  pc1          mine garagecoin      $9.61/s     running          already on it', '  pc2          idle                 $0.00/s     no power         hosting +$0.60/s', '  beast        hosting              $3.10/s     running          render +$14.20/s', '> set beast render', '  beast: render, about +$14.20/s at 410W'],
    ...(location.search.includes('dc') ? { stage: 2, cash: 48200000, place: 'Datacenter', trader: true, techs: 5,
      cart: [{ id: 'rack_42', name: '42U rack', count: 8, price: 2500 }, { id: 'net_switch_100', name: '100G switch', count: 8, price: 9000 }], cartTotal: 92000,
      kevTotal: 184000, cool: { on: 9, max: 16, cost: 400000, add: 200000, load: 412000, cap: 1040000, temp: 24 }, truck: [{ id: 'cable_net_10', name: 'Network cable (10 m)', count: 264, price: 12 }, { id: 'rack_liquid', name: 'Liquid cooling kit', count: 5, price: 60000 }],
      design: { name: 'Big one', gpu: 'nv_h100', ram: 'ram_ddr5_64', gpus: 8, rams: 8, psus: 2, fits: 8, watts: 6400, vram: 80, ai: 9000, price: 250300, err: '', rate: 412, job: 'Train AI models',
        cpu: 'cpu_epyc', cooler: 'cool_sp5', drive: 'sto_6', psu: 'psu_srv', board: 'mb_server', chassis: 'case_node', switch: 'net_switch_ib', liquid: true, perRack: 8, drives: 1, psuPick: 0, ramGb: 512, diskGb: 8000, spaces: 74, rackParts: 2165120, rackBuilt: 2225190, rackWatts: 51200, rackNeeds: 1600, liquidPrice: 60000, liquidOwn: 5,
        choices: [['gpu', 'nv_l40s', 'L40S', 8000, 48, 350], ['gpu', 'amd_mi300x', 'MI300X', 15000, 192, 750], ['gpu', 'nv_h100', 'H100', 30000, 80, 700], ['gpu', 'nv_h200', 'H200', 38000, 141, 700], ['gpu', 'nv_b200', 'B200', 52000, 192, 1000], ['gpu', 'nv_b300', 'B300', 66000, 288, 1400], ['gpu', 'nv_rubin', 'Rubin', 98000, 288, 1800], ['cpu', 'cpu_epyc_s', 'EPYC 9354', 1700, 0, 280], ['cpu', 'cpu_epyc', 'EPYC 9554', 3200, 0, 300], ['cpu', 'cpu_epyc_l', 'EPYC 9754', 7900, 0, 360], ['cooler', 'cool_sp5', 'Server heatsink', 180, 0, 320], ['cooler', 'cool_sp5_l', 'High-airflow server heatsink', 420, 0, 650], ['ram', 'ram_ddr5_32', '32 GB server RAM', 130, 32, 5], ['ram', 'ram_ddr5_64', '64 GB server RAM', 290, 64, 5], ['drive', 'sto_7', '4TB server SSD', 380, 4000, 5], ['drive', 'sto_6', '8TB server SSD', 700, 8000, 5], ['drive', 'sto_8', '30TB server SSD', 3200, 30000, 5], ['psu', 'psu_srv', 'Server power supply', 900, 0, 5500], ['chassis', 'case_node', 'Server chassis', 1200, 8, 0], ['board', 'mb_server', 'Server motherboard', 900, 8, 0]].map(c => ({ cat: c[0], id: c[1], name: c[2], price: c[3], gb: c[4], watts: c[5], score: 95 })),
        switches: [['net_switch', 'Rack network switch', 1800, 400], ['net_switch_100', 'Fast rack switch', 14000, 800], ['net_switch_ib', 'InfiniBand rack switch', 55000, 3200]].map(c => ({ id: c[0], name: c[1], price: c[2], gbps: c[3] })),
        groups: [{ key: 'a', plan: 'Big one', holds: '8 x H100', racks: 12, servers: 8, planCount: 8, switch: 'net_switch_ib', switchBack: 40000, liquid: true, slow: false, watts: 620000 }, { key: 'b', plan: '', holds: '4 x L40S', racks: 3, servers: 5, planCount: 8, switch: 'net_switch', switchBack: 1200, liquid: false, slow: true, watts: 30000 }],
        saved: [{ name: 'Big one', text: '8 x H100', price: 250300 }, { name: 'Cheap', text: '4 x L40S', price: 41000 }] },
      crew: { coming: 4, boxes: 6, building: 3, waiting: 1, slots: 20, running: 40, need: 'Two racks have no fiber cable, and there is none on the shelves.', missing: [{ name: 'Fiber optic cable (3 m)', count: 2, price: 60 }], staff: ['Building a server', 'Fetching a server from the docks', 'Cabling up a rack', 'Building a server', 'Racking SRV 12'] },
      lab: location.search.includes('found') ? { company: '', themes: [{"id": "norse", "company": "Nordheim", "text": "Norse gods and creatures", "names": [{"name": "Ratatosk", "key": "t1", "job": "Small language model"}, {"name": "Freya", "key": "t2", "job": "Language model"}, {"name": "Tyr", "key": "t3", "job": "Large language model"}, {"name": "Thor", "key": "t4", "job": "Frontier language model"}, {"name": "Odin", "key": "t5", "job": "Giant language model"}, {"name": "Sif", "key": "i1", "job": "Image model"}, {"name": "Idun", "key": "i2", "job": "Large image model"}, {"name": "Bifrost", "key": "v1", "job": "Video model"}, {"name": "Midgard", "key": "w1", "job": "World model"}, {"name": "Bragi", "key": "a1", "job": "Speech model"}, {"name": "Gjallarhorn", "key": "a2", "job": "Audio model"}, {"name": "Huginn", "key": "r1", "job": "Reasoning model"}, {"name": "Mimir", "key": "r2", "job": "Deep reasoning model"}, {"name": "Brokk", "key": "c1", "job": "Code model"}, {"name": "Valkyrie", "key": "g1", "job": "Agent"}, {"name": "Yggdrasil", "key": "o1", "job": "Multimodal model"}, {"name": "Allfather", "key": "agi", "job": "General intelligence"}, {"name": "Ragnarok", "key": "asi", "job": "Superintelligence"}, {"name": "Nisse", "key": "phone", "job": "Phone model"}, {"name": "Hermod", "key": "trans", "job": "Translation model"}, {"name": "Skald", "key": "music", "job": "Music model"}, {"name": "Eir", "key": "med", "job": "Medicine model"}, {"name": "Njord", "key": "wx", "job": "Weather model"}, {"name": "Sleipnir", "key": "robot", "job": "Robot model"}]}, {"id": "greek", "company": "Olympus Works", "text": "Greek gods and heroes", "names": [{"name": "Pan", "key": "t1", "job": "Small language model"}, {"name": "Artemis", "key": "t2", "job": "Language model"}, {"name": "Hera", "key": "t3", "job": "Large language model"}, {"name": "Apollo", "key": "t4", "job": "Frontier language model"}, {"name": "Zeus", "key": "t5", "job": "Giant language model"}, {"name": "Narcissus", "key": "i1", "job": "Image model"}, {"name": "Iris", "key": "i2", "job": "Large image model"}, {"name": "Helios", "key": "v1", "job": "Video model"}, {"name": "Gaia", "key": "w1", "job": "World model"}, {"name": "Echo", "key": "a1", "job": "Speech model"}, {"name": "Siren", "key": "a2", "job": "Audio model"}, {"name": "Metis", "key": "r1", "job": "Reasoning model"}, {"name": "Athena", "key": "r2", "job": "Deep reasoning model"}, {"name": "Hephaestus", "key": "c1", "job": "Code model"}, {"name": "Heracles", "key": "g1", "job": "Agent"}, {"name": "Pantheon", "key": "o1", "job": "Multimodal model"}, {"name": "Prometheus", "key": "agi", "job": "General intelligence"}, {"name": "Chaos", "key": "asi", "job": "Superintelligence"}, {"name": "Eros", "key": "phone", "job": "Phone model"}, {"name": "Hermes", "key": "trans", "job": "Translation model"}, {"name": "Orpheus", "key": "music", "job": "Music model"}, {"name": "Asclepius", "key": "med", "job": "Medicine model"}, {"name": "Aeolus", "key": "wx", "job": "Weather model"}, {"name": "Talos", "key": "robot", "job": "Robot model"}]}, {"id": "liberty", "company": "Liberty Intelligence", "text": "American presidents", "names": [{"name": "Coolidge", "key": "t1", "job": "Small language model"}, {"name": "Kennedy", "key": "t2", "job": "Language model"}, {"name": "Roosevelt", "key": "t3", "job": "Large language model"}, {"name": "Lincoln", "key": "t4", "job": "Frontier language model"}, {"name": "Washington", "key": "t5", "job": "Giant language model"}, {"name": "Arthur", "key": "i1", "job": "Image model"}, {"name": "Grant", "key": "i2", "job": "Large image model"}, {"name": "Reagan", "key": "v1", "job": "Video model"}, {"name": "Jefferson", "key": "w1", "job": "World model"}, {"name": "Harding", "key": "a1", "job": "Speech model"}, {"name": "Truman", "key": "a2", "job": "Audio model"}, {"name": "Wilson", "key": "r1", "job": "Reasoning model"}, {"name": "Adams", "key": "r2", "job": "Deep reasoning model"}, {"name": "Garfield", "key": "c1", "job": "Code model"}, {"name": "Eisenhower", "key": "g1", "job": "Agent"}, {"name": "Rushmore", "key": "o1", "job": "Multimodal model"}, {"name": "Commander in Chief", "key": "agi", "job": "General intelligence"}, {"name": "Founding Father", "key": "asi", "job": "Superintelligence"}, {"name": "Madison", "key": "phone", "job": "Phone model"}, {"name": "Van Buren", "key": "trans", "job": "Translation model"}, {"name": "Clinton", "key": "music", "job": "Music model"}, {"name": "Cleveland", "key": "med", "job": "Medicine model"}, {"name": "Harrison", "key": "wx", "job": "Weather model"}, {"name": "Ford", "key": "robot", "job": "Robot model"}]}, {"id": "space", "company": "Outer Orbit", "text": "Planets, stars and spacecraft", "names": [{"name": "Pluto", "key": "t1", "job": "Small language model"}, {"name": "Mercury", "key": "t2", "job": "Language model"}, {"name": "Mars", "key": "t3", "job": "Large language model"}, {"name": "Saturn", "key": "t4", "job": "Frontier language model"}, {"name": "Jupiter", "key": "t5", "job": "Giant language model"}, {"name": "Comet", "key": "i1", "job": "Image model"}, {"name": "Nebula", "key": "i2", "job": "Large image model"}, {"name": "Eclipse", "key": "v1", "job": "Video model"}, {"name": "Terra", "key": "w1", "job": "World model"}, {"name": "Pulsar", "key": "a1", "job": "Speech model"}, {"name": "Quasar", "key": "a2", "job": "Audio model"}, {"name": "Kepler", "key": "r1", "job": "Reasoning model"}, {"name": "Hubble", "key": "r2", "job": "Deep reasoning model"}, {"name": "Sputnik", "key": "c1", "job": "Code model"}, {"name": "Voyager", "key": "g1", "job": "Agent"}, {"name": "Milky Way", "key": "o1", "job": "Multimodal model"}, {"name": "Supernova", "key": "agi", "job": "General intelligence"}, {"name": "Singularity", "key": "asi", "job": "Superintelligence"}, {"name": "Phobos", "key": "phone", "job": "Phone model"}, {"name": "Satellite", "key": "trans", "job": "Translation model"}, {"name": "Lyra", "key": "music", "job": "Music model"}, {"name": "Helix", "key": "med", "job": "Medicine model"}, {"name": "Solar Wind", "key": "wx", "job": "Weather model"}, {"name": "Rover", "key": "robot", "job": "Robot model"}]}, {"id": "ocean", "company": "Deep Current", "text": "Sea animals, shrimp to kraken", "names": [{"name": "Shrimp", "key": "t1", "job": "Small language model"}, {"name": "Herring", "key": "t2", "job": "Language model"}, {"name": "Tuna", "key": "t3", "job": "Large language model"}, {"name": "Orca", "key": "t4", "job": "Frontier language model"}, {"name": "Blue Whale", "key": "t5", "job": "Giant language model"}, {"name": "Clownfish", "key": "i1", "job": "Image model"}, {"name": "Cuttlefish", "key": "i2", "job": "Large image model"}, {"name": "Lionfish", "key": "v1", "job": "Video model"}, {"name": "Atlantis", "key": "w1", "job": "World model"}, {"name": "Seal", "key": "a1", "job": "Speech model"}, {"name": "Dolphin", "key": "a2", "job": "Audio model"}, {"name": "Octopus", "key": "r1", "job": "Reasoning model"}, {"name": "Sea Turtle", "key": "r2", "job": "Deep reasoning model"}, {"name": "Hermit Crab", "key": "c1", "job": "Code model"}, {"name": "Barracuda", "key": "g1", "job": "Agent"}, {"name": "Great Reef", "key": "o1", "job": "Multimodal model"}, {"name": "Leviathan", "key": "agi", "job": "General intelligence"}, {"name": "Kraken", "key": "asi", "job": "Superintelligence"}, {"name": "Krill", "key": "phone", "job": "Phone model"}, {"name": "Parrotfish", "key": "trans", "job": "Translation model"}, {"name": "Humpback", "key": "music", "job": "Music model"}, {"name": "Starfish", "key": "med", "job": "Medicine model"}, {"name": "Nautilus", "key": "wx", "job": "Weather model"}, {"name": "Lobster", "key": "robot", "job": "Robot model"}]}, {"id": "coffee", "company": "Third Wave", "text": "The coffee menu", "names": [{"name": "Ristretto", "key": "t1", "job": "Small language model"}, {"name": "Espresso", "key": "t2", "job": "Language model"}, {"name": "Cortado", "key": "t3", "job": "Large language model"}, {"name": "Cappuccino", "key": "t4", "job": "Frontier language model"}, {"name": "Quad Shot", "key": "t5", "job": "Giant language model"}, {"name": "Latte", "key": "i1", "job": "Image model"}, {"name": "Latte Art", "key": "i2", "job": "Large image model"}, {"name": "Frappe", "key": "v1", "job": "Video model"}, {"name": "Plantation", "key": "w1", "job": "World model"}, {"name": "Drip", "key": "a1", "job": "Speech model"}, {"name": "Percolator", "key": "a2", "job": "Audio model"}, {"name": "Double Shot", "key": "r1", "job": "Reasoning model"}, {"name": "Cold Brew", "key": "r2", "job": "Deep reasoning model"}, {"name": "Grinder", "key": "c1", "job": "Code model"}, {"name": "Barista", "key": "g1", "job": "Agent"}, {"name": "House Blend", "key": "o1", "job": "Multimodal model"}, {"name": "Black Gold", "key": "agi", "job": "General intelligence"}, {"name": "Infinite Refill", "key": "asi", "job": "Superintelligence"}, {"name": "Instant", "key": "phone", "job": "Phone model"}, {"name": "Flat White", "key": "trans", "job": "Translation model"}, {"name": "Steam Whistle", "key": "music", "job": "Music model"}, {"name": "Decaf", "key": "med", "job": "Medicine model"}, {"name": "Iced Coffee", "key": "wx", "job": "Weather model"}, {"name": "Moka", "key": "robot", "job": "Robot model"}]}, {"id": "dino", "company": "Cretaceous Labs", "text": "Dinosaurs, small to enormous", "names": [{"name": "Compy", "key": "t1", "job": "Small language model"}, {"name": "Raptor", "key": "t2", "job": "Language model"}, {"name": "Stegosaurus", "key": "t3", "job": "Large language model"}, {"name": "T. rex", "key": "t4", "job": "Frontier language model"}, {"name": "Argentinosaurus", "key": "t5", "job": "Giant language model"}, {"name": "Dilophosaurus", "key": "i1", "job": "Image model"}, {"name": "Carnotaurus", "key": "i2", "job": "Large image model"}, {"name": "Spinosaurus", "key": "v1", "job": "Video model"}, {"name": "Pangaea", "key": "w1", "job": "World model"}, {"name": "Parasaur", "key": "a1", "job": "Speech model"}, {"name": "Corythosaurus", "key": "a2", "job": "Audio model"}, {"name": "Troodon", "key": "r1", "job": "Reasoning model"}, {"name": "Deinonychus", "key": "r2", "job": "Deep reasoning model"}, {"name": "Ankylosaurus", "key": "c1", "job": "Code model"}, {"name": "Utahraptor", "key": "g1", "job": "Agent"}, {"name": "Cretaceous", "key": "o1", "job": "Multimodal model"}, {"name": "Apex", "key": "agi", "job": "General intelligence"}, {"name": "Asteroid", "key": "asi", "job": "Superintelligence"}, {"name": "Hatchling", "key": "phone", "job": "Phone model"}, {"name": "Archaeopteryx", "key": "trans", "job": "Translation model"}, {"name": "Hadrosaur", "key": "music", "job": "Music model"}, {"name": "Amber", "key": "med", "job": "Medicine model"}, {"name": "Pterodactyl", "key": "wx", "job": "Weather model"}, {"name": "Triceratops", "key": "robot", "job": "Robot model"}]}, {"id": "camelot", "company": "Round Table Labs", "text": "King Arthur and his court", "names": [{"name": "Page", "key": "t1", "job": "Small language model"}, {"name": "Squire", "key": "t2", "job": "Language model"}, {"name": "Knight", "key": "t3", "job": "Large language model"}, {"name": "Lancelot", "key": "t4", "job": "Frontier language model"}, {"name": "Arthur", "key": "t5", "job": "Giant language model"}, {"name": "Tapestry", "key": "i1", "job": "Image model"}, {"name": "Guinevere", "key": "i2", "job": "Large image model"}, {"name": "Joust", "key": "v1", "job": "Video model"}, {"name": "Avalon", "key": "w1", "job": "World model"}, {"name": "Herald", "key": "a1", "job": "Speech model"}, {"name": "Bell Tower", "key": "a2", "job": "Audio model"}, {"name": "Nimue", "key": "r1", "job": "Reasoning model"}, {"name": "Merlin", "key": "r2", "job": "Deep reasoning model"}, {"name": "Blacksmith", "key": "c1", "job": "Code model"}, {"name": "Galahad", "key": "g1", "job": "Agent"}, {"name": "Camelot", "key": "o1", "job": "Multimodal model"}, {"name": "Excalibur", "key": "agi", "job": "General intelligence"}, {"name": "Holy Grail", "key": "asi", "job": "Superintelligence"}, {"name": "Jester", "key": "phone", "job": "Phone model"}, {"name": "Envoy", "key": "trans", "job": "Translation model"}, {"name": "Minstrel", "key": "music", "job": "Music model"}, {"name": "Elaine", "key": "med", "job": "Medicine model"}, {"name": "Dragon", "key": "wx", "job": "Weather model"}, {"name": "Green Knight", "key": "robot", "job": "Robot model"}]}] } : {"won": false, "royalties": 41200, "fame": 7, "help": 10, "ready": 96, "free": 42, "maxRuns": 4, "company": "Nordheim", "theme": "norse", "map": [{"name": "Ratatosk", "job": "Small language model", "label": "7 billion parameters", "blurb": "Reads, writes and chats, and gets things wrong a lot. Everything else starts here.", "kind": "Language", "x": 3, "y": 0, "end": false, "done": true, "can": true, "servers": 1, "needs": []}, {"name": "Freya", "job": "Language model", "label": "70 billion parameters", "blurb": "Good enough to pay for. Opens up most of the map.", "kind": "Language", "x": 3, "y": 1, "end": false, "done": true, "can": true, "servers": 8, "needs": [0]}, {"name": "Tyr", "job": "Large language model", "label": "400 billion parameters", "blurb": "As good as the big companies had a couple of years ago.", "kind": "Language", "x": 3, "y": 2, "end": false, "done": false, "can": true, "servers": 16, "needs": [1]}, {"name": "Thor", "job": "Frontier language model", "label": "2 trillion parameters", "blurb": "Among the best in the world at what it does.", "kind": "Language", "x": 3, "y": 3, "end": false, "done": false, "can": false, "servers": 32, "needs": [2]}, {"name": "Odin", "job": "Giant language model", "label": "10 trillion parameters", "blurb": "As much of everything ever written as it can hold.", "kind": "Language", "x": 3, "y": 4, "end": false, "done": false, "can": false, "servers": 96, "needs": [3]}, {"name": "Sif", "job": "Image model", "label": "3 billion parameters", "blurb": "Draws what you ask for, by cleaning up noise a little at a time.", "kind": "Images", "x": 5, "y": 1, "end": false, "done": true, "can": true, "servers": 2, "needs": [0]}, {"name": "Idun", "job": "Large image model", "label": "12 billion parameters", "blurb": "Gets hands right. Understands long descriptions, because a good language model reads them for it.", "kind": "Images", "x": 5, "y": 2, "end": false, "done": false, "can": true, "servers": 12, "needs": [5, 1]}, {"name": "Bifrost", "job": "Video model", "label": "30 billion parameters", "blurb": "An image model that has learned to move. Every second is dozens of pictures that have to agree with each other.", "kind": "Video", "x": 5, "y": 3, "end": false, "done": false, "can": false, "servers": 24, "needs": [6]}, {"name": "Midgard", "job": "World model", "label": "100 billion parameters", "blurb": "Doesn't just film a world, it knows what happens in it when you push something.", "kind": "Video", "x": 7, "y": 4, "end": false, "done": false, "can": false, "servers": 64, "needs": [7]}, {"name": "Bragi", "job": "Speech model", "label": "2 billion parameters", "blurb": "Listens and talks, in any voice.", "kind": "Audio", "x": 6, "y": 1, "end": false, "done": true, "can": true, "servers": 2, "needs": [0]}, {"name": "Gjallarhorn", "job": "Audio model", "label": "13 billion parameters", "blurb": "Hears everything, not only words: engines, laughter, a window breaking next door.", "kind": "Audio", "x": 6, "y": 2, "end": false, "done": false, "can": true, "servers": 8, "needs": [9, 1]}, {"name": "Huginn", "job": "Reasoning model", "label": "built on 70B", "blurb": "Thinks before it answers. A finished language model that practises on problems until it gets them right.", "kind": "Reasoning", "x": 2, "y": 2, "end": false, "done": false, "can": true, "servers": 12, "needs": [1]}, {"name": "Mimir", "job": "Deep reasoning model", "label": "built on 2T", "blurb": "Can think about one problem for days, and proves things nobody has proved before.", "kind": "Reasoning", "x": 2, "y": 4, "end": false, "done": false, "can": false, "servers": 32, "needs": [11, 3]}, {"name": "Brokk", "job": "Code model", "label": "built on 70B", "blurb": "Writes software and tests it. An agent needs that before it can use a computer on its own.", "kind": "Reasoning", "x": 1, "y": 2, "end": false, "done": false, "can": true, "servers": 10, "needs": [1]}, {"name": "Valkyrie", "job": "Agent", "label": "built on 400B", "blurb": "Give it a job and it does it: plans, clicks, writes code, and comes back when it is done.", "kind": "Agents", "x": 1, "y": 3, "end": false, "done": false, "can": false, "servers": 48, "needs": [11, 13, 2]}, {"name": "Yggdrasil", "job": "Multimodal model", "label": "one model for everything", "blurb": "Text, pictures, video and sound in one head. It has to be taught by a good model of each.", "kind": "Multimodal", "x": 5, "y": 5, "end": false, "done": false, "can": false, "servers": 96, "needs": [3, 6, 7, 10]}, {"name": "Allfather", "job": "General intelligence", "label": "AGI", "blurb": "Does anything a person can do at a desk, as well as the best of them. Built from all your best work.", "kind": "General", "x": 3, "y": 6, "end": false, "done": false, "can": false, "servers": 200, "needs": [4, 12, 14, 15, 8]}, {"name": "Ragnarok", "job": "Superintelligence", "label": "the last model", "blurb": "Your general intelligence designs its own successor. Nobody knows what happens next.", "kind": "General", "x": 3, "y": 7, "end": false, "done": false, "can": false, "servers": 500, "needs": [16]}, {"name": "Nisse", "job": "Phone model", "label": "1 billion parameters", "blurb": "Small enough to run on a phone without internet. Useful, and as far as small goes.", "kind": "Special", "x": 2, "y": 1, "end": true, "done": true, "can": true, "servers": 1, "needs": [0]}, {"name": "Hermod", "job": "Translation model", "label": "8 billion parameters", "blurb": "Every language to every other language, including the ones with 400 speakers.", "kind": "Special", "x": 4, "y": 1, "end": true, "done": false, "can": true, "servers": 4, "needs": [0]}, {"name": "Skald", "job": "Music model", "label": "4 billion parameters", "blurb": "Full songs with singing. The record labels would like a word.", "kind": "Special", "x": 7, "y": 2, "end": true, "done": false, "can": true, "servers": 6, "needs": [9]}, {"name": "Eir", "job": "Medicine model", "label": "folds proteins", "blurb": "Finds new medicine by working out the shape of molecules. Hospitals pay well, and nothing else builds on it.", "kind": "Special", "x": 0, "y": 2, "end": true, "done": false, "can": true, "servers": 16, "needs": [1]}, {"name": "Njord", "job": "Weather model", "label": "forecasts ten days", "blurb": "Reads the weather like a picture. Better than the old supercomputers and a thousand times cheaper.", "kind": "Special", "x": 4, "y": 2, "end": true, "done": false, "can": true, "servers": 8, "needs": [5]}, {"name": "Sleipnir", "job": "Robot model", "label": "runs arms, legs and cars", "blurb": "Has practised a million times inside your world model, and now it can fold laundry.", "kind": "Special", "x": 6, "y": 5, "end": true, "done": false, "can": false, "servers": 48, "needs": [8]}], "models": [{"name": "Ratatosk", "node": 0, "job": "Small language model", "size": "7 billion parameters", "data": "Web crawl", "moe": false, "quality": 118, "open": true, "undercut": false, "earns": 700}, {"name": "Freya", "node": 1, "job": "Language model", "size": "70 billion parameters", "data": "Web crawl", "moe": false, "quality": 118, "open": false, "undercut": false, "earns": 29500}, {"name": "Sif", "node": 5, "job": "Image model", "size": "3 billion parameters", "data": "Web crawl", "moe": false, "quality": 118, "open": false, "undercut": false, "earns": 9100}, {"name": "Bragi", "node": 9, "job": "Speech model", "size": "2 billion parameters", "data": "Web crawl", "moe": false, "quality": 118, "open": false, "undercut": false, "earns": 7900}], "runs": [{"name": "Tyr", "node": 2, "job": "", "size": "", "data": "", "moe": false, "progress": 0.62, "servers": 40, "min": 16, "most": 82, "want": 40, "paused": false, "quality": 100, "ifNow": 90000, "ifOpen": 22000, "eta": 212}, {"name": "Huginn", "node": 11, "job": "", "size": "", "data": "", "moe": false, "progress": 1.3, "servers": 14, "min": 12, "most": 56, "want": 14, "paused": false, "quality": 109, "ifNow": 49000, "ifOpen": 12200, "eta": 340}], "plan": {"node": 6, "data": 1, "datas": [{"name": "Pictures off the web", "text": "With whatever text was next to them, which is often wrong.", "cost": 2400000, "lock": ""}, {"name": "A licensed photo library", "text": "Good pictures with proper descriptions.", "cost": 6000000, "lock": ""}, {"name": "Web pictures, described again", "text": "Your language model writes a new description for every picture. It follows instructions much better.", "cost": 3000000, "lock": ""}], "canMoe": false, "moe": false, "name": "", "auto": "Idun", "cost": 6000000, "servers": 12, "want": 21, "pays": 64000, "quality": 100, "why": "", "eta": 380}} } : {}),
    goalStep: 4, goalTitle: 'Plug it in', goal: 'Hold a power cable, press E on the PC, walk it over to an outlet and press E again.',
    prompt: '[E] Put it down     [Scroll] Rotate     [G] Drop', prompt2: '750W power supply', held: '750W power supply', help: false,
    toasts: [{ id: 1, text: 'Ordered RTX 3060 ($329). It will be delivered to the garage door.', alpha: 1 }, { id: 2, text: 'PC 01 plugged into outlet 2.', alpha: 1 }],
    build: location.search.includes('build') ? { fitting: true, progress: 60, text: 'Thermal paste, then the cooler on top', ok: false, flash: 'CLICK' } : null,
    tray: { fitting: false, hasParts: true, parts: [
      { key: 1, id: 'cpu_r5_5600', name: 'Ryzen 5 5600', cat: 'Processor', current: true },
      { key: 2, id: 'cool_212', name: 'Tower cooler', cat: 'Cooler', why: 'Install the CPU first' },
      { key: 3, id: 'nv_rtx3060', name: 'RTX 3060', cat: 'Graphics card', boxed: true },
      { key: 4, id: 'psu_750', name: '750W power supply', cat: 'Power supply' }] }
  });
  const qs = new URLSearchParams(location.search), q = qs.get('app');
  if (qs.get('cat')) cat = qs.get('cat');
  if (qs.get('lab')) labSel = +qs.get('lab');
  if (qs.get('sv')) svTab = qs.get('sv');
  if (qs.has('clean')) document.body.classList.add('clean');
  if (q) open_(q);
}
