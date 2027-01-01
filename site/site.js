{
const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
const $ = s => document.querySelector(s), svgNS = 'http://www.w3.org/2000/svg';

// One player for the whole page. Switching clips keeps the place in the riff, so you compare the same notes.
const audio = new Audio(); audio.loop = true; audio.preload = 'none';
let owner = null;                                             // which section is playing
const listeners = [];
const changed = () => listeners.forEach(f => f());
function play (who, src) {
  const at = owner === who && isFinite(audio.currentTime) ? audio.currentTime : 0;
  document.querySelectorAll('video').forEach(v => { if (! v.muted) { v.muted = true; if (! v.dataset.hasOwnProperty('clip')) v.pause(); v.dispatchEvent(new Event('hush')); } });
  if (audio.dataset.src !== src) {
    audio.dataset.src = src; audio.src = src;
    if (at > 0) audio.addEventListener('loadedmetadata', () => { audio.currentTime = at % audio.duration; }, { once: true });
  }
  owner = who; audio.play().catch(() => {}); changed();
}
const stop = () => { audio.pause(); changed(); };
const playing = who => owner === who && ! audio.paused;
audio.addEventListener('play', changed); audio.addEventListener('pause', changed);
const press = (b, on) => b.setAttribute('aria-pressed', on);
function playButton (b, who, start) {
  b.onclick = () => playing(who) ? stop() : start();
  listeners.push(() => { press(b, playing(who)); b.textContent = playing(who) ? 'Stop' : 'Play'; });
}
function progress (el, who) { audio.addEventListener('timeupdate', () => { el.style.width = owner === who && audio.duration ? 100 * audio.currentTime / audio.duration + '%' : 0; }); }

// ---- The Champ: every wire can be heard ---------------------------------------------------------------
const C = window.CHAMP, names = {
  4: 'Guitar jack', 5: 'First tube, grid', 6: 'First tube, plate', 7: 'First tube, cathode', 8: 'Volume knob, top', 9: 'After the volume knob', 10: 'Second tube, plate', 11: 'Second tube, cathode, where the feedback comes in',
  12: 'Power tube, grid', 13: 'Power tube, plate', 14: 'Power tube, cathode', 15: 'Speaker', 1: 'Supply for the power tube, B+', 2: 'Screen supply, C', 3: 'Preamp supply, D', 16: 'Rectifier tube, one plate: the 60 Hz mains', 17: 'Rectifier tube, other plate: the 60 Hz mains' };
const stops = [[4, 'Guitar'], [6, 'First tube'], [9, 'Volume knob'], [10, 'Second tube'], [13, 'Power tube'], [15, 'Speaker'], [1, 'Power supply']];
const wave = {}; for (const n in C.nets) { const s = atob(C.nets[n].w), a = new Int8Array(s.length); for (let i = 0; i < s.length; i++) a[i] = s.charCodeAt(i); wave[n] = a; }
const el = (tag, at, parent) => { const e = document.createElementNS(svgNS, tag); for (const k in at) e.setAttribute(k, at[k]); parent.append(e); return e; };
const U = 16, X = x => x * U + 188 - 160, Y = y => y * U + 104 - 170;       // the drawing's grid on the picture
const svg = el('svg', { viewBox: '0 0 1533 1005', role: 'group', 'aria-label': 'Wires of the schematic' }, $('#board')), groups = {}, texts = {};
for (const n in C.nets) {
  const g = groups[n] = el('g', { role: 'button', tabindex: 0, 'aria-label': 'Listen: ' + names[n] }, svg);
  for (const [x1, y1, x2, y2, k] of C.wires) if (k == n) for (const c of ['vis', 'hit']) el('line', { x1: X(x1), y1: Y(y1), x2: X(x2), y2: Y(y2), class: c }, g);
  g.onclick = () => pick(n, true);
  g.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); pick(n, true); } };
}
const volts = v => (Math.abs(v) < .005 ? '0.00' : Math.abs(v) >= 100 ? v.toFixed(0) : Math.abs(v) >= 10 ? v.toFixed(1) : v.toFixed(2)) + ' V';
for (const n in C.spots) {
  if (Math.abs(C.nets[n].dc[0]) < 0.05) continue;
  const g = groups[n], [x, y] = C.spots[n], w = 58; el('rect', { x: X(x) - w / 2, y: Y(y) - 11, width: w, height: 22 }, g); texts[n] = el('text', { x: X(x), y: Y(y) }, g);
}
let net = 10;
function pick (n, sound) {
  net = n; for (const k in groups) { groups[k].classList.toggle('on', k == n); }
  svg.append(groups[n]);                                       // on top, so its red isn't covered at crossings
  [...$('#stops').children].forEach(b => press(b, b.dataset.net == n));
  const pane = $('.boardwrap'), s = C.spots[n]; if (sound && s && pane.scrollWidth > pane.clientWidth) pane.scrollTo({ left: X(s[0]) / 1533 * $('#board').clientWidth - pane.clientWidth / 2, behavior: still ? 'auto' : 'smooth' });
  $('#netname').textContent = names[n]; if (sound) play('wire', `audio/wires/${n}.mp3`); draw();
}
for (const [n, t] of stops) { const b = document.createElement('button'); b.textContent = t; b.dataset.net = n; b.onclick = () => pick(n, true); $('#stops').append(b); }
playButton($('#wireplay'), 'wire', () => pick(net, true));
const canvas = $('#trace'), ctx = canvas.getContext('2d'); let shown = -1;
function draw () {
  const f = owner === 'wire' ? Math.floor(audio.currentTime * 10) % C.frames : 9, N = C.nets[net], [mid, half] = N.sc[f]; shown = f;
  const r = devicePixelRatio || 1, w = canvas.clientWidth, h = canvas.clientHeight; if (canvas.width !== Math.round(w * r) || canvas.height !== Math.round(h * r)) { canvas.width = Math.round(w * r); canvas.height = Math.round(h * r); }
  ctx.setTransform(r, 0, 0, r, 0, 0); ctx.clearRect(0, 0, w, h); ctx.strokeStyle = '#2d4a3d'; ctx.lineWidth = 1; ctx.beginPath();
  for (let i = 0; i <= 10; i++) { const x = Math.round(i * (w - 1) / 10) + .5; ctx.moveTo(x, 0); ctx.lineTo(x, h); }
  for (let i = 0; i <= 6; i++) { const y = Math.round(i * (h - 1) / 6) + .5; ctx.moveTo(0, y); ctx.lineTo(w, y); } ctx.stroke();
  let top = 0; for (const [, a] of N.sc) if (a > top) top = a; const size = Math.max(half / top, .3) ** .6;       // quieter moments draw smaller, but stay visible
  ctx.strokeStyle = '#9fe8b8'; ctx.lineWidth = 2.2; ctx.lineJoin = 'round'; ctx.beginPath();
  for (let i = 0; i < C.len; i++) ctx.lineTo(i * w / (C.len - 1), h / 2 - wave[net][f * C.len + i] / 127 * h * .43 * size); ctx.stroke();
  for (const n in texts) texts[n].textContent = volts(C.nets[n].dc[f]);
  const pp = half * 2; $('#dc').textContent = 'average ' + volts(N.dc[f]); $('#pp').textContent = (pp < 1 ? (pp * 1000).toFixed(0) + ' mV' : pp.toFixed(pp < 10 ? 1 : 0) + ' V') + ' p-p';
}
let ticking = false;
function tick () { ticking = playing('wire'); if (! ticking) return; if (Math.floor(audio.currentTime * 10) % C.frames !== shown) draw(); requestAnimationFrame(tick); }
listeners.push(() => { if (playing('wire') && ! ticking) tick(); });
new ResizeObserver(draw).observe(canvas); pick(10, false);

