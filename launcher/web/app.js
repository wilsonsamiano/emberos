/* EmberOS Companion - talks to ember-web on the device. No build step. */
'use strict';

const $ = id => document.getElementById(id);
const esc = s => String(s).replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
const qs = o => Object.entries(o).map(([k, v]) => k + '=' + encodeURIComponent(v)).join('&');
const fmtBytes = b => b >= 1e9 ? (b / 1e9).toFixed(1) + ' GB' : b >= 1e6 ? (b / 1e6).toFixed(1) + ' MB' : Math.max(1, Math.round(b / 1e3)) + ' KB';
const fmtDur = s => s >= 86400 ? Math.floor(s / 86400) + 'd ' + Math.floor(s % 86400 / 3600) + 'h' : Math.floor(s / 3600) + 'h ' + Math.floor(s % 3600 / 60) + 'm';

async function api(path, opt = {}) {
  const r = await fetch(path, opt);
  const t = await r.text();
  if (!r.ok) throw new Error(t || r.statusText);
  try { return JSON.parse(t); } catch { return t; }
}

let toastTimer;
function toast(msg) {
  const t = $('toast');
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove('show'), 2600);
}

/* ---------- tabs ---------- */
const loaders = {};
function show(tab) {
  document.querySelectorAll('#tabs button').forEach(b => b.classList.toggle('on', b.dataset.tab === tab));
  document.querySelectorAll('.tab').forEach(s => s.classList.toggle('on', s.id === tab));
  history.replaceState(null, '', '#' + tab);
  if (loaders[tab]) loaders[tab]();
}
$('tabs').addEventListener('click', e => { const b = e.target.closest('button'); if (b) show(b.dataset.tab); });

/* ---------- overview ---------- */
async function loadOverview() {
  let s;
  try { s = await api('/api/status'); } catch { return; }
  $('devname').textContent = s.device || 'Companion';
  const b = s.battery || {};
  if (b.pct != null) {
    $('bat-pct').textContent = b.pct + '%';
    const bar = $('bat-bar');
    bar.style.width = b.pct + '%';
    bar.classList.toggle('low', b.pct <= 15 && b.status !== 'Charging');
    let st = b.status;
    if (b.status === 'Not charging' && b.bypass && b.charger) st = 'Running from the charger (battery resting)';
    else if (b.status === 'Not charging' && b.limit < 100) st = `Holding at the ${b.limit}% charge limit`;
    const parts = [st];
    if (b.uv) parts.push((b.uv / 1e6).toFixed(2) + ' V');
    if (b.health) parts.push('health: ' + b.health.toLowerCase());
    $('bat-detail').textContent = parts.join(' · ');
  }
  $('storage-list').innerHTML = (s.storage || []).map(d => {
    const used = d.total ? Math.round(100 * (d.total - d.free) / d.total) : 0;
    return `<div class="store"><div class="row between"><span>${esc(d.label)}</span><span class="dim">${fmtBytes(d.free)} free of ${fmtBytes(d.total)}</span></div>
            <div class="meter"><i style="width:${used}%"></i></div></div>`;
  }).join('');
  const pads = (s.bluetooth && s.bluetooth.devices || []).filter(d => d.connected).map(d => d.name);
  $('conn').innerHTML = `<dt>Wi-Fi</dt><dd>${esc(s.wifi.ssid || 'not connected')}</dd>
    <dt>Address</dt><dd>${esc(s.wifi.ip || '–')}</dd>
    <dt>Bluetooth</dt><dd>${s.bluetooth.on ? (pads.length ? esc(pads.join(', ')) : 'on') : 'off'}</dd>`;
  const mem = s.mem_kb || {};
  $('sys').innerHTML = `<dt>Version</dt><dd>${esc(s.version)}</dd>
    <dt>Temperature</dt><dd>${s.temp_mc ? Math.round(s.temp_mc / 1000) + ' °C' : '–'}</dd>
    <dt>CPU</dt><dd>${s.cpu_khz ? Math.round(s.cpu_khz / 1000) + ' MHz' : '–'}</dd>
    <dt>Memory free</dt><dd>${mem.total ? Math.round(mem.free / 1024) + ' of ' + Math.round(mem.total / 1024) + ' MB' : '–'}</dd>
    <dt>Running for</dt><dd>${fmtDur(s.uptime_s || 0)}</dd>`;
}
loaders.overview = loadOverview;

/* ---------- files ---------- */
let info, st = '', dir = '', files = [];
/* the cards to pick from, and the folders the second one can hold as well */
const CARD_NAMES = { internal: 'Main card (ROMS)', sd2: 'Second SD card' }, ANY_CARD = ['music', 'videos'];
const cardOptions = list => list.map(s => `<option value="${esc(s.id)}">${esc(CARD_NAMES[s.id] || s.id)} – ${fmtBytes(s.free)} free</option>`).join('');
async function loadInfo() {
  info = await api('/api/info');
  $('st').innerHTML = cardOptions(info.storage);
  if (!info.storage.find(s => s.id === st)) st = info.storage[0] ? info.storage[0].id : '';
  $('st').value = st;
  if (!dir) dir = info.systems[0].id;
  renderNav();
}
function renderNav() {
  const btn = x => `<button data-id="${esc(x.id)}" class="${x.id === dir ? 'on' : ''}">${esc(x.name)}</button>`;
  $('nav-sys').innerHTML = info.systems.map(btn).join('');
  $('nav-other').innerHTML = st === 'internal' ? info.folders.map(btn).join('') : info.folders.filter(f => ANY_CARD.includes(f.id)).map(btn).join('') + '<p class="dim small">BIOS files, saves and themes live on the main card. Pick it under <i>Card</i> above.</p>';
  const cur = info.systems.find(s => s.id === dir) || info.folders.find(f => f.id === dir);
  $('f-title').textContent = cur ? cur.name : '';
  $('f-hint').textContent = cur && cur.exts ? 'File types: .' + cur.exts.split(/\s+/).join('  .')
    : dir === 'bios' ? 'Drop every BIOS file here as it is, e.g. scph5501.bin for PlayStation. Any name works: Ember knows each BIOS by its contents and renames it. Dreamcast files go into their dc folder by themselves.'
    : dir === 'saves' ? 'Game saves and resume points, one folder per system.'
    : dir === 'music' ? 'MP3, OGG, FLAC or M4A files for Music on the Home screen. Folders are fine: Artist/Album/01 Song.mp3.'
    : dir === 'videos' ? 'MP4, MKV, AVI or WEBM files for Videos on the Home screen (720p or smaller plays best).'
    : dir === 'themes' ? 'Theme files: an Ember OS .ini theme (with its wallpaper/font next to it) or any RetroArch RGUI .cfg theme. See Help.' : '';
}
['nav-sys', 'nav-other'].forEach(id => $(id).addEventListener('click', e => {
  const b = e.target.closest('button');
  if (!b) return;
  dir = b.dataset.id;
  renderNav();
  loadFiles();
}));
$('st').addEventListener('change', e => {
  st = e.target.value;
  if (st !== 'internal' && !ANY_CARD.includes(dir) && info.folders.find(f => f.id === dir)) dir = info.systems[0].id;
  renderNav();
  loadFiles();
});
async function loadFiles() {
  try { files = await api('/api/files?' + qs({ st, dir })); } catch { files = []; }
  files.sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
  renderFiles();
  await renderBios();
}
function renderFiles() {
  const q = $('f-search').value.trim().toLowerCase();
  const list = q ? files.filter(f => f.name.toLowerCase().includes(q)) : files;
  const total = files.reduce((a, f) => a + f.size, 0);
  $('f-summary').textContent = files.length ? `${files.length} file${files.length === 1 ? '' : 's'}, ${fmtBytes(total)}${q ? ` · ${list.length} shown` : ''}` : '';
  const shown = list.slice(0, 500);
  $('f-table').tBodies[0].innerHTML = shown.length ? shown.map(f => {
    const href = '/api/download?' + qs({ st, dir, name: f.name });
    return `<tr><td class="n">${esc(f.name)}</td><td class="s">${fmtBytes(f.size)}</td>
      <td class="a"><a href="${href}" download>Download</a><button data-n="${esc(f.name)}">Delete</button></td></tr>`;
  }).join('') + (list.length > 500 ? `<tr><td class="s" colspan="3">… ${list.length - 500} more – search to narrow down</td></tr>` : '')
    : `<tr><td class="s" style="text-align:left">${q ? 'No matching files' : 'Nothing here yet – drop files above'}</td></tr>`;
}
$('f-search').addEventListener('input', renderFiles);
/* ---------- BIOS files: which ones each console wants, a web search for missing ones ----------
   Mirrors BIOS_NEEDS in launcher/src/bios.h (the device's BIOS & game check), general entries only.
   [consoles, files ("a|b": any of these, relative to the BIOS folder; "@x": in the console's games
   folder; "x/*": any file of `size` bytes there), need, what it is for, MD5 of the usual dump,
   games that need it (file type), size]. Ember never downloads BIOS files: it only links a search. */
const BIOS_NEEDS = [
  ['gb', 'gb_bios.bin', 'opt', 'Game Boy start-up logo', '32fbbd84168d3482956eb3c5051637f5'],
  ['gbc', 'gbc_bios.bin', 'opt', 'Game Boy Color start-up logo', 'dbfce9db9deaa2567f6a84fde55f9680'],
  ['gba', 'gba_bios.bin', 'opt', 'Start-up logo, a few games run better', 'a860e8c0b6d573d191e4ec7db1b1e4f6'],
  ['nes', 'disksys.rom', 'some', 'Famicom Disk System (.fds) games', 'ca30b50f880eb660a320674ed365ef7a', 'fds'],
  ['md', 'bios_MD.bin', 'opt', 'The SEGA start-up screen', 'd3293ebaaa7f4eb2a6766b68a0fb4609'],
  ['sms', 'bios_U.sms|bios.sms', 'opt', 'Master System start-up (USA)', '840481177270d5642a14ca71ee72844c'],
  ['sms', 'bios_E.sms', 'opt', 'Master System start-up (Europe)', '840481177270d5642a14ca71ee72844c'],
  ['sms', 'bios_J.sms', 'opt', 'Master System start-up (Japan)', '24a519c53f67b00640d0048ef7089105'],
  ['gg', 'bios.gg', 'opt', 'Game Gear start-up screen', '672e104c3be3a238301aceffc3b23fd6'],
  ['segacd', 'bios_CD_U.bin', 'one', 'Sega CD, for USA games', '2efd74e3232ff260e371b99f84024f7f'],
  ['segacd', 'bios_CD_E.bin', 'one', 'Mega-CD, for European games', 'e66fa1dc5820d254611fdcdba0662372'],
  ['segacd', 'bios_CD_J.bin', 'one', 'Mega-CD, for Japanese games', '278a9397d192149e84e820ac621a8edd'],
  ['sega32x', '32X_M_BIOS.bin', 'opt', '32X master CPU (more accurate)', 'f88354ec482be09aeccd76a97bb75868'],
  ['sega32x', '32X_S_BIOS.bin', 'opt', '32X slave CPU (more accurate)', '7f041b6a55cd7423a6c08a219335269e'],
  ['sega32x', '32X_G_BIOS.bin', 'opt', '32X Genesis side (more accurate)', '6a5433f6a132a2b683635819a6dcf085'],
  ['psx', 'scph5501.bin|scph1001.bin|scph7001.bin|scph101.bin', 'opt', 'Real BIOS, USA games (better compatibility)', '490f666e1afb15b7362b406ed1cea246'],
  ['psx', 'scph5500.bin|scph1000.bin|scph3000.bin|scph3500.bin', 'opt', 'Real BIOS, Japanese games', '8dd7d5296a650fac7319bce665a6a53c'],
  ['psx', 'scph5502.bin|scph1002.bin|scph7002.bin|scph7502.bin|scph5552.bin', 'opt', 'Real BIOS, European games', '32736f17079d0b2b7024407c39bd3050'],
  ['nds', 'bios7.bin', 'opt', 'ARM7 BIOS (a few games)', 'df692a80a5b1bc90728bc3dfc76cd948'],
  ['nds', 'bios9.bin', 'opt', 'ARM9 BIOS (a few games)', 'a392174eb3e572fed6447e956bde4b25'],
  ['nds', 'firmware.bin', 'opt', 'DS firmware (the DS menu, your settings)', 'e45033d9b0fa6b0de071292bba7c9d13'],
  ['dreamcast', 'dc/dc_boot.bin|dc_boot.bin', 'opt', 'Real Dreamcast BIOS (some games need it)', 'e10c53c2f8b90bab96ead2d368858623'],
  ['dreamcast', 'dc/dc_flash.bin|dc/flash.bin|dc_flash.bin', 'opt', 'Dreamcast settings memory', '0a93f7940c455905bea6e392dfde92a4'],
  ['naomi', 'dc/naomi.zip|naomi.zip|@naomi.zip', 'some', 'NAOMI games', '526eda1e2a7920c92c88178789d71d84'],
  ['naomi', 'dc/awbios.zip|awbios.zip|@awbios.zip', 'some', 'Atomiswave games', '85254fbe320ca82a768ec2c26bb08def'],
  ['neogeo', 'neogeo.zip|fbneo/neogeo.zip|@neogeo.zip', 'req', 'Neo Geo system BIOS', '00dad01abdbf8ea9e79ad2fe11bdb182'],
  ['fbneo', 'neogeo.zip|fbneo/neogeo.zip|@neogeo.zip', 'some', 'Neo Geo games', '00dad01abdbf8ea9e79ad2fe11bdb182'],
  ['fbneo', 'fbneo/pgm.zip|pgm.zip|@pgm.zip', 'some', 'IGS PolyGame Master games', '87cc944eef4c671aa2629a8ba48a08e0'],
  ['mame', '@neogeo.zip|mame2003-plus/neogeo.zip', 'some', 'Neo Geo games', ''],
  ['pcenginecd', 'syscard3.pce', 'req', 'System Card 3 (every CD game)', '38179df8f4ac870017db21ebcbf53114'],
  ['pcenginecd', 'gexpress.pce', 'opt', 'Games Express CD games', '6d2cb14fc3e1f65ceb135633d1694122'],
  ['atari7800', '7800 BIOS (U).rom', 'opt', 'Atari start-up screen (USA)', '0763f1ffb006ddbe32e52d497ee848ae'],
  ['atari7800', '7800 BIOS (E).rom', 'opt', 'Atari start-up screen (Europe)', '397bb566584be7b9764e7a68974c4263'],
  ['lynx', 'lynxboot.img', 'req', 'Lynx boot ROM (every game)', 'fcd403db69f54290b51035d82f835e7b'],
  ['msx', 'Machines/MSX2+ - C-BIOS/cbios_main_msx2+.rom|Machines/Shared Roms/MSX.rom|Machines/Shared Roms/MSX.ROM', 'req', 'MSX system ROMs: the free C-BIOS (set up by itself) runs cartridge games; disk games need a real machine\'s "Machines" folder', '', '', 0, 'blueMSX Machines Databases folders libretro'],
  ['msx', 'Databases/msxromdb.xml', 'req', 'blueMSX "Databases" folder (drop it whole)', '', '', 0, 'blueMSX Machines Databases folders libretro'],
  ['ps2', '*|ps2/*|pcsx2/bios/*', 'req', 'Any PlayStation 2 BIOS (PCSX2)', '', '', 4194304, 'PlayStation 2 BIOS PCSX2 dump'],
].map(([sys, files, need, what, md5, ext, size, query]) => ({ sys, files: files.split('|'), need, what, md5, ext, size, query }));
/* consoles whose emulator on the handheld has a free BIOS of its own */
const BIOS_BUILTIN = { psx: 'PCSX ReARMed', gba: 'mGBA', nds: 'DeSmuME', dreamcast: 'Flycast' };
const BIOS_NEED_LABEL = { req: 'Needed', one: 'Need one of these', some: 'Some games', opt: 'Optional' };
const biosSearch = n => 'https://www.google.com/search?q=' + encodeURIComponent(n.query || `"${n.files[0].replace(/^@|^.*\//, '')}" ${n.md5}`.trim());