// ---- Amps ----------------------------------------------------------------------------------------------
const ampGroups = [
  ["Fender", [
    ["03", "Fender Champ 5F1", "The 1956 tweed Champ: one 12AX7, one 6V6 in single-ended class A, one knob.", "Fender schematic"],
    ["01", "Fender Princeton AA964", "Blackface Princeton: two 6V6s and a tremolo made by shifting their bias.", "Fender schematic"],
    ["02", "Fender Princeton Reverb AA1164", "A third gain stage and a tube-driven spring reverb.", "Fender schematic"],
    ["24", "Fender Tweed Deluxe 5E3", "The 15 W tweed Deluxe: two cathode-biased 6V6s and volume knobs that work on each other.", "Fender schematic, with the voltages Rob Robinette publishes as typical"],
    ["09", "Fender '65 Deluxe Reverb AB763", "Both channels, spring reverb, and a tremolo with a neon lamp and a light-dependent resistor.", "Fender schematic"],
    ["34", "Fender Super Reverb AB763", "The Twin Reverb's preamp into two 6L6s and a tube rectifier. It breaks up earlier and sags more.", "Fender schematic"],
    ["19", "Fender Twin Reverb AB763", "Four 6L6s, a stiff supply and a lot of clean headroom.", "Fender schematic"],
    ["06", "Fender Twin 5F8-A", "The high-powered tweed Twin, with a cathode follower driving the tone controls.", "Fender schematic"],
    ["13", "Fender Bassman 5F6-A", "The 1958 bass amp guitarists took over, and the circuit Marshall started from.", "Fender schematic"],
    ["25", "Fender Blues Junior", "Two EL84s, a master volume and a spring reverb driven by op-amps.", "Fender schematic 049301, revision D, 1998"]]],
  ["Marshall", [
    ["14", "Marshall JTM45", "The Bassman circuit with British parts: KT66s and a GZ34 rectifier.", "Marshall basic schematic for trem amps, without the tremolo"],
    ["15", "Marshall 1987 50 W Plexi", "Two EL34s and the bright lead channel that breaks up early.", "Unicord/Marshall drawing 70-19-11, July 1970"],
    ["07", "Marshall 1959 Slash S.I.R. #34/#36", "A Super Lead with the extra gain stages of the Studio Instrument Rentals amps.", "Marshall 1959 drawing, the published #34 mod and builders' accounts of #36, which has no verified schematic"],
    ["04", "Marshall JCM800 2203", "Three gain stages, the second one biased cold, into four EL34s.", "Marshall preamp and output stage drawings, 1988"],
    ["23", "Marshall JCM800 2203 Zakk Wylde", "The 2203 with 6550 power tubes, preamp and bass on 10.", "the 2203 drawings and the changes technicians report. No drawing of the 2203ZW was found"],
    ["27", "Marshall Silver Jubilee 2555", "The 1987 anniversary head: no cathode follower, and LEDs and diodes that clip the lead sound.", "Marshall 2555 drawings, June 1988"],
    ["39", "Marshall JMP-1", "The MIDI rack preamp of 1992 on its own, without a power amp. Four channels: two clean, two overdrive.", "Marshall drawing JMP1-61-04, issue 10"]]],
  ["Vox, Hiwatt, Orange, Laney", [
    ["05", "Vox AC30 Top Boost", "Four cathode-biased EL84s with no negative feedback.", "Vox Sound circuit diagram, February 1971"],
    ["35", "Vox AC15", "Two cathode-biased EL84s behind an EF86, and the Vox vibrato on the other channel.", "JMI drawing OA/031, April 1960, as modified in 1961"],
    ["10", "Vox AC4", "A small single-ended class A amp with an EF86 and a tremolo.", "Vox drawing V-1-1, US version"],
    ["16", "Hiwatt DR103", "The Custom 100: loud, clean for a long way, then hard and tight.", "Drawing in the Hiwatt owner's manual"],
    ["17", "Orange OR120", "Two gain stages and the six-position F.A.C. switch, thick and fuzzy when pushed.", "1972 circuit as redrawn by B. Hickmott"],
    ["28", "Laney Supergroup LA100BL", "A 100 W head of 1969, close to a Super Lead but with a much higher voltage on its output tubes.", "Owner's schematic of a 1969 amp. No Laney drawing was found"]]],
  ["Roland, Ampeg, Sunn, Supro", [
    ["22", "Roland JC-120 Jazz Chorus", "Two speakers in stereo: one plays the dry guitar, the other the chorus. Best on headphones.", "S. Nagata's traced schematic, channel 2"],
    ["26", "Ampeg SVT", "The 300 W bass head, six 6550s into eight 10-inch speakers. Here it plays a guitar.", "Joe Piazza's redrawings of the 1972 preamp and the 6550 power amp"],
    ["29", "Sunn Model T", "The first 150 W version: four 6550s in an ultralinear output stage, loud and thick.", "Sunn drawing D-1029, September 1973"],
    ["37", "Supro Thunderbolt S6420", "One gain stage, two knobs and two 6L6s, sold in 1966 as a bass amp.", "C. J. Poulos's tracing of a real amp, 2004"]]],
  ["Boutique", [
    ["20", "Matchless DC-30", "Two very different channels into four EL84s, one of them an EF86 with a six-way tone switch.", "Owner's hand-drawn schematic of an early amp"],
    ["30", "Dumble Overdrive Special", "One particular 100 W amp from 1997. The Overdrive switch adds two more gain stages.", "An owner's drawing with values measured in that amp"],
    ["38", "Two-Rock Signature '83", "John Mayer's 50 W Custom Reverb Signature, with high-voltage clean stages and a lead channel.", "The Tone Geek's netlist, from tracings of sister amps and values deduced from photos"],
    ["31", "Trainwreck Express", "Three gain stages and no master volume, so the power amp does much of the distorting.", "Version A1a of the circuits collected in the 1990s, not a measured drawing"],
    ["40", "Tone King Imperial MK II", "A 20 W combo with a blackface-style rhythm channel, a tweed-style lead channel and Mid-Bite.", "Tone King's drawing of the amp before it. No schematic of the MK II was found"]]],
  ["High gain", [
    ["11", "Mesa/Boogie Mark IIC+", "Rhythm and lead channels and the five-band graphic EQ. 100 W, no reverb.", "Owners' schematic traced from real amps"],
    ["12", "Soldano SLO-100", "Four gain stages on the overdrive channel, with separate controls per channel.", "Rob Robinette's redrawn schematic"],
    ["18", "Peavey 5150", "The original 120 W head, with rhythm and lead channels.", "Peavey drawing 81501510, February 1992"],
    ["21", "Mesa/Boogie Dual Rectifier", "Red, orange and clean, with a switch between silicon and tube rectifiers.", "Owner's schematic traced from an RF-1F board"],
    ["36", "Friedman BE-100", "A hot-rodded 100 W Marshall. HBE puts one more gain stage in front.", "An amp builders' drawing. Friedman publishes no schematic"],
    ["32", "Bogner Ecstasy", "Three channels: a clean one, a medium-gain Blue and a high-gain Red.", "Two owners' drawings. No factory drawing was found"],
    ["33", "Diezel VH4", "Four channels, from clean to lead, each with its own gain and volume.", "Drawings of the recent version made by a forum member, 2012"]]]];
const amps = ampGroups.flatMap(g => g[1]);
let amp = 13, dry = false;
const ampSrc = () => dry ? 'audio/dry.mp3' : `audio/amps/${amps[amp][0]}.mp3`;
function pickAmp (i, sound) {
  amp = i; const [id, name, note, src] = amps[i]; $('#amplist').querySelectorAll('button').forEach((b, k) => press(b, k === i));
  const im = $('#ampface'); im.src = `img/amp-${id}.webp`; im.alt = name + ' panel in Solder'; $('#ampname').textContent = name; const ci = $('#ampcircuit'); ci.src = `img/circuit-${id}.webp`; ci.alt = name + ' schematic in Solder with live voltages'; $('#ampnote').textContent = note; $('#ampsrc').textContent = 'Part values from: ' + src + '.';
  if (sound) { dry = false; press($('#ampdry'), false); play('amp', ampSrc()); }
}
ampGroups.forEach(([title, list]) => {
  const t = document.createElement('p'); t.textContent = title; $('#amplist').append(t);
  list.forEach(a => { const b = document.createElement('button'), i = amps.indexOf(a); b.textContent = a[1]; b.onclick = () => pickAmp(i, true); $('#amplist').append(b); });
});
$('#ampdry').onclick = () => { dry = ! dry; press($('#ampdry'), dry); play('amp', ampSrc()); };
playButton($('#ampplay'), 'amp', () => play('amp', ampSrc())); progress($('#amps .progress i'), 'amp'); pickAmp(13, false);