let biosSeq = 0;
async function renderBios() {
  const box = $('bios-need');
  const want = BIOS_NEEDS.filter(n => info.systems.some(s => s.id === n.sys));
  $('bios-get').hidden = dir !== 'bios' || st !== 'internal';
  box.hidden = dir !== 'bios' || st !== 'internal' || !want.length;
  if (box.hidden) return;
  const seq = ++biosSeq;
  /* by name in any letter case: the card is exFAT, and ember-biosfix gives each file its exact name */
  const here = new Set(files.map(f => f.name.toLowerCase()));
  /* "@x": the console's games folders on every card */
  const games = {};
  for (const sys of new Set(want.filter(n => n.files.some(f => f[0] === '@')).map(n => n.sys))) {
    games[sys] = new Set();
    for (const s of info.storage)
      try { (await api('/api/files?' + qs({ st: s.id, dir: sys }))).forEach(f => games[sys].add(f.name.toLowerCase())); } catch { }
  }
  if (seq !== biosSeq || dir !== 'bios') return;
  const state = n => {
    for (const f of n.files) {
      if (f[0] === '@') { if (games[n.sys] && games[n.sys].has(f.slice(1).toLowerCase())) return { ok: 1, at: 'with the games' }; continue; }
      if (f.endsWith('*')) {
        const pre = f.slice(0, -1);
        const hit = files.find(x => x.name.startsWith(pre) && !x.name.slice(pre.length).includes('/') && x.size === n.size);
        if (hit) return { ok: 1, at: hit.name };
        continue;
      }
      if (here.has(f.toLowerCase())) return { ok: 1, at: f };
    }
    return { ok: 0 };
  };
  let missing = 0, have = 0;
  const bySys = info.systems.map(s => ({ s, rows: want.filter(n => n.sys === s.id).map(n => ({ n, r: state(n) })) })).filter(g => g.rows.length);
  const html = bySys.map(({ s, rows }) => {
    const oneDone = rows.some(x => x.n.need === 'one' && x.r.ok);
    if (!oneDone && rows.some(x => x.n.need === 'one')) missing++;   /* a "one of these" group counts once */
    return `<div class="bios-sys"><h4>${esc(s.name)}</h4>` + rows.map(({ n, r }) => {
      const need = n.need === 'one' && oneDone ? 'opt' : n.need;
      if (r.ok) have++; else if (need === 'req') missing++;
      const name = n.files[0].includes('*') ? 'any name' : /^(Machines|Databases)\//.test(n.files[0]) ? n.files[0].split('/')[0] + ' folder'
        : n.files[0].replace(/^@/, '').replace(/^dc\//, '');
      const status = r.ok ? `<span class="b-ok">✓ on the device</span>`
        : `<a class="btn small" href="${esc(biosSearch(n))}" target="_blank" rel="noopener noreferrer">Search</a>`;
      return `<div class="bios-row${r.ok ? ' have' : ''}"><div class="b-file"><code>${esc(name)}</code>
          <span class="tag ${need}">${BIOS_NEED_LABEL[need]}</span><div class="dim small">${esc(n.what)}${!r.ok && need === 'opt' && BIOS_BUILTIN[n.sys] ? ` · plays without it: ${BIOS_BUILTIN[n.sys]} has a free one built in` : ''}${n.md5 && !r.ok ? ` · MD5 <span class="md5">${n.md5}</span>` : ''}</div></div>
        <div class="b-act">${status}</div></div>`;
    }).join('') + '</div>';
  }).join('');
  $('bios-list').innerHTML = html;
  if (seq === 1) box.open = missing > 0;   /* first look: open only when something needed is missing */
  $('bios-sum').textContent = missing ? `${missing} needed file${missing === 1 ? '' : 's'} missing · ${have} on the device`
    : `nothing needed is missing · ${have} on the device`;
}

/* ---------- Get my BIOS: free BIOS files, then every BIOS in a picked folder ----------
   One tap: the device sets up the free BIOS files it ships (ember-biosfree: MSX C-BIOS),
   then the files the person picks (a folder, loose files, a BIOS pack .zip) are looked
   through right here in the browser. Each one whose MD5 is a known good copy
   (bios-md5.tsv, made from libretro's System.dat by tools/gen-bios-md5.py) goes to the
   BIOS folder under the name and in the folder its emulator wants, but only for consoles
   this device runs (its systems list already leaves out what it can't run). Nothing is
   downloaded: Ember never fetches console BIOS files. */
const MD5_K = new Int32Array(64).map((_, i) => Math.floor(Math.abs(Math.sin(i + 1)) * 2 ** 32));
const MD5_S = [7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21];
function md5(bytes) {
  const n = bytes.length, len = ((n + 8) >>> 6 << 6) + 64;
  const b = new Uint8Array(len);
  b.set(bytes);
  b[n] = 0x80;
  const dv = new DataView(b.buffer);
  dv.setUint32(len - 8, (n * 8) >>> 0, true);
  dv.setUint32(len - 4, Math.floor(n / 0x20000000), true);
  let a0 = 0x67452301, b0 = 0xefcdab89 | 0, c0 = 0x98badcfe | 0, d0 = 0x10325476;
  const M = new Int32Array(16);
  for (let o = 0; o < len; o += 64) {
    for (let i = 0; i < 16; i++) M[i] = dv.getInt32(o + i * 4, true);
    let A = a0, B = b0, C = c0, D = d0;
    for (let i = 0; i < 64; i++) {
      let F, g;
      if (i < 16) { F = (B & C) | (~B & D); g = i; }
      else if (i < 32) { F = (D & B) | (~D & C); g = (5 * i + 1) & 15; }
      else if (i < 48) { F = B ^ C ^ D; g = (3 * i + 5) & 15; }
      else { F = C ^ (B | ~D); g = (7 * i) & 15; }
      F = (F + A + MD5_K[i] + M[g]) | 0;
      A = D; D = C; C = B;
      const sh = MD5_S[(i >> 4) * 4 + (i & 3)];
      B = (B + ((F << sh) | (F >>> (32 - sh)))) | 0;
    }
    a0 = (a0 + A) | 0; b0 = (b0 + B) | 0; c0 = (c0 + C) | 0; d0 = (d0 + D) | 0;
  }
  return [a0, b0, c0, d0].map(x => [0, 8, 16, 24].map(s => ((x >>> s) & 255).toString(16).padStart(2, '0')).join('')).join('');
}
/* the files in a .zip (no zip64, no encryption), read straight from the File */
async function zipEntries(file) {
  const tl = Math.min(file.size, 65557);
  const tail = new DataView(await file.slice(file.size - tl).arrayBuffer());
  let e = -1;
  for (let i = tl - 22; i >= 0; i--) if (tail.getUint32(i, true) === 0x06054b50) { e = i; break; }
  if (e < 0) return [];
  const count = tail.getUint16(e + 10, true), cdSize = tail.getUint32(e + 12, true), cdOff = tail.getUint32(e + 16, true);
  if (cdOff === 0xffffffff || cdOff + cdSize > file.size) return [];
  const cd = new DataView(await file.slice(cdOff, cdOff + cdSize).arrayBuffer());
  const out = [], dec = new TextDecoder();
  for (let k = 0, p = 0; k < count && p + 46 <= cd.byteLength && cd.getUint32(p, true) === 0x02014b50; k++) {
    const nl = cd.getUint16(p + 28, true);
    out.push({
      flags: cd.getUint16(p + 8, true), method: cd.getUint16(p + 10, true), csize: cd.getUint32(p + 20, true),
      usize: cd.getUint32(p + 24, true), lho: cd.getUint32(p + 42, true),
      name: dec.decode(new Uint8Array(cd.buffer, cd.byteOffset + p + 46, Math.min(nl, cd.byteLength - p - 46))),
    });
    p += 46 + nl + cd.getUint16(p + 30, true) + cd.getUint16(p + 32, true);
  }
  return out;
}
async function zipRead(file, en) {
  const lh = new DataView(await file.slice(en.lho, en.lho + 30).arrayBuffer());
  const at = en.lho + 30 + lh.getUint16(26, true) + lh.getUint16(28, true);
  const raw = file.slice(at, at + en.csize);
  if (en.method === 0) return new Uint8Array(await raw.arrayBuffer());
  if (en.method !== 8 || typeof DecompressionStream === 'undefined') return null;
  return new Uint8Array(await new Response(raw.stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer());
}
let biosTable;
async function loadBiosTable() {
  if (biosTable) return biosTable;
  const t = await (await fetch('bios-md5.tsv')).text();
  const byMd5 = new Map(), sizes = new Set(), byName = new Map();
  for (const l of t.split('\n')) {
    if (!l || l[0] === '#') continue;
    const [sum, size, path, cons] = l.split('\t');
    const row = { path, sys: cons.split(',') };
    if (!byMd5.has(sum)) byMd5.set(sum, []);
    byMd5.get(sum).push(row);
    sizes.add(+size);
    /* zipped arcade BIOS sets (neogeo.zip, naomi.zip) are zipped many ways: by name too */
    const base = path.split('/').pop().toLowerCase();
    if (base.endsWith('.zip') && !byName.has(base)) byName.set(base, row);
  }
  return biosTable = { byMd5, sizes, byName };
}
/* [{ file, path }] -> { hits: [{ blob, path (where it goes), sys, from }], rest: [what isn't a BIOS] } */
async function findBios(list, progress) {
  const T = await loadBiosTable();
  const hits = [], rest = [];
  const look = async (blob, name, from) => {
    let rows = T.sizes.has(blob.size) ? T.byMd5.get(md5(new Uint8Array(await blob.arrayBuffer()))) : null;
    if (!rows) { const r = T.byName.get(name.split('/').pop().toLowerCase()); if (r) rows = [r]; }
    if (!rows) return false;
    for (const r of rows) hits.push({ blob, path: r.path, sys: r.sys, from });
    return true;
  };
  for (let i = 0; i < list.length; i++) {
    const { file, path } = list[i];
    if (progress) progress(i, list.length);
    let found = await look(file, path, path).catch(() => false);
    if (!found && /\.zip$/i.test(path)) {
      for (const en of await zipEntries(file).catch(() => [])) {
        if (en.flags & 1 || en.name.endsWith('/')) continue;
        if (!T.sizes.has(en.usize) && !T.byName.has(en.name.split('/').pop().toLowerCase())) continue;
        const data = await zipRead(file, en).catch(() => null);
        if (data && await look(new Blob([data]), en.name, path + ' › ' + en.name)) found = true;
      }
    }
    if (!found) rest.push(list[i]);
  }
  return { hits, rest };
}
/* the picker's files, or [] when it is closed without picking */
function pickFor(input) {
  return new Promise(ok => {
    let over = false;
    const done = () => {
      if (over) return;
      over = true;
      input.removeEventListener('change', done);
      input.removeEventListener('cancel', done);
      const l = picked(input);
      input.value = '';
      ok(l);
    };
    input.addEventListener('change', done);
    input.addEventListener('cancel', done);
    /* browsers without the cancel event: back on the page with nothing picked */
    window.addEventListener('focus', () => setTimeout(() => { if (!input.files.length) done(); }, 1500), { once: true });
    input.click();
  });
}
const sysName = id => (info.systems.find(s => s.id === id) || { name: id }).name;
let biosBusy = false;
async function getMyBios(pick) {
  if (biosBusy) return;
  biosBusy = true;
  const res = $('bios-result');
  const say = h => { res.hidden = false; res.innerHTML = h; };
  try {
    if (!info) await loadInfo();
    st = 'internal';
    $('st').value = st;
    dir = 'bios';
    renderNav();
    loadFiles();
    say('Setting up the free BIOS files… then pick where your other BIOS files are.');
    const freeP = api('/api/bios/free', { method: 'POST' }).catch(() => '');
    const list = (await pick).filter(x => keep(x.path));
    const free = String(await freeP).split('\n').filter(Boolean).map(l => l.split(' ')[0]);
    const out = [];
    if (free.includes('msx')) out.push('<p><span class="b-ok">✓</span> MSX: the free C-BIOS is set up, so cartridge games start without real MSX ROMs.</p>');
    let added = [], already = 0, notHere = [];
    if (list.length) {
      const { hits } = await findBios(list, (i, n) => say(`Looking through your files… ${i + 1} of ${n}`));
      const onDevice = new Set((await api('/api/files?' + qs({ st: 'internal', dir: 'bios' })).catch(() => [])).map(f => f.name.toLowerCase()));
      const seen = new Set();
      for (const h of hits) {
        const key = h.path.toLowerCase();
        if (seen.has(key)) continue;
        seen.add(key);
        if (!h.sys.some(id => info.systems.some(s => s.id === id))) { notHere.push(h); continue; }
        if (onDevice.has(key)) { already++; continue; }
        say(`Sending ${esc(h.path)}…`);
        if (await upload('/api/upload?' + qs({ st: 'internal', dir: 'bios', name: h.path }), h.blob, $('queue'), h.path)) added.push(h);
      }
      if (added.length) out.push(`<p><span class="b-ok">✓</span> Added ${added.length} BIOS file${added.length === 1 ? '' : 's'}:</p><ul>` +
        added.map(h => `<li><code>${esc(h.path.replace(/^dc\//, ''))}</code> for ${esc(h.sys.filter(id => info.systems.some(s => s.id === id)).map(sysName).join(', '))} <span class="dim small">from ${esc(h.from)}</span></li>`).join('') + '</ul>');
      else out.push(`<p>No new BIOS files in the ${list.length} file${list.length === 1 ? '' : 's'} you picked${already ? '' : ' that this device can use'}.</p>`);
      if (already) out.push(`<p class="dim small">${already} you picked ${already === 1 ? 'was' : 'were'} already on the device.</p>`);
      if (notHere.length) out.push(`<p class="dim small">Left out ${notHere.length} for consoles this device doesn't run: ${esc(notHere.map(h => h.path.split('/').pop()).join(', '))}.</p>`);
    } else if (!free.length) out.push('<p>No folder picked, and the free BIOS files were already set up.</p>');
    await loadFiles();
    const missing = $('bios-sum').textContent;
    out.push(/^nothing/.test(missing) ? '<p><span class="b-ok">✓</span> Nothing this device needs is missing now.</p>'
      : `<p><b>Still missing:</b> ${esc(missing.split(' · ')[0].replace(/ missing$/, ''))}. Each one is in the list below with a <i>Search</i> button. Got them on another drive or a .zip? Tap <i>Get my BIOS</i> again and pick that.</p>`);
    say(out.join(''));
    $('bios-need').open = true;
  } catch (err) {
    say('Something went wrong: ' + esc(err.message || err));
  } finally {
    biosBusy = false;
  }
}
/* a folder on a computer; loose files on a phone or where folders can't be picked */
const folderPick = () => 'webkitdirectory' in $('bios-pick-dir') && !matchMedia('(pointer: coarse)').matches;
document.querySelectorAll('.bios-get-go').forEach(b => b.addEventListener('click', () => {
  if (biosBusy) return;
  show('files');
  getMyBios(pickFor(folderPick() ? $('bios-pick-dir') : $('bios-pick')));
}));
$('bios-other-pick').textContent = folderPick() ? 'Pick files or a .zip instead' : 'Pick a folder instead';
if (!('webkitdirectory' in $('bios-pick-dir'))) $('bios-other-pick').parentNode.hidden = true;
$('bios-other-pick').addEventListener('click', e => {
  e.preventDefault();
  if (!biosBusy) getMyBios(pickFor(folderPick() ? $('bios-pick') : $('bios-pick-dir')));
});

$('f-table').addEventListener('click', async e => {
  const b = e.target.closest('button[data-n]');
  if (!b || !confirm('Delete ' + b.dataset.n + ' from the device?')) return;
  try { await api('/api/delete?' + qs({ st, dir, name: b.dataset.n }), { method: 'POST' }); toast('Deleted'); }
  catch (err) { toast('Could not delete: ' + err.message); }
  loadFiles();
});

function upload(url, file, queueEl, label) {
  return new Promise(res => {
    const d = document.createElement('div');
    d.className = 'q';
    d.innerHTML = `${esc(label || file.name)} <span class="dim"></span><div class="meter"><i></i></div>`;
    queueEl.appendChild(d);
    const x = new XMLHttpRequest();
    x.open('PUT', url);
    x.upload.onprogress = e => {
      if (!e.lengthComputable) return;
      d.querySelector('i').style.width = (100 * e.loaded / e.total) + '%';
      d.querySelector('span').textContent = Math.floor(100 * e.loaded / e.total) + '%';
    };
    x.onload = () => {
      const ok = x.status === 200;
      d.querySelector('span').textContent = ok ? 'done' : 'failed: ' + x.responseText;
      if (ok) setTimeout(() => d.remove(), 2500);
      res(ok);
    };
    x.onerror = () => { d.querySelector('span').textContent = 'failed (connection lost)'; res(false); };
    x.send(file);
  });
}
/* Dropped or picked files as [{ file, path }]. A dropped folder is walked, so
   path keeps its folders ("Album/01 Intro.mp3"); the device makes them. */
const JUNK = /^(\.|thumbs\.db$|desktop\.ini$)/i;   /* .DS_Store, ._x, .git/, Windows extras */
const keep = p => p.split('/').every(c => c && !JUNK.test(c));
const MAX_FOLDERS = 8;                             /* the device's limit (MAXDEPTH in web.c) */
function dropped(e) {
  /* entries must be taken now: the list is emptied once the event is over */
  const ents = [...(e.dataTransfer.items || [])].filter(i => i.kind === 'file')
    .map(i => i.webkitGetAsEntry ? i.webkitGetAsEntry() : null);
  if (!ents.length || ents.some(x => !x))           /* no folder support: plain files only */
    return Promise.resolve([...e.dataTransfer.files].filter(f => f.size || f.type).map(f => ({ file: f, path: f.name })));
  return (async () => {
    const out = [];
    const walk = async (ent, pre) => {
      if (ent.isFile) {
        const f = await new Promise((ok, no) => ent.file(ok, no)).catch(() => null);
        if (f) out.push({ file: f, path: pre + ent.name });
      } else if (ent.isDirectory) {
        const r = ent.createReader();
        for (;;) {                                  /* readEntries hands them out in batches */
          const batch = await new Promise((ok, no) => r.readEntries(ok, no)).catch(() => []);
          if (!batch.length) break;
          for (const c of batch) await walk(c, pre + ent.name + '/');
        }
      }
    };
    for (const x of ents) await walk(x, '');
    return out;
  })();
}
const picked = input => [...input.files].map(f => ({ file: f, path: f.webkitRelativePath || f.name }));
async function sendFiles(list) {
  const junk = list.filter(x => !keep(x.path)).length;
  list = list.filter(x => keep(x.path));
  const deep = list.filter(x => x.path.split('/').length > MAX_FOLDERS + 1);
  list = list.filter(x => x.path.split('/').length <= MAX_FOLDERS + 1);
  if (!list.length && !deep.length) { toast(junk ? 'Only hidden or system files there – nothing to send' : 'Nothing to send – that looked like an empty folder'); return; }
  let ok = 0;
  /* BIOS files: each one Ember knows (by MD5, also inside a .zip) gets the name and
     folder its emulator wants; anything else goes in as it is */
  if (dir === 'bios' && st === 'internal' && list.length) {
    const { hits, rest } = await findBios(list).catch(() => ({ hits: [], rest: list }));
    const seen = new Set();
    for (const h of hits) {
      if (seen.has(h.path.toLowerCase())) continue;
      seen.add(h.path.toLowerCase());
      ok += await upload('/api/upload?' + qs({ st, dir, name: h.path }), h.blob, $('queue'), h.from + ' → ' + h.path);
    }
    list = rest;
  }
  for (const x of list) ok += await upload('/api/upload?' + qs({ st, dir, name: x.path }), x.file, $('queue'), x.path);
  if (ok) toast(`${ok} file${ok === 1 ? '' : 's'} sent – the device picks them up by itself`);
  if (deep.length) toast(`${deep.length} file${deep.length === 1 ? ' was' : 's were'} skipped: more than ${MAX_FOLDERS} folders deep`);
  loadFiles();
  loadInfo();
}
const drop = $('drop');
$('pick').addEventListener('change', e => { sendFiles(picked(e.target)); e.target.value = ''; });
$('pick-dir').addEventListener('change', e => { sendFiles(picked(e.target)); e.target.value = ''; });
$('pick-dir-go').addEventListener('click', () => $('pick-dir').click());
if (!('webkitdirectory' in $('pick-dir'))) $('pick-dir-go').hidden = true;
/* a drop zone: highlight while something is over it, hand the files to send() */
function dropZone(d, input, send) {
  d.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); input.click(); } });
  d.addEventListener('dragover', e => { e.preventDefault(); e.dataTransfer.dropEffect = 'copy'; d.classList.add('over'); });
  d.addEventListener('dragleave', e => { if (!d.contains(e.relatedTarget)) d.classList.remove('over'); });
  d.addEventListener('drop', async e => { e.preventDefault(); e.stopPropagation(); d.classList.remove('over'); send(await dropped(e)); });
}
dropZone(drop, $('pick'), sendFiles);
/* a drop that misses the box must not open the file in place of this page */
window.addEventListener('dragover', e => e.preventDefault());
window.addEventListener('drop', e => { e.preventDefault(); if ([...(e.dataTransfer.types || [])].includes('Files')) toast('Drop it on the dashed box'); });

let artTimer;
async function pollArt() {
  clearTimeout(artTimer);
  let s = 'idle';
  try { s = await api('/api/boxart'); } catch { }
  let m;
  if ((m = /^running (\d+)\/(\d+) (\d+)/.exec(s))) {
    $('art-status').textContent = `Working… ${m[1]} of ${m[2]} games checked, ${m[3]} with art`;
    $('art-go').disabled = true;
    artTimer = setTimeout(pollArt, 2000);
  } else {
    if ((m = /^done (\d+)\/(\d+) (\d+)/.exec(s))) $('art-status').textContent = `Last run: art for ${m[3]} of ${m[2]} games that needed it.`;
    $('art-go').disabled = false;
  }
}
$('art-go').addEventListener('click', async () => {
  await api('/api/boxart', { method: 'POST' });
  toast('Box art download started');
  setTimeout(pollArt, 800);
});
loaders.files = async () => { await loadInfo(); loadFiles(); pollArt(); };

/* ---------- update ---------- */
let updTimer;
const STATES = {
  idle: ['', ''],
  received: ['Update received – checking it…', ''],
  'unpack 1': ['Unpacking boot files…', ''],
  'unpack 2': ['Unpacking the system (about a minute)…', ''],
  check: ['Verifying checksums…', ''],
};
async function loadUpdate() {
  clearTimeout(updTimer);
  let u;
  try { u = await api('/api/update'); } catch { return; }
  $('u-installed').textContent = u.installed || '–';
  const el = $('u-state');
  const s = u.state || 'idle';
  let busy = false;
  el.className = 'state';
  if (s.startsWith('ready')) {
    el.classList.add('ready');
    el.innerHTML = `<b>Ember OS ${esc(s.slice(6))} is ready to install.</b><br>On the device: <b>Settings › Update EmberOS</b>, then press <b>A</b>. It restarts by itself in about a minute; your games and saves are kept.`;
  } else if (s.startsWith('error')) {
    el.classList.add('error');
    el.textContent = 'The update could not be used: ' + s.slice(6);
  } else if (s.startsWith('download')) {
    busy = true;
    el.textContent = 'Downloading ' + s.slice(9) + '…';
  } else {
    busy = !!STATES[s] && s !== 'idle';
    el.textContent = STATES[s] ? STATES[s][0] : s;
  }
  $('upd-dot').hidden = !s.startsWith('ready');
  if (!u.repo) {
    $('u-online-text').textContent = 'Online updates are not set up in this build yet. You can still install from files below.';
    $('u-check').disabled = true;
  } else if (u.online) showOnline(u.online);
  if (busy) updTimer = setTimeout(loadUpdate, 1500);
}
function showOnline(o) {
  if (o.error) { $('u-online-text').textContent = o.error; $('u-fetch').hidden = true; return; }
  $('u-online-text').textContent = o.newer ? `Ember OS ${o.version} is available (${o.name || o.tag}).` : `You're up to date (latest: ${o.version}).`;
  $('u-fetch').hidden = !o.newer;
}
$('u-check').addEventListener('click', async () => {
  $('u-check').disabled = true;
  $('u-online-text').textContent = 'Checking…';
  try { showOnline(await api('/api/update/check', { method: 'POST' })); } catch (e) { $('u-online-text').textContent = 'Check failed: ' + e.message; }
  $('u-check').disabled = false;
});
$('u-fetch').addEventListener('click', async () => {
  await api('/api/update/fetch', { method: 'POST' });
  $('u-fetch').hidden = true;
  toast('Downloading on the device…');
  setTimeout(loadUpdate, 800);
});
$('u-files').addEventListener('change', async e => {
  const picked = [...e.target.files];
  e.target.value = '';
  const want = ['manifest', 'boot.vfat.gz', 'rootfs.ext4.gz'];
  const byName = {};
  for (const f of picked) for (const w of want) if (f.name === w || f.name.endsWith('.' + w)) byName[w] = f;
  const missing = want.filter(w => !byName[w]);
  if (missing.length) { toast('Missing: ' + missing.join(', ')); return; }
  for (const w of want) if (!await upload('/api/update?' + qs({ name: w }), byName[w], $('u-queue'))) return;
  await api('/api/update-done', { method: 'POST' });
  toast('Sent – the device is checking it');
  setTimeout(loadUpdate, 800);
});
loaders.update = loadUpdate;