// ---- Pedals --------------------------------------------------------------------------------------------
const pedals = [['none', 'No pedal'], [0, 'Klon Centaur'], [1, 'Tube Screamer TS-808'], [2, 'Boss SD-1'], [3, 'ProCo RAT'], [4, 'Fuzz Face'], [5, 'Nobels ODR-Mini 2'], [6, 'Dallas Rangemaster'], [7, 'SoloDallas Schaffer Replica']];
let ped = 1; const pedSrc = () => `audio/pedals/${pedals[ped][0]}.mp3`;
const pickPed = (i, sound) => { ped = i; [...$('#pedallist').children].forEach((b, k) => press(b, k === i)); if (sound) play('ped', pedSrc()); };
pedals.forEach(([, name], i) => { const b = document.createElement('button'), t = document.createElement('span'); t.textContent = name; b.append(t, document.createElement('i'), document.createElement('b')); b.onclick = () => pickPed(i, true); $('#pedallist').append(b); });
playButton($('#pedplay'), 'ped', () => play('ped', pedSrc())); progress($('#pedals .progress i'), 'ped'); pickPed(1, false);

// ---- Rigs ------------------------------------------------------------------------------------------------
const rigs = window.RIGS; let rig = 0; const rigSrc = () => `audio/rigs/${String(rig + 1).padStart(2, '0')}.mp3`;
function pickRig (i, sound) {
  rig = i; const [name, group, chain, about, differs] = rigs[i]; [...$('#riglist').children].forEach((b, k) => press(b, k === i));
  $('#rigname').textContent = name; $('#rigchain').textContent = chain.join(' → '); $('#rignote').textContent = about;
  $('#rigdiff').replaceChildren(...differs.map(t => { const l = document.createElement('li'); l.textContent = t; return l; }));
  if (sound) play('rig', rigSrc());
}
rigs.forEach(([name], i) => { const b = document.createElement('button'); b.textContent = name; b.onclick = () => pickRig(i, true); $('#riglist').append(b); });
playButton($('#rigplay'), 'rig', () => play('rig', rigSrc())); progress($('#rigs .progress i'), 'rig'); pickRig(0, false);