/* ---------- settings ---------- */
const THEME_COLORS = ['#ff7a30', '#40aaff', '#62cc70', '#b278ff', '#ff6392', '#f0c430', '#e1e1e1', '#eb641e'];
const TIMEZONES = ['Etc/UTC', 'Pacific/Honolulu', 'America/Anchorage', 'America/Los_Angeles', 'America/Denver', 'America/Phoenix',
  'America/Chicago', 'America/Mexico_City', 'America/New_York', 'America/Toronto', 'America/Bogota', 'America/Halifax',
  'America/Santiago', 'America/Sao_Paulo', 'America/Argentina/Buenos_Aires', 'Atlantic/Azores', 'Europe/London', 'Europe/Lisbon',
  'Europe/Paris', 'Europe/Berlin', 'Europe/Madrid', 'Europe/Rome', 'Africa/Lagos', 'Africa/Cairo', 'Africa/Johannesburg',
  'Europe/Athens', 'Europe/Helsinki', 'Europe/Istanbul', 'Europe/Moscow', 'Africa/Nairobi', 'Asia/Dubai', 'Asia/Karachi',
  'Asia/Kolkata', 'Asia/Dhaka', 'Asia/Bangkok', 'Asia/Jakarta', 'Asia/Manila', 'Asia/Singapore', 'Asia/Hong_Kong',
  'Asia/Shanghai', 'Asia/Taipei', 'Australia/Perth', 'Asia/Seoul', 'Asia/Tokyo', 'Australia/Adelaide', 'Australia/Brisbane',
  'Australia/Sydney', 'Pacific/Guam', 'Pacific/Auckland'];

async function setSetting(key, value, quiet) {
  try { await api('/api/settings?' + qs({ key, value }), { method: 'POST' }); if (!quiet) toast('Saved'); return true; }
  catch { toast('Could not save that setting'); return false; }
}
let settingsLoaded = false;
async function loadSettings() {
  let s;
  try { s = await api('/api/settings'); } catch { return; }
  const group = from => s.themes.filter(t => (t.from || '') === from);
  const sw = t => {
    const acc = t.accent || THEME_COLORS[s.themes.indexOf(t)] || '#888', bg = t.bg || '#222';
    return `<button class="swatch" role="radio" aria-checked="${t.name === s.theme}" data-name="${esc(t.name)}">`
      + `<span style="background:linear-gradient(135deg, ${esc(bg)} 50%, ${esc(acc)} 50%)"></span>${esc(t.name)}</button>`;
  };
  const sect = (title, list) => list.length ? `<p class="dim small swatch-h">${title}</p><div class="swatches">${list.map(sw).join('')}</div>` : '';
  $('themes').innerHTML = sect('EmberOS', group('')) + sect('Your themes', group('EmberOS')) + sect('From RetroArch', group('RetroArch'));
  $('s-gmenu').value = String(s.game_menu ?? 0);
  if (!settingsLoaded) {
    $('s-tz').innerHTML = TIMEZONES.map(z => `<option value="${z}">${z === 'Etc/UTC' ? 'UTC' : z.split('/').pop().replace(/_/g, ' ') + ' (' + z.split('/')[0] + ')'}</option>`).join('');
  }
  $('s-tz').value = s.timezone;
  $('s-limit').value = String(s.charge_limit);
  $('s-dpad').value = String(s.dpad_filter ?? 0);
  if ($('s-rumble')) $('s-rumble').value = String(s.rumble ?? 0);
  if (document.activeElement !== $('s-nick')) $('s-nick').value = s.netplay_name || '';
  document.querySelectorAll('[data-home]').forEach(c => { c.checked = s[c.dataset.home] !== false; });
  $('s-bypass').value = String(s.charge_bypass ?? 0);
  $('s-filter').value = String(s.filter ?? 0);
  $('s-perf').value = String(s.perf_mode ?? 3);
  $('s-sleepoff').value = String(s.sleep_poweroff ?? 60);
  $('s-lang').value = s.language || 'en';
  $('s-sync').checked = !!s.save_sync;
  $('sync-info').innerHTML = s.save_sync
    ? `Open <a href="http://${location.hostname}:8384" target="_blank" rel="noopener">the device's sync page</a> (login under Settings › About on the device) and add your computer. The shared folder is "EmberOS saves".`
    : $('sync-info').innerHTML;
  $('s-vol').value = s.volume; $('v-vol').textContent = s.volume + '%';
  $('s-br').value = s.brightness; $('v-br').textContent = s.brightness + '%';
  $('s-ra').checked = s.ra_enabled;
  $('s-ra-hc').checked = s.ra_hardcore;
  $('s-ra-user').value = s.ra_user;
  $('s-ra-status').textContent = s.ra_signed_in ? 'Signed in' : s.ra_user ? 'Signs in at the next game' : '';
  settingsLoaded = true;
}
$('themes').addEventListener('click', async e => {
  const b = e.target.closest('.swatch');
  if (!b) return;
  if (await setSetting('theme', b.dataset.name, true)) {
    document.querySelectorAll('.swatch').forEach(x => x.setAttribute('aria-checked', x === b));
    toast('Theme changed on the device');
  }
});
$('s-tz').addEventListener('change', e => setSetting('timezone', e.target.value));
$('s-gmenu').addEventListener('change', e => setSetting('game_menu', e.target.value));
$('s-limit').addEventListener('change', e => setSetting('charge_limit', e.target.value));
$('s-dpad').addEventListener('change', e => setSetting('dpad_filter', e.target.value));
if ($('s-rumble')) $('s-rumble').addEventListener('change', e => setSetting('rumble', e.target.value));
$('s-nick').addEventListener('change', e => setSetting('netplay_name', e.target.value.trim()));
document.querySelectorAll('[data-home]').forEach(c =>
  c.addEventListener('change', () => setSetting(c.dataset.home, c.checked ? '1' : '0')));
$('s-bypass').addEventListener('change', e => setSetting('charge_bypass', e.target.value));
$('s-filter').addEventListener('change', e => setSetting('filter', e.target.value));
$('s-perf').addEventListener('change', e => setSetting('perf_mode', e.target.value));
$('s-sleepoff').addEventListener('change', e => setSetting('sleep_poweroff', e.target.value));
$('s-lang').addEventListener('change', e => setSetting('language', e.target.value));
$('s-sync').addEventListener('change', async e => { await setSetting('save_sync', e.target.checked ? '1' : '0'); setTimeout(loadSettings, 1500); });
for (const [id, key, label] of [['s-vol', 'volume', 'v-vol'], ['s-br', 'brightness', 'v-br']]) {
  let t;
  $(id).addEventListener('input', e => {
    $(label).textContent = e.target.value + '%';
    clearTimeout(t);
    t = setTimeout(() => setSetting(key, e.target.value, true), 120);
  });
}
$('s-ra').addEventListener('change', e => setSetting('ra_enabled', e.target.checked));
$('s-ra-hc').addEventListener('change', e => setSetting('ra_hardcore', e.target.checked));
$('s-ra-save').addEventListener('click', async () => {
  const u = $('s-ra-user').value.trim(), p = $('s-ra-pass').value;
  if (!u) { toast('Enter your username'); return; }
  let ok = await setSetting('ra_user', u, true);
  if (ok && p) ok = await setSetting('ra_pass', p, true);
  if (ok && !$('s-ra').checked) { $('s-ra').checked = true; await setSetting('ra_enabled', true, true); }
  if (ok) { $('s-ra-pass').value = ''; toast('Login saved – you sign in at the next game'); loadSettings(); }
});
loaders.settings = loadSettings;

/* ---------- help / diagnostics ---------- */
let report = '';
async function runDiag(id, url, busy, again) {
  const b = $(id);
  b.disabled = true;
  b.textContent = busy;
  try { report = await api(url); } catch (e) { report = 'Could not run diagnostics: ' + e.message; }
  $('d-out').textContent = report;
  $('d-out').hidden = false;
  $('d-copy').disabled = $('d-save').disabled = !report;
  b.disabled = false;
  b.textContent = again;
}
$('d-run').addEventListener('click', () => runDiag('d-run', '/diag', 'Running…', 'Run again'));
$('d-share').addEventListener('click', () => runDiag('d-share', '/diag/share', 'Collecting…', 'Report for sharing'));
$('d-copy').addEventListener('click', async () => {
  try { await navigator.clipboard.writeText(report); toast('Report copied'); }
  catch {
    const r = document.createRange(); r.selectNodeContents($('d-out'));
    const sel = getSelection(); sel.removeAllRanges(); sel.addRange(r);
    toast('Selected – press Ctrl+C to copy');
  }
});
$('d-save').addEventListener('click', () => {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([report], { type: 'text/plain' }));
  a.download = 'emberos-diagnostics-' + new Date().toISOString().slice(0, 16).replace(/[:T]/g, '-') + '.txt';
  a.click();
  URL.revokeObjectURL(a.href);
});

/* ---------- start ---------- */

// ---- charge history (ember-hwd logs time,percent,plugged,charging every 5 minutes) ----
let hist = [], histRange = 86400;
async function loadHistory() {
  let t = '';
  try { const r = await fetch('/api/battery-history'); if (r.ok) t = await r.text(); } catch { return; }
  hist = t.trim().split('\n').map(l => l.split(',').map(Number)).filter(r => r.length >= 4 && r[0] > 0 && r[1] >= 0);
  drawHistory();
}
const NS = 'http://www.w3.org/2000/svg';
const el = (tag, attrs, parent) => { const e = document.createElementNS(NS, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); parent && parent.appendChild(e); return e; };
function histWhen(t, long) {
  const d = new Date(t * 1000), hm = d.toLocaleTimeString([], { hour: 'numeric', minute: '2-digit' });
  if (!long && histRange <= 86400) return hm;
  return d.toLocaleDateString([], { weekday: 'short', month: 'short', day: 'numeric' }) + (long ? ' ' + hm : '');
}
function histState(r) { return r[3] ? 'charging' : r[2] ? 'plugged in, not charging' : 'on battery'; }
function drawHistory() {
  const svg = $('hist'), W = Math.max(300, svg.clientWidth || 600), H = 200;
  const L = 36, R = 10, T = 10, B = 24, now = Date.now() / 1000, t0 = now - histRange;
  svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
  svg.innerHTML = '';
  const rows = hist.filter(r => r[0] >= t0 - 600);
  const x = t => L + (t - t0) / histRange * (W - L - R), y = p => T + (100 - p) / 100 * (H - T - B);
  // recessive grid + axis labels
  for (const p of [0, 25, 50, 75, 100]) {
    el('line', { x1: L, x2: W - R, y1: y(p), y2: y(p), class: 'h-grid' }, svg);
    el('text', { x: L - 6, y: y(p) + 4, class: 'h-ax', 'text-anchor': 'end' }, svg).textContent = p + '%';
  }
  const step = histRange <= 28800 ? 2 * 3600 : histRange <= 57600 ? 4 * 3600 : histRange <= 86400 ? 6 * 3600
    : histRange <= 604800 ? 86400 : histRange <= 2592000 ? 5 * 86400 : histRange <= 5184000 ? 10 * 86400 : 15 * 86400;
  const first = new Date(t0 * 1000); first.setMinutes(0, 0, 0);
  if (step >= 86400) first.setHours(0);
  else { const h = step / 3600; first.setHours(Math.ceil(first.getHours() / h) * h); }
  for (let t = first.getTime() / 1000; t < now; t += step) {
    if (t < t0) continue;
    const edge = x(t) > W - R - 40 ? 'end' : x(t) < L + 30 ? 'start' : 'middle';   // near an edge: kept inside
    el('text', { x: edge === 'end' ? W - R : x(t), y: H - 6, class: 'h-ax', 'text-anchor': edge }, svg).textContent = histWhen(t);
  }
  if (!rows.length) {
    el('text', { x: W / 2, y: H / 2, class: 'h-ax', 'text-anchor': 'middle' }, svg).textContent =
      'No history yet: the device notes its battery every 5 minutes while it is on.';
    $('hist-sum').textContent = ''; $('hist-table').innerHTML = '';
    return;
  }
  // plugged-in periods behind the line
  for (let i = 0; i < rows.length; i++) {
    if (!rows[i][2]) continue;
    const start = Math.max(rows[i][0], t0);
    while (i + 1 < rows.length && rows[i + 1][2] && rows[i + 1][0] - rows[i][0] < 1200) i++;
    const nx = rows[i + 1], end = nx && nx[0] - rows[i][0] < 1200 ? nx[0] : Math.min(rows[i][0] + 300, now);
    el('rect', { x: x(start), y: T, width: Math.max(1, x(end) - x(start)), height: H - T - B, class: 'h-plug' }, svg);
  }
  // the line, broken where the device was off or asleep (no reading for 20 min)
  let d = '';
  rows.forEach((r, i) => { d += (i && r[0] - rows[i - 1][0] < 1200 ? 'L' : 'M') + x(Math.max(r[0], t0)).toFixed(1) + ',' + y(r[1]).toFixed(1); });
  el('path', { d, class: 'h-line' }, svg);
  const last = rows[rows.length - 1];
  el('circle', { cx: x(last[0]), cy: y(last[1]), r: 4, class: 'h-dot' }, svg);
  // hover: crosshair + tooltip on the nearest reading
  const cross = el('line', { y1: T, y2: H - B, class: 'h-cross', visibility: 'hidden' }, svg);
  const dot = el('circle', { r: 4, class: 'h-dot', visibility: 'hidden' }, svg);
  const tip = $('hist-tip');
  const hit = el('rect', { x: L, y: 0, width: W - L - R, height: H, fill: 'transparent' }, svg);
  const move = ev => {
    const box = svg.getBoundingClientRect(), px = (ev.clientX - box.left) * W / box.width;
    const t = t0 + (px - L) / (W - L - R) * histRange;
    let best = rows[0];
    for (const r of rows) if (Math.abs(r[0] - t) < Math.abs(best[0] - t)) best = r;
    cross.setAttribute('x1', x(best[0])); cross.setAttribute('x2', x(best[0]));
    dot.setAttribute('cx', x(best[0])); dot.setAttribute('cy', y(best[1]));
    cross.setAttribute('visibility', 'visible'); dot.setAttribute('visibility', 'visible');
    tip.innerHTML = `<b>${best[1]}%</b> ${esc(histState(best))}<br><span class="dim">${esc(histWhen(best[0], true))}</span>`;
    tip.hidden = false;
    const left = x(best[0]) / W * box.width;
    tip.style.left = Math.min(box.width - tip.offsetWidth, Math.max(0, left - tip.offsetWidth / 2)) + 'px';
  };
  hit.addEventListener('pointermove', move);
  hit.addEventListener('pointerleave', () => { tip.hidden = true; cross.setAttribute('visibility', 'hidden'); dot.setAttribute('visibility', 'hidden'); });
  // summary: how much time on the charger, lowest point
  let plugged = 0, span = 0, low = 101;
  rows.forEach((r, i) => { const nx = rows[i + 1]; const dt = nx && nx[0] - r[0] < 1200 ? nx[0] - r[0] : 0; span += dt; if (r[2]) plugged += dt; low = Math.min(low, r[1]); });
  $('hist-sum').textContent = `Now ${last[1]}%, ${histState(last)} · lowest ${low}% · plugged in ${span ? Math.round(plugged / span * 100) : 0}% of the time`;
  // table view: every reading up to 24 h, one an hour up to 7 days, then one every 6 hours
  const per = histRange <= 86400 ? 0 : histRange <= 604800 ? 3600 : 6 * 3600, out = [];
  let lastT = -1e12;
  for (let i = rows.length - 1; i >= 0 && out.length < 400; i--) if (lastT - rows[i][0] >= per || out.length === 0) { out.push(rows[i]); lastT = rows[i][0]; }
  $('hist-table').innerHTML = '<tr><th>Time</th><th>Battery</th><th>State</th></tr>' +
    out.map(r => `<tr><td>${esc(histWhen(r[0], true))}</td><td>${r[1]}%</td><td>${esc(histState(r))}</td></tr>`).join('');
}
document.querySelector('#c-hist .seg').addEventListener('click', e => {
  const b = e.target.closest('button'); if (!b) return;
  histRange = +b.dataset.range;
  document.querySelectorAll('#c-hist .seg button').forEach(x => x.classList.toggle('on', x === b));
  drawHistory();
});
window.addEventListener('resize', () => { if (hist.length) drawHistory(); });

/* ---------- photos: ROMS/photos, made 1920 pixels at most on the way ---------- */
const PH = { st: 'internal', dir: 'photos' };
async function shrink(file) {
  /* the browser decodes it (iPhone HEIC too, in Safari) and writes a JPEG */
  try {
    const bmp = await createImageBitmap(file, { imageOrientation: 'from-image' });
    const k = Math.min(1, 1920 / Math.max(bmp.width, bmp.height));
    const c = document.createElement('canvas');
    c.width = Math.round(bmp.width * k); c.height = Math.round(bmp.height * k);
    c.getContext('2d').drawImage(bmp, 0, 0, c.width, c.height);
    const blob = await new Promise(r => c.toBlob(r, 'image/jpeg', 0.88));
    if (blob) return new File([blob], file.name.replace(/\.[^.]+$/, '') + '.jpg', { type: 'image/jpeg' });
  } catch { /* not decodable here: send it as it is if the device can show it */ }
  return /\.(jpe?g|png|webp|bmp|gif)$/i.test(file.name) ? file : null;
}
async function loadPhotos() {
  let list = [];
  try { list = await api('/api/files?' + qs(PH)); } catch { list = []; }
  list = list.filter(f => /\.(jpe?g|png|webp|bmp|gif)$/i.test(f.name)).sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
  $('ph-sum').textContent = list.length ? `${list.length} photo${list.length === 1 ? '' : 's'}, ${fmtBytes(list.reduce((a, f) => a + f.size, 0))} - shown by the Photos app and the photo frame` : 'No photos yet. They show in the Photos app and the photo frame on the device.';
  $('ph-grid').innerHTML = list.map(f => `<figure><img loading="lazy" alt="" src="/api/download?${qs({ ...PH, name: f.name })}"><button data-n="${esc(f.name)}">Delete</button></figure>`).join('');
}
async function sendPhotos(files) {
  let ok = 0, skipped = 0;
  for (const f of files) {
    const s = await shrink(f);
    if (!s) { skipped++; continue; }
    ok += await upload('/api/upload?' + qs({ ...PH, name: s.name }), s, $('ph-queue'));
  }
  if (ok) toast(`${ok} photo${ok === 1 ? '' : 's'} added`);
  if (skipped) toast(`${skipped} file${skipped === 1 ? '' : 's'} could not be read as a photo here - try another browser`);
  loadPhotos();
}
$('ph-add').addEventListener('click', () => $('ph-pick').click());
$('ph-pick').addEventListener('change', e => { sendPhotos([...e.target.files]); e.target.value = ''; });
/* photos sit side by side on the device: a dropped folder's pictures go in flat */
dropZone($('ph-drop'), $('ph-pick'), list => sendPhotos(list.filter(x => keep(x.path)).map(x => x.file)
  .filter(f => f.type.startsWith('image/') || /\.(heic|heif|jpe?g|png|webp|bmp|gif)$/i.test(f.name))));
$('ph-grid').addEventListener('click', async e => {
  const b = e.target.closest('button[data-n]');
  if (!b || !confirm('Delete this photo from the device?')) return;
  try { await api('/api/delete?' + qs({ ...PH, name: b.dataset.n }), { method: 'POST' }); toast('Deleted'); } catch (err) { toast('Could not delete: ' + err.message); }
  loadPhotos();
});
loaders.photos = loadPhotos;

/* ---------- videos and music: the videos and music folders of either card, as they are ----------
   ext: what the device's players open (VD_EXT and MU_EXT in launcher/src/media.h);
   also: files that belong with them (an album's cover, playlists) */
const MEDIA = {
  videos: { one: 'video', many: 'videos', ext: /\.(mp4|mkv|avi|webm|mov|m4v|mpe?g|wmv|flv|3gp|ts)$/i, also: null },
  music: { one: 'song', many: 'songs', ext: /\.(mp3|ogg|flac|m4a|opus|wav|aac|wma)$/i, also: /\.(m3u8?|radio|jpe?g|png)$/i },
};
document.querySelectorAll('[data-media]').forEach(card => {
  const folder = card.dataset.media, M = MEDIA[folder], at = { st: 'internal', dir: folder };
  const el = s => card.querySelector(s), input = el('input');
  const count = n => `${n} ${n === 1 ? M.one : M.many}`;
  let sending = Promise.resolve();
  const pick = el('.md-card');
  try { at.st = localStorage.getItem('card-' + folder) || at.st; } catch { }
  pick.addEventListener('change', () => {
    at.st = pick.value;
    try { localStorage.setItem('card-' + folder, at.st); } catch { }
    M.load();
  });
  M.load = async () => {
    let list = [], free = '';
    try {
      const cards = (await api('/api/info')).storage;
      if (!cards.find(s => s.id === at.st)) at.st = 'internal';
      pick.innerHTML = cardOptions(cards);
      pick.value = at.st;
      pick.parentElement.hidden = cards.length < 2;
      free = fmtBytes(cards.find(s => s.id === at.st).free) + ' free on the card';
    } catch { }
    const shown = at.st;
    try { list = await api('/api/files?' + qs(at)); } catch { }
    if (shown !== at.st) return;          /* another card was picked meanwhile */
    list = list.filter(f => M.ext.test(f.name)).sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
    el('.md-sum').textContent = [list.length ? `${count(list.length)}, ${fmtBytes(list.reduce((a, f) => a + f.size, 0))}` : `No ${M.many} yet`, free].filter(Boolean).join(' · ');
    el('tbody').innerHTML = list.slice(0, 500).map(f => `<tr><td class="n">${esc(f.name)}</td><td class="s">${fmtBytes(f.size)}</td>
      <td class="a"><a href="/api/download?${qs({ ...at, name: f.name })}" download>Download</a><button type="button" data-n="${esc(f.name)}">Delete</button></td></tr>`).join('')
      + (list.length > 500 ? `<tr><td class="s" colspan="3">… ${list.length - 500} more in Games &amp; files</td></tr>` : '');
  };
  const send = async (list, to) => {
    list = list.filter(x => keep(x.path));
    const good = list.filter(x => (M.ext.test(x.path) || (M.also && M.also.test(x.path))) && x.path.split('/').length <= MAX_FOLDERS + 1);
    const skipped = list.length - good.length;
    if (!good.length) { toast(`Nothing there the device can play as ${folder}`); return; }
    let ok = 0;
    for (const x of good) ok += await upload('/api/upload?' + qs({ ...to, name: x.path }), x.file, el('.md-queue'), x.path);
    if (ok) toast(`${ok} file${ok === 1 ? '' : 's'} sent${skipped ? `, ${skipped} skipped (not ${folder})` : ''}`);
    M.load();
  };
  /* more files picked while some are on their way wait their turn */
  const queue = list => { const to = { ...at }; sending = sending.then(() => send(list, to)).catch(err => toast('Could not send: ' + err.message)); };
  el('.md-add').addEventListener('click', () => input.click());
  input.addEventListener('change', () => { queue(picked(input)); input.value = ''; });
  dropZone(el('.drop'), input, queue);
  el('tbody').addEventListener('click', async e => {
    const b = e.target.closest('button[data-n]');
    if (!b || !confirm('Delete ' + b.dataset.n + ' from the device?')) return;
    try { await api('/api/delete?' + qs({ ...at, name: b.dataset.n }), { method: 'POST' }); toast('Deleted'); } catch (err) { toast('Could not delete: ' + err.message); }
    M.load();
  });
});
loaders.media = () => Object.values(MEDIA).forEach(M => M.load());

/* ---------- calendar: ROMS/calendar/family.ics (the device's own format,
   iCalendar) and links.txt for other calendars ---------- */