// ---- Rows of buttons that each play a clip; press again to stop ------------------------------------------------
const picks = {
  gate: [['gate-off', 'Gate off'], ['gate-on', 'Gate on']],
  variac: [['var-80', '80 V'], ['var-100', '100 V'], ['var-120', '120 V'], ['var-140', '140 V']],
  speaker: [['spk-green', 'Greenback'], ['spk-v30', 'Vintage 30'], ['spk-t75', 'G12T-75'], ['spk-evm', 'EVM12L']],
  mod1: [['mod-bass0', 'As built'], ['mod-bass1', 'One-wire cascade']],
  mod2: [['mod-5150a', 'As built'], ['mod-5150b', 'Tighter lead']],
  volume: [['gtr-v10', 'Volume 10'], ['gtr-v7', '7'], ['gtr-v5', '5']],
  pickup: [['gtr-p1', 'Single coil'], ['gtr-p2', 'P-90'], ['gtr-p3', 'Vintage humbucker'], ['gtr-p4', 'Hot humbucker'], ['gtr-long', '18 m of cable']],
  walk: [['walk-mics', 'Microphones'], ['walk-front', 'In front'], ['walk-side', 'To the left'], ['walk-back', 'Far corner']],
  rack: [['fx-off', 'No unit'], ['rk-1176', '1176LN'], ['rk-la2a', 'LA-2A'], ['rk-fairchild', 'Fairchild 670'], ['rk-pultec', 'Pultec EQP-1A'], ['rk-ep3', 'Echoplex EP-3'], ['rk-echorec', 'Echorec'], ['rk-re201', 'Space Echo']],
  ai: [['ai-fuzz', 'The fuzz'], ['ai-amp', 'A 5 W amp'], ['ai-trem', 'A harmonic tremolo']],
  fx: [['fx-off', 'Dry'], ['fx-tape', 'Tape echo'], ['fx-plate', 'Plate'], ['fx-hall', 'Hall'], ['fx-both', 'Echo and hall']] };