const CAL = { st: 'internal', dir: 'calendar' };
const CCOL = ['#ff7a30', '#50a0ff', '#5ac878', '#e65aaa', '#fac83c', '#a078ff', '#3cc8d2', '#eb5050'];
const CCOLN = ['Orange', 'Blue', 'Green', 'Pink', 'Yellow', 'Purple', 'Teal', 'Red'];
let calEvents = [], calMonth = new Date(), calEdit = null, calLinks = [];
calMonth.setDate(1);
$('ce-color').innerHTML = CCOLN.map((n, i) => `<option value="${i}">${n}</option>`).join('');

const pad2 = n => String(n).padStart(2, '0');
const dayKey = d => `${d.getFullYear()}-${pad2(d.getMonth() + 1)}-${pad2(d.getDate())}`;
function icsDate(v, params) {
  const m = /^(\d{4})(\d{2})(\d{2})(?:T(\d{2})(\d{2})(\d{2})(Z)?)?/.exec(v);
  if (!m) return null;
  if (!m[4]) return { d: new Date(+m[1], m[2] - 1, +m[3]), allday: true };
  if (m[7]) return { d: new Date(Date.UTC(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +m[6])), allday: false };
  return { d: new Date(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +m[6]), allday: false };   /* local (TZID taken as here) */
}
const unesc = s => s.replace(/\\n/gi, ' ').replace(/\\([,;\\])/g, '$1');
const escI = s => String(s).replace(/([,;\\])/g, '\\$1').replace(/\n/g, ' ');
function parseIcs(text) {
  const lines = text.replace(/\r\n[ \t]/g, '').replace(/\n[ \t]/g, '').split(/\r?\n/);
  const out = [];
  let e = null;
  for (const l of lines) {
    const i = l.indexOf(':');
    if (i < 0) continue;
    const [name, ...params] = l.slice(0, i).split(';'), v = l.slice(i + 1);
    if (name === 'BEGIN' && v === 'VEVENT') e = { uid: '', title: '', where: '', notes: '', color: 0, rrule: '', exdate: [], extra: [] };
    else if (name === 'END' && v === 'VEVENT' && e) { if (e.start) { if (!e.end) e.end = new Date(e.start.getTime() + (e.allday ? 864e5 : 36e5)); out.push(e); } e = null; }
    else if (e) {
      if (name === 'UID') e.uid = v;
      else if (name === 'SUMMARY') e.title = unesc(v);
      else if (name === 'LOCATION') e.where = unesc(v);
      else if (name === 'DESCRIPTION') e.notes = unesc(v);
      else if (name === 'DTSTART') { const t = icsDate(v, params); if (t) { e.start = t.d; e.allday = t.allday; } }
      else if (name === 'DTEND') { const t = icsDate(v, params); if (t) e.end = t.d; }
      else if (name === 'RRULE') e.rrule = v;
      else if (name === 'EXDATE') e.exdate.push(l);
      else if (name === 'X-EMBER-COLOR') e.color = (+v) & 7;
    }
  }
  return out;
}
function icsTime(name, d, allday) {
  if (allday) return `${name};VALUE=DATE:${d.getFullYear()}${pad2(d.getMonth() + 1)}${pad2(d.getDate())}`;
  return `${name}:${d.getUTCFullYear()}${pad2(d.getUTCMonth() + 1)}${pad2(d.getUTCDate())}T${pad2(d.getUTCHours())}${pad2(d.getUTCMinutes())}${pad2(d.getUTCSeconds())}Z`;
}
function writeIcs() {
  const L = ['BEGIN:VCALENDAR', 'VERSION:2.0', 'PRODID:-//Ember OS//Calendar//EN', 'X-WR-CALNAME:Family'];
  for (const e of calEvents) {
    L.push('BEGIN:VEVENT', 'UID:' + e.uid, icsTime('DTSTAMP', new Date(), false), icsTime('DTSTART', e.start, e.allday), icsTime('DTEND', e.end, e.allday), 'SUMMARY:' + escI(e.title));
    if (e.where) L.push('LOCATION:' + escI(e.where));
    if (e.notes) L.push('DESCRIPTION:' + escI(e.notes));
    if (e.rrule) L.push('RRULE:' + e.rrule);
    L.push(...e.exdate, 'X-EMBER-COLOR:' + e.color, 'END:VEVENT');
  }
  L.push('END:VCALENDAR');
  return L.join('\r\n') + '\r\n';
}
async function calLoad() {
  try { calEvents = parseIcs(await (await fetch('/api/download?' + qs({ ...CAL, name: 'family.ics' }))).text()); } catch { calEvents = []; }
  try {
    const r = await fetch('/api/download?' + qs({ ...CAL, name: 'links.txt' }));
    calLinks = r.ok ? (await r.text()).split(/\r?\n/).filter(l => l.includes('://') && !l.startsWith('#')).map(l => { const i = l.indexOf(' = '); return i > 0 ? { name: l.slice(0, i), url: l.slice(i + 3) } : { name: 'Linked calendar', url: l.trim() }; }) : [];
  } catch { calLinks = []; }
  calDraw();
  calDrawLinks();
}
async function calSave() {
  const blob = new Blob([writeIcs()], { type: 'text/calendar' });
  const r = await fetch('/api/upload?' + qs({ ...CAL, name: 'family.ics' }), { method: 'PUT', body: blob });
  if (!r.ok) throw new Error(await r.text());
}
/* when an event happens in [a, b): the same repeats the device understands */
function occurrences(e, a, b) {
  const out = [], len = e.end - e.start;
  const ex = new Set(e.exdate.map(l => { const v = l.slice(l.indexOf(':') + 1); const t = icsDate(v); return t ? t.d.getTime() : 0; }));
  if (!e.rrule) { if (e.start < b && e.end > a) out.push(e.start); return out; }
  const r = Object.fromEntries(e.rrule.split(';').map(p => p.split('=')));
  const iv = +(r.INTERVAL || 1), count = +(r.COUNT || 0), until = r.UNTIL ? icsDate(r.UNTIL).d : null;
  const days = r.BYDAY ? r.BYDAY.split(',').map(d => ['SU', 'MO', 'TU', 'WE', 'TH', 'FR', 'SA'].indexOf(d.replace(/[^A-Z]/g, ''))) : null;
  let n = 0;
  for (let k = 0; k < 5000; k++) {
    const s = new Date(e.start);
    if (r.FREQ === 'DAILY') s.setDate(s.getDate() + k * iv);
    else if (r.FREQ === 'WEEKLY') s.setDate(s.getDate() + k * 7 * iv - (days ? s.getDay() : 0));
    else if (r.FREQ === 'MONTHLY') s.setMonth(s.getMonth() + k * iv);
    else if (r.FREQ === 'YEARLY') s.setFullYear(s.getFullYear() + k * iv);
    else break;
    const tries = r.FREQ === 'WEEKLY' && days ? days.slice().sort().map(d => { const x = new Date(s); x.setDate(x.getDate() + d); return x; }) : [s];
    let stop = false;
    for (const t of tries) {
      if (t < e.start) continue;
      if ((until && t >= until) || (count && n >= count) || t >= b) { stop = true; break; }
      n++;
      if (t.getTime() + len > a.getTime() && !ex.has(t.getTime())) out.push(t);
    }
    if (stop) break;
  }
  return out;
}
function calDraw() {
  const y = calMonth.getFullYear(), m = calMonth.getMonth();
  $('cal-month').textContent = calMonth.toLocaleDateString(undefined, { month: 'long', year: 'numeric' });
  const first = new Date(y, m, 1), start = new Date(y, m, 1 - first.getDay()), end = new Date(start); end.setDate(end.getDate() + 42);
  const byDay = {};
  calEvents.forEach((e, i) => occurrences(e, start, end).forEach(s => {
    for (let d = new Date(s.getFullYear(), s.getMonth(), s.getDate()); d < new Date(s.getTime() + Math.max(1, e.end - e.start)); d.setDate(d.getDate() + 1))
      (byDay[dayKey(d)] ||= []).push({ i, s });
  }));
  const today = dayKey(new Date());
  let h = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'].map(d => `<div class="h">${d}</div>`).join('');
  for (let k = 0; k < 42; k++) {
    const d = new Date(start); d.setDate(d.getDate() + k);
    const key = dayKey(d), evs = (byDay[key] || []).sort((p, q) => p.s - q.s);
    h += `<div class="d${d.getMonth() !== m ? ' out' : ''}${key === today ? ' today' : ''}" data-day="${key}"><span class="n">${d.getDate()}</span>` +
      evs.slice(0, 4).map(o => { const e = calEvents[o.i]; const t = e.allday ? '' : o.s.toLocaleTimeString(undefined, { hour: 'numeric', minute: '2-digit' }) + ' ';
        return `<div class="e" data-i="${o.i}" style="background:${CCOL[e.color]}">${esc(t + e.title)}</div>`; }).join('') +
      (evs.length > 4 ? `<div class="dim small">+${evs.length - 4} more</div>` : '') + '</div>';
  }
  $('cal-grid').innerHTML = h;
}
function calDrawLinks() {
  $('cal-links').innerHTML = calLinks.length ? calLinks.map((l, i) => `<div class="lk"><span><b>${esc(l.name)}</b> <span class="dim">${esc(l.url)}</span></span><button class="btn" data-l="${i}">Remove</button></div>`).join('') : '<p class="dim small">None yet.</p>';
}
async function calSaveLinks() {
  const body = '# Ember OS calendar: other calendars, one "Name = link" per line\n' + calLinks.map(l => `${l.name} = ${l.url}`).join('\n') + '\n';
  const r = await fetch('/api/upload?' + qs({ ...CAL, name: 'links.txt' }), { method: 'PUT', body: new Blob([body], { type: 'text/plain' }) });
  if (!r.ok) throw new Error(await r.text());
}
const toTime = d => `${pad2(d.getHours())}:${pad2(d.getMinutes())}`;
function calOpen(i, day) {
  calEdit = i;
  const e = i >= 0 ? calEvents[i] : null;
  const s = e ? e.start : (() => { const d = day ? new Date(day + 'T09:00') : new Date(); if (!day) { d.setHours(d.getHours() + 1, 0, 0, 0); } return d; })();
  const en = e ? e.end : new Date(s.getTime() + 36e5);
  $('cal-form-t').textContent = e ? 'Edit event' : 'Add an event';
  $('ce-title').value = e ? e.title : '';
  $('ce-date').value = dayKey(s);
  $('ce-allday').checked = e ? e.allday : false;
  $('ce-start').value = toTime(s);
  $('ce-end').value = toTime(en);
  $('ce-repeat').value = e && e.rrule ? (/FREQ=(\w+)/.exec(e.rrule) || [])[1] || '' : '';
  $('ce-color').value = e ? e.color : 0;
  $('ce-where').value = e ? e.where : '';
  $('ce-notes').value = e ? e.notes : '';
  $('ce-del').hidden = !e;
  calAllday();
  $('cal-form').hidden = false;
  $('cal-form').scrollIntoView({ behavior: 'smooth' });
  $('ce-title').focus();
}
function calAllday() { document.querySelectorAll('.ce-time').forEach(x => x.hidden = $('ce-allday').checked); }
$('ce-allday').addEventListener('change', calAllday);
$('cal-grid').addEventListener('click', e => {
  const ev = e.target.closest('.e');
  if (ev) { calOpen(+ev.dataset.i); return; }
  const d = e.target.closest('.d');
  if (d) calOpen(-1, d.dataset.day);
});
$('cal-new').addEventListener('click', () => calOpen(-1));
$('cal-prev').addEventListener('click', () => { calMonth.setMonth(calMonth.getMonth() - 1); calDraw(); });
$('cal-next').addEventListener('click', () => { calMonth.setMonth(calMonth.getMonth() + 1); calDraw(); });
$('cal-today').addEventListener('click', () => { calMonth = new Date(); calMonth.setDate(1); calDraw(); });
$('ce-cancel').addEventListener('click', () => { $('cal-form').hidden = true; });
$('ce-save').addEventListener('click', async () => {
  const title = $('ce-title').value.trim();
  if (!title) { toast('Give it a title first'); $('ce-title').focus(); return; }
  const allday = $('ce-allday').checked, date = $('ce-date').value;
  if (!date) { toast('Choose a date'); return; }
  let start = new Date(date + 'T' + (allday ? '00:00' : $('ce-start').value || '09:00'));
  let end = allday ? new Date(new Date(start).setDate(start.getDate() + 1)) : new Date(date + 'T' + ($('ce-end').value || '10:00'));
  if (end <= start) end = new Date(end.getTime() + 864e5);          /* ends after midnight */
  const old = calEdit >= 0 ? calEvents[calEdit] : null;
  const rep = $('ce-repeat').value;
  const e = { uid: old ? old.uid : Date.now() + '-' + Math.floor(Math.random() * 1e5) + '@ember', title, start, end, allday,
    where: $('ce-where').value.trim(), notes: $('ce-notes').value.trim(), color: +$('ce-color').value,
    rrule: rep ? (old && old.rrule && old.rrule.includes('FREQ=' + rep) ? old.rrule : 'FREQ=' + rep) : '', exdate: old ? old.exdate : [] };
  if (old) calEvents[calEdit] = e; else calEvents.push(e);
  try { await calSave(); toast(old ? 'Saved - the device shows it in a moment' : 'Added - the device shows it in a moment'); $('cal-form').hidden = true; }
  catch (err) { toast('Could not save: ' + err.message); }
  calMonth = new Date(start.getFullYear(), start.getMonth(), 1);
  calDraw();
});
$('ce-del').addEventListener('click', async () => {
  if (calEdit < 0 || !confirm('Delete this event' + (calEvents[calEdit].rrule ? ' (every time it repeats)' : '') + '?')) return;
  calEvents.splice(calEdit, 1);
  try { await calSave(); toast('Deleted'); } catch (err) { toast('Could not save: ' + err.message); }
  $('cal-form').hidden = true;
  calDraw();
});
$('cl-add').addEventListener('click', async () => {
  let url = $('cl-url').value.trim();
  if (!/^(https?|webcal):\/\//.test(url)) { toast('Paste the calendar\'s iCal link (it starts with https:// or webcal://)'); return; }
  calLinks.push({ name: $('cl-name').value.trim() || 'Linked calendar', url });
  try { await calSaveLinks(); toast('Added - the device fetches it in a moment'); $('cl-url').value = ''; $('cl-name').value = ''; } catch (err) { toast('Could not save: ' + err.message); calLinks.pop(); }
  calDrawLinks();
});
$('cal-links').addEventListener('click', async e => {
  const b = e.target.closest('button[data-l]');
  if (!b) return;
  calLinks.splice(+b.dataset.l, 1);
  try { await calSaveLinks(); } catch (err) { toast('Could not save: ' + err.message); }
  calDrawLinks();
});
loaders.calendar = calLoad;

/* ---------- remote: buttons and typing for the launcher ---------- */
async function remote(params) {
  try { await api('/api/remote?' + qs(params), { method: 'POST' }); }
  catch (err) { toast(err.message || 'The device did not answer'); }
}
$('remote').addEventListener('click', e => {
  const b = e.target.closest('button[data-k]');
  if (b) { remote({ k: b.dataset.k }); if (navigator.vibrate) navigator.vibrate(10); }
});
async function remoteSend() {
  const t = $('rm-text').value;
  if (!t) return;
  await remote({ t });
  $('rm-text').value = '';
}
$('rm-send').addEventListener('click', remoteSend);
$('rm-text').addEventListener('keydown', e => { if (e.key === 'Enter') { e.preventDefault(); remoteSend(); } });
/* the computer's arrow keys and letters work as the buttons while this page is open */
document.addEventListener('keydown', e => {
  if (!$('remote').classList.contains('on') || e.target.tagName === 'INPUT') return;
  const k = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Enter: 'a', Escape: 'b', Backspace: 'b' }[e.key];
  if (k) { e.preventDefault(); remote({ k }); }
});
loaders.remote = () => {};

setInterval(() => { if ($('overview').classList.contains('on')) loadOverview(); }, 10000);
loadHistory();
setInterval(() => { if ($('overview').classList.contains('on')) loadHistory(); }, 300000);
api('/api/update').then(u => { $('upd-dot').hidden = !(u.state || '').startsWith('ready'); }).catch(() => {});

/* ---------- Themes: make your own. A theme is a folder in ROMS/themes with a
   theme.ini (see docs/themes.md) and its pictures, font and sounds; the
   launcher notices a saved one within a second and switches to it. ---------- */
const TH = { st: 'internal', dir: 'themes' };
const TM_KEYS = ['background', 'panel', 'text', 'dim', 'accent', 'accent2', 'highlight_text'];
const BUILTIN = ['Ember', 'Ocean', 'Forest', 'Grape', 'Rose', 'Gold', 'Mono', 'Light'];
let tmThemes = [], tmShot = 'home', tmFontUrl = '';
const TM = {
  name: '', dir: '', c: { background: '#121014', panel: '#1e1b22', text: '#f0eae4', dim: '#968c87', accent: '#ff7a30', accent2: '#ffba49', highlight_text: '#121014' },
  hlAuto: true, style: '', round: 100, wdim: 40, wall: null, font: null, boot: null, snd: null, icons: new Map(),
};

const hexRgb = h => { const n = parseInt(h.slice(1), 16); return [n >> 16 & 255, n >> 8 & 255, n & 255]; };
const rgbHex = (r, g, b) => '#' + [r, g, b].map(v => Math.round(Math.max(0, Math.min(255, v))).toString(16).padStart(2, '0')).join('');
const rgba = (h, a) => { const [r, g, b] = hexRgb(h); return `rgba(${r},${g},${b},${a})`; };
const lumOf = h => { const [r, g, b] = hexRgb(h); return (r * 299 + g * 587 + b * 114) / 1000; };     /* the launcher's own rule */
function contrast(a, b) {
  const L = h => { const c = hexRgb(h).map(v => { v /= 255; return v <= .03928 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4; }); return .2126 * c[0] + .7152 * c[1] + .0722 * c[2]; };
  const x = L(a), y = L(b);
  return (Math.max(x, y) + .05) / (Math.min(x, y) + .05);
}
const hlColour = () => TM.hlAuto ? (lumOf(TM.c.accent) > 140 ? '#121014' : '#faf8f5') : TM.c.highlight_text;
function hsl(h, s, l) {
  s /= 100; l /= 100;
  const k = n => (n + h / 30) % 12, a = s * Math.min(l, 1 - l);
  const f = n => l - a * Math.max(-1, Math.min(k(n) - 3, Math.min(9 - k(n), 1)));
  return rgbHex(f(0) * 255, f(8) * 255, f(4) * 255);
}

/* the preview: the launcher's screens drawn at 720x480 and scaled to fit */
function tmPanel(x, y, w, h, r, extra = '') {
  const p = TM.c.panel;
  const bg = TM.style === 'Glass' ? `background:${rgba(p, .55)};backdrop-filter:blur(10px);-webkit-backdrop-filter:blur(10px);`
    : TM.style === 'Gloss' ? `background:linear-gradient(${rgba('#ffffff', .10)}, ${rgba('#ffffff', 0)} 55%), ${p};box-shadow:inset 0 1px ${rgba('#ffffff', .18)};`
    : `background:${p};`;
  return `<div style="position:absolute;left:${x}px;top:${y}px;width:${w}px;height:${h}px;border-radius:${r * TM.round / 100}px;${bg}${extra}"></div>`;
}
const tmText = (x, y, s, size, col, align = 'left', w = 0) =>
  `<div style="position:absolute;left:${align === 'center' ? x - w / 2 : align === 'right' ? x - w : x}px;top:${y}px;${w ? 'width:' + w + 'px;' : ''}text-align:${align};font-size:${size}px;color:${col};white-space:pre;overflow:hidden">${esc(s)}</div>`;
const tmBox = (x, y, w, h, r, col) => `<div style="position:absolute;left:${x}px;top:${y}px;width:${w}px;height:${h}px;border-radius:${r * TM.round / 100}px;background:${col}"></div>`;
function tmRender() {
  const c = TM.c, hl = hlColour(), pv = $('pv');
  let h = `<div style="position:absolute;inset:0;background:${c.background}"></div>`;
  if (TM.wall) h += `<img src="${TM.wall.url}" alt="" style="position:absolute;inset:0;width:720px;height:480px;object-fit:cover">`
    + `<div style="position:absolute;inset:0;background:${rgba(c.background, TM.wdim / 100)}"></div>`;
  else if (TM.style === 'Glass' || TM.style === 'Gloss') h += `<div style="position:absolute;inset:0;background:radial-gradient(circle at 25% 15%, ${rgba(c.accent, .22)}, transparent 55%), radial-gradient(circle at 85% 90%, ${rgba(c.accent2, .14)}, transparent 50%)"></div>`;
  const header = title => tmPanel(0, 0, 720, 44, 0) + tmBox(0, 44, 720, 2, 0, c.accent) + tmText(18, 7, title, 20, c.text) + tmText(702, 7, '77%   19:35', 20, c.text, 'right', 200);
  const footer = hint => tmPanel(0, 446, 720, 34, 0) + tmText(18, 452, hint, 15, c.dim, 'left', 680);
  if (tmShot === 'home') {
    h += header('Ember');
    const tile = (x, y, w, th, sel, init, name, sub) => (sel ? tmBox(x, y, w, th, 22, c.accent) : tmPanel(x, y, w, th, 22))
      + tmText(x + w / 2, y + th / 2 - 74, init, 64, sel ? hl : c.dim, 'center', w) + tmText(x + w / 2, y + th - 74, name, 21, sel ? hl : c.text, 'center', w - 24)
      + tmText(x + w / 2, y + th - 42, sub, 15, sel ? hl : c.dim, 'center', w - 24);
    h += tile(-74, 96, 260, 188, 0, 'GB', 'Game Boy', '12 games') + tile(230, 80, 260, 220, 1, 'SNES', 'Super Nintendo', '48 games') + tile(514, 96, 260, 188, 0, 'MD', 'Mega Drive', '9 games');
    for (let i = 0; i < 12; i++) h += tmBox(264 + i * 16, 330, 8, 8, 4, i === 4 ? c.accent : c.panel);
    h += tmText(360, 360, 'Box art for 61 of 69 games', 15, c.accent2, 'center', 600);
    h += footer('A  open     L/R  page     START  menu');
  } else {
    h += header('Super Nintendo  (48)');
    const games = ['Desert Fox', 'Ghost Manor', 'Hyper Ball', 'Lost Woods', 'Mecha Run', 'Moon Base', 'Ninja Cat', 'Ocean Story', 'Pixel Wars'];
    games.forEach((g, i) => {
      const y = 56 + i * 40;
      if (i === 2) h += tmBox(12, y, 406, 36, 10, c.accent);
      h += tmText(28, y + 6, g, 20, i === 2 ? hl : c.text, 'left', 380);
    });
    h += tmPanel(436, 56, 272, 380, 14) + `<div style="position:absolute;left:470px;top:76px;width:204px;height:290px;border-radius:6px;background:linear-gradient(160deg, ${c.accent2}, ${c.accent} 60%, ${c.background})"></div>`
      + tmText(572, 380, 'Hyper Ball', 17, c.text, 'center', 240);
    h += footer('A  play     X  options & view     Y  favorite     B  back');
    if (tmShot === 'menu') {
      h += `<div style="position:absolute;inset:0;background:rgba(0,0,0,.66)"></div>`;
      const rows = ['Play', 'About this game', 'Controls', 'Add to Favorites', 'Screen filter', 'View', 'Delete game'];
      const y0 = 48;
      h += tmPanel(60, y0, 600, 64 + rows.length * 42 + 8, 18) + tmText(360, y0 + 14, 'Hyper Ball', 21, c.accent2, 'center', 560);
      rows.forEach((r, i) => {
        const y = y0 + 56 + i * 42;
        if (i === 5) h += tmBox(72, y, 576, 38, 10, c.accent);
        h += tmText(90, y + 6, r, 20, i === 5 ? hl : c.text, 'left', 300);
        if (i === 4 || i === 5) h += tmText(630, y + 6, i === 4 ? '< Default: Off >' : '< Box art >', 20, i === 5 ? hl : c.dim, 'right', 300);
      });
      h += footer('LEFT/RIGHT  change     B  close');
    }
  }
  pv.innerHTML = h;
  pv.style.fontFamily = TM.font ? 'TMFont, sans-serif' : 'system-ui, sans-serif';
  pv.style.fontWeight = TM.font ? '400' : '700';
  tmScale();
  /* hard-to-read pairs */
  const bad = [];
  if (contrast(c.text, c.background) < 4.5 || contrast(c.text, c.panel) < 4.5) bad.push('text');
  if (contrast(hl, c.accent) < 3) bad.push('text on the highlight');
  if (contrast(c.dim, c.panel) < 2.5) bad.push('quiet text');
  $('tm-warn').hidden = !bad.length;
  $('tm-warn').textContent = bad.length ? `Hard to read: ${bad.join(', ')}. Try more contrast.` : '';
}
function tmScale() {
  const f = $('tm-frame'), k = f.clientWidth / 720;
  $('pv').style.transform = `scale(${k})`;
  f.style.height = 480 * k + 'px';
}
window.addEventListener('resize', () => { if ($('themes').classList.contains('on')) tmScale(); });