document.querySelectorAll('[data-pick]').forEach(row => {
  const who = row.dataset.pick; let at = -1;
  picks[who].forEach(([file, label], i) => {
    const b = document.createElement('button'); b.textContent = label; press(b, false); row.append(b);
    b.onclick = () => { if (at === i && playing(who)) return stop(); at = i; play(who, `audio/more/${file}.mp3`); };
    listeners.push(() => press(b, at === i && playing(who)));
  });
});

// ---- Microphone positions: the settings the clips were rendered with ----------------------------------------
const cone = (x, y, s) => `<path d="M${x - 24 * s} ${y}h${48 * s}" /><path d="M${x - 24 * s} ${y}l${14 * s} ${-16 * s}h${20 * s}l${14 * s} ${16 * s}" fill="#d9d1ba"/>`;
const mic = (x, y, a = 0, c = '#1f5796') => `<g transform="translate(${x} ${y}) rotate(${a})" fill="${c}" stroke="none"><circle r="7"/><path d="M-3.5 0h7v24h-7z"/></g>`;
const box = `<path d="M30 8h100v30H30z" fill="#fff"/>` + cone(80, 38, 1);
const spots = [
  ['center', 'Middle of the cone', 'SM57, 2 cm away', box + mic(80, 48)],
  ['edge', 'Edge of the cone', 'SM57, 2 cm away', box + mic(101, 48)],
  ['far', 'Further back', 'SM57 at 40 cm, turned', box + mic(80, 74, 14)],
  ['room', 'With a room mic', 'Close mic and a stereo room pair', `<path d="M36 4h88v92H36z" fill="#e4cda6"/><path d="M66 9h28v12H66z" fill="#555"/>` + mic(80, 29) + `<circle cx="74" cy="72" r="6" fill="#4b8a3c"/><circle cx="88" cy="72" r="6" fill="#4b8a3c"/>`],
  ['hall', 'In a big drywall hall', '10 x 14 x 6 m, no panels', `<path d="M8 4h144v92H8z" fill="#e4cda6"/><path d="M72 8h16v7H72z" fill="#555"/>` + `<circle cx="80" cy="21" r="3.5" fill="#1f5796"/><circle cx="83" cy="66" r="4" fill="#4b8a3c"/><circle cx="92" cy="66" r="4" fill="#4b8a3c"/>`]];
const spotSrc = i => `audio/cab/${spots[i][0]}.mp3`; let spot = -1;
spots.forEach(([, t, d, pic], i) => {
  const b = document.createElement('button'); b.innerHTML = `<svg viewBox="0 0 160 104" fill="none" stroke="#1f2c36" stroke-width="2" aria-hidden="true">${pic}</svg>${t}<small>${d}</small>`; press(b, false);
  b.onclick = () => { if (spot === i && playing('cab')) return stop(); spot = i; play('cab', spotSrc(i)); }; $('#spots').append(b);
  listeners.push(() => press(b, spot === i && playing('cab')));
});

// ---- Short clips: silent loops while on screen, with their own sound on request ---------------------------------
const seen = new IntersectionObserver(es => es.forEach(({ target: v, isIntersecting: on }) => { if (on) { if (! still) v.play().catch(() => {}); } else { v.pause(); if (! v.muted) { v.muted = true; v.dispatchEvent(new Event('hush')); } } }), { threshold: .35 });
document.querySelectorAll('[data-clip]').forEach(v => {
  seen.observe(v); const b = document.createElement('button'); b.textContent = 'Play with sound'; press(b, false); v.nextElementSibling.append(b);
  const show = () => { press(b, ! v.muted); b.textContent = v.muted ? 'Play with sound' : 'Mute'; };
  b.onclick = () => { if (v.muted) { stop(); document.querySelectorAll('[data-clip]').forEach(o => { if (o !== v && ! o.muted) { o.muted = true; o.dispatchEvent(new Event('hush')); } }); $('.film video').pause(); v.muted = false; v.currentTime = 0; v.play(); } else { v.muted = true; if (still) v.pause(); } show(); };
  v.addEventListener('hush', show);
});
$('.film video').addEventListener('play', () => { stop(); document.querySelectorAll('[data-clip]').forEach(o => { o.muted = true; o.dispatchEvent(new Event('hush')); }); });
}