/* the form <-> TM */
function tmToForm() {
  document.querySelectorAll('[data-k]').forEach(i => { i.value = TM.c[i.dataset.k]; });
  $('tm-hl-auto').checked = TM.hlAuto;
  document.querySelector('[data-k=highlight_text]').disabled = TM.hlAuto;
  $('tm-name').value = TM.name;
  $('tm-style').value = TM.style;
  $('tm-round').value = TM.round; $('tm-round-v').textContent = TM.round === 0 ? 'square' : TM.round + '%';
  $('tm-wdim').value = TM.wdim; $('tm-wdim-v').textContent = TM.wdim + '%';
  $('tm-wall-n').textContent = TM.wall ? TM.wall.name : 'none';
  $('tm-font-n').textContent = TM.font ? TM.font.name : 'built-in';
  $('tm-boot-n').textContent = TM.boot ? TM.boot.name : 'name on the wallpaper';
  $('tm-snd-n').textContent = TM.snd ? TM.snd.name : 'built-in';
  $('tm-icons-n').textContent = TM.icons.size ? `${TM.icons.size} picture${TM.icons.size === 1 ? '' : 's'}` : 'built-in';
  const own = tmThemes.find(t => t.dir && t.dir === TM.dir);
  $('tm-del').hidden = !own;
  tmRender();
}
document.querySelectorAll('[data-k]').forEach(i => i.addEventListener('input', () => { TM.c[i.dataset.k] = i.value; tmRender(); }));
$('tm-hl-auto').addEventListener('change', e => { TM.hlAuto = e.target.checked; if (!TM.hlAuto) TM.c.highlight_text = hlColour(); tmToForm(); });
$('tm-name').addEventListener('input', e => { TM.name = e.target.value; });
$('tm-style').addEventListener('change', e => { TM.style = e.target.value; tmRender(); });
$('tm-round').addEventListener('input', e => { TM.round = +e.target.value; $('tm-round-v').textContent = TM.round === 0 ? 'square' : TM.round + '%'; tmRender(); });
$('tm-wdim').addEventListener('input', e => { TM.wdim = +e.target.value; $('tm-wdim-v').textContent = TM.wdim + '%'; tmRender(); });
$('tm-screen').addEventListener('click', e => {
  const b = e.target.closest('button'); if (!b) return;
  tmShot = b.dataset.s;
  document.querySelectorAll('#tm-screen button').forEach(x => x.classList.toggle('on', x === b));
  tmRender();
});
$('tm-random').addEventListener('click', () => {
  const h = Math.random() * 360, light = Math.random() < .25, ah = (h + 150 + Math.random() * 60) % 360;
  Object.assign(TM.c, light
    ? { background: hsl(h, 25, 93), panel: hsl(h, 30, 98), text: hsl(h, 15, 12), dim: hsl(h, 8, 42), accent: hsl(ah, 75, 46), accent2: hsl((ah + 30) % 360, 70, 38) }
    : { background: hsl(h, 20, 7), panel: hsl(h, 18, 13), text: hsl(h, 20, 93), dim: hsl(h, 10, 60), accent: hsl(ah, 85, 60), accent2: hsl((ah + 30) % 360, 90, 72) });
  TM.hlAuto = true;
  tmToForm();
});

/* pictures are made the device's size on the way: the wallpaper fills
   720x480, the start-up picture fits inside it */
async function tmImage(file, fill) {
  const bmp = await createImageBitmap(file, { imageOrientation: 'from-image' });
  const c = document.createElement('canvas');
  c.width = 720; c.height = 480;
  const g = c.getContext('2d');
  const k = (fill ? Math.max : Math.min)(720 / bmp.width, 480 / bmp.height);
  const w = bmp.width * k, h = bmp.height * k;
  if (!fill) { g.fillStyle = TM.c.background; g.fillRect(0, 0, 720, 480); }
  g.drawImage(bmp, (720 - w) / 2, (480 - h) / 2, w, h);
  const blob = await new Promise(r => c.toBlob(r, 'image/jpeg', .9));
  return { blob, name: file.name, url: URL.createObjectURL(blob) };
}
async function tmUseFont(blob) {
  try {
    const f = new FontFace('TMFont', await blob.arrayBuffer());
    await f.load();
    for (const old of [...document.fonts].filter(x => x.family === 'TMFont')) document.fonts.delete(old);
    document.fonts.add(f);
    return true;
  } catch { return false; }
}
let tmPicking = '';
document.querySelectorAll('[data-pick]').forEach(b => b.addEventListener('click', () => {
  tmPicking = b.dataset.pick;
  const p = $('tm-pick');
  p.accept = { wall: 'image/*', boot: 'image/*', font: '.ttf,.otf', snd: '.wav,audio/wav', icons: '.png,image/png' }[tmPicking];
  p.multiple = tmPicking === 'icons';
  p.click();
}));
document.querySelectorAll('[data-clear]').forEach(b => b.addEventListener('click', () => {
  const k = b.dataset.clear;
  if (k === 'icons') TM.icons.clear(); else TM[k] = null;
  tmToForm();
}));
$('tm-pick').addEventListener('change', async e => {
  const files = [...e.target.files];
  e.target.value = '';
  if (!files.length) return;
  const f = files[0];
  try {
    if (tmPicking === 'wall' || tmPicking === 'boot') TM[tmPicking] = await tmImage(f, tmPicking === 'wall');
    else if (tmPicking === 'font') {
      if (!await tmUseFont(f)) { toast("That font can't be read"); return; }
      TM.font = { blob: f, name: f.name };
    } else if (tmPicking === 'snd') {
      if (!/\.wav$/i.test(f.name)) { toast('The start-up sound has to be a .wav file'); return; }
      TM.snd = { blob: f, name: f.name };
    } else if (tmPicking === 'icons') for (const x of files) TM.icons.set(x.name.toLowerCase(), x);
  } catch { toast("That picture can't be read here - try another browser"); return; }
  tmToForm();
});

/* starting from a theme: its colours, and for one made here, its files too */
const dl = name => '/api/download?' + qs({ ...TH, name });
async function tmFrom(t) {
  if (!t) return;
  const map = { background: t.bg, panel: t.panel, text: t.text, dim: t.dim, accent: t.accent, accent2: t.accent2 };
  for (const k in map) if (map[k]) TM.c[k] = map[k];
  TM.hlAuto = !t.highlight;
  if (t.highlight) TM.c.highlight_text = t.highlight;
  TM.style = t.style || '';
  TM.round = t.roundness ?? 100;
  TM.wdim = t.wallpaper_dim ?? 40;
  TM.wall = TM.font = TM.boot = TM.snd = null;
  TM.icons = new Map();
  TM.dir = t.dir || '';
  TM.name = t.dir ? t.name : '';
  if (t.dir) {
    try {
      const ini = await api(dl(t.dir + '/theme.ini'));
      const kv = {};
      String(ini).split(/\r?\n/).forEach(l => { const m = /^\s*([a-z_0-9]+)\s*=\s*"?(.*?)"?\s*$/.exec(l); if (m) kv[m[1]] = m[2]; });
      const get = async n => { const r = await fetch(dl(t.dir + '/' + n)); if (!r.ok) throw 0; return r.blob(); };
      if (kv.wallpaper) { const b = await get(kv.wallpaper); TM.wall = { blob: b, name: kv.wallpaper, url: URL.createObjectURL(b) }; }
      if (kv.bootlogo) { const b = await get(kv.bootlogo); TM.boot = { blob: b, name: kv.bootlogo, url: URL.createObjectURL(b) }; }
      if (kv.font) { const b = await get(kv.font); if (await tmUseFont(b)) TM.font = { blob: b, name: kv.font }; }
      const files = await api('/api/files?' + qs(TH));
      if (kv.sounds === '.' && files.some(f => f.name === t.dir + '/boot.wav')) TM.snd = { blob: await get('boot.wav'), name: 'boot.wav' };
      if (kv.icons === '.')
        for (const f of files.filter(f => f.name.startsWith(t.dir + '/') && /\.png$/i.test(f.name))) {
          const n = f.name.slice(t.dir.length + 1);
          if (n !== kv.wallpaper && n !== kv.bootlogo) TM.icons.set(n.toLowerCase(), await get(n));
        }
    } catch { toast("Some of the theme's files couldn't be read"); }
  }
  tmToForm();
}
$('tm-from').addEventListener('change', e => tmFrom(tmThemes.find(t => t.name === e.target.value)));

async function loadThemes() {
  let s;
  try { s = await api('/api/settings'); } catch { return; }
  tmThemes = s.themes || [];
  const g = from => tmThemes.filter(t => (t.from || '') === from);
  const opt = t => `<option value="${esc(t.name)}">${esc(t.name)}</option>`;
  const prev = $('tm-from').value;
  $('tm-from').innerHTML = `<optgroup label="Ember OS">${g('').map(opt).join('')}</optgroup>`
    + (g('EmberOS').length ? `<optgroup label="Your themes">${g('EmberOS').map(opt).join('')}</optgroup>` : '')
    + (g('RetroArch').length ? `<optgroup label="From RetroArch">${g('RetroArch').map(opt).join('')}</optgroup>` : '');
  if (!prev) {
    /* first time: start from the theme in use */
    $('tm-from').value = s.theme;
    await tmFrom(tmThemes.find(t => t.name === s.theme) || tmThemes[0]);
  } else { $('tm-from').value = prev; tmToForm(); }
  try { const info = await api('/api/info'); $('tm-ids').textContent = 'Here: ' + info.systems.map(x => x.id).join(', ') + '.'; } catch { }
}
loaders.themes = loadThemes;

const tmFolder = n => n.replace(/[\/\\:*?"<>|\x00-\x1f]/g, '').replace(/^[.\s]+|\s+$/g, '').slice(0, 40);
$('tm-save').addEventListener('click', async () => {
  const name = TM.name.trim().replace(/["\n\r]/g, ''), dir = tmFolder(name);
  if (!dir) { toast('Give the theme a name first'); $('tm-name').focus(); return; }
  if (BUILTIN.some(b => b.toLowerCase() === name.toLowerCase())) { toast(`"${name}" is a built-in theme's name - pick another`); return; }
  const other = tmThemes.find(t => t.name.toLowerCase() === name.toLowerCase() && t.dir !== dir);
  if (other && !confirm(`There is already a theme called "${other.name}". Save over it?`)) return;
  const btn = $('tm-save');
  btn.disabled = true;
  try {
    const put = (n, blob) => upload('/api/upload?' + qs({ ...TH, name: dir + '/' + n }), blob instanceof File ? blob : new File([blob], n), $('tm-queue'));
    const keep = new Set(['theme.ini']);
    const ini = [`# made with the Ember OS companion app`, `name = ${name}`];
    for (const k of TM_KEYS) if (k !== 'highlight_text' || !TM.hlAuto) ini.push(`${k} = ${TM.c[k]}`);
    if (TM.style) ini.push(`style = ${TM.style}`);
    ini.push(`roundness = ${TM.round}`, `wallpaper_dim = ${TM.wdim}`);
    if (TM.wall) { if (!await put('wallpaper.jpg', TM.wall.blob)) throw 0; ini.push('wallpaper = wallpaper.jpg'); keep.add('wallpaper.jpg'); }
    if (TM.boot) { if (!await put('bootlogo.jpg', TM.boot.blob)) throw 0; ini.push('bootlogo = bootlogo.jpg'); keep.add('bootlogo.jpg'); }
    if (TM.font) {
      const fn = 'font' + (/\.otf$/i.test(TM.font.name) ? '.otf' : '.ttf');
      if (!await put(fn, TM.font.blob)) throw 0; ini.push('font = ' + fn); keep.add(fn);
    }
    if (TM.snd) { if (!await put('boot.wav', TM.snd.blob)) throw 0; ini.push('sounds = .'); keep.add('boot.wav'); }
    if (TM.icons.size) {
      for (const [n, b] of TM.icons) { if (!await put(n, b)) throw 0; keep.add(n); }
      ini.push('icons = .');
    }
    /* what an earlier save of this theme left that is no longer part of it */
    try {
      for (const f of (await api('/api/files?' + qs(TH))).filter(f => f.name.startsWith(dir + '/')))
        if (!keep.has(f.name.slice(dir.length + 1).toLowerCase()) && !keep.has(f.name.slice(dir.length + 1)))
          await api('/api/delete?' + qs({ ...TH, name: f.name }), { method: 'POST' });
    } catch { }
    if (!await put('theme.ini', new Blob([ini.join('\n') + '\n'], { type: 'text/plain' }))) throw 0;
    TM.dir = dir; TM.name = name;
    /* the launcher picks it up within a second or two; then use it */
    let found = false;
    for (let i = 0; i < 16 && !found; i++) {
      await new Promise(r => setTimeout(r, 500));
      try { const s = await api('/api/settings'); tmThemes = s.themes || []; found = tmThemes.some(t => t.name === name); } catch { }
    }
    if (found && await setSetting('theme', name, true)) toast(`"${name}" saved and in use on the device`);
    else toast(`"${name}" saved. Choose it under Settings › Display › Theme on the device`);
    await loadThemes();
    $('tm-from').value = name;
    tmToForm();
  } catch { toast('Saving failed - is the device still on Wi-Fi?'); }
  btn.disabled = false;
});
$('tm-del').addEventListener('click', async () => {
  const t = tmThemes.find(x => x.dir && x.dir === TM.dir);
  if (!t || !confirm(`Delete the theme "${t.name}" and its pictures from the device? This can't be undone.`)) return;
  try {
    for (const f of (await api('/api/files?' + qs(TH))).filter(f => f.name.startsWith(t.dir + '/')))
      await api('/api/delete?' + qs({ ...TH, name: f.name }), { method: 'POST' });
    toast(`"${t.name}" deleted`);
  } catch { toast('Could not delete everything - see Games & files › Themes'); }
  TM.dir = '';
  $('tm-from').value = '';
  await new Promise(r => setTimeout(r, 1500));
  await loadThemes();
  $('tm-from').value = 'Ember';
  tmFrom(tmThemes.find(x => x.name === 'Ember'));
});
document.addEventListener('click', e => { const a = e.target.closest('a[data-go]'); if (a) { e.preventDefault(); show(a.dataset.go); } });

/* the tab in the address, once every tab's code is in */
show(location.hash.slice(1) in loaders || location.hash === '#help' ? location.hash.slice(1) : 'overview');
