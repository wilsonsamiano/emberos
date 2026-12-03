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
async function loadInfo() {
  info = await api('/api/info');
  const names = { internal: 'Main card (ROMS)', sd2: 'Second SD card' };
  $('st').innerHTML = info.storage.map(s => `<option value="${esc(s.id)}">${esc(names[s.id] || s.id)} – ${fmtBytes(s.free)} free</option>`).join('');
  if (!info.storage.find(s => s.id === st)) st = info.storage[0] ? info.storage[0].id : '';
  $('st').value = st;
  if (!dir) dir = info.systems[0].id;
  renderNav();
}
function renderNav() {
  const btn = x => `<button data-id="${esc(x.id)}" class="${x.id === dir ? 'on' : ''}">${esc(x.name)}</button>`;
  $('nav-sys').innerHTML = info.systems.map(btn).join('');
  $('nav-other').innerHTML = st === 'internal' ? info.folders.map(btn).join('') : '<p class="dim small">Only on the main card</p>';
  const cur = info.systems.find(s => s.id === dir) || info.folders.find(f => f.id === dir);
  $('f-title').textContent = cur ? cur.name : '';
  $('f-hint').textContent = cur && cur.exts ? 'File types: .' + cur.exts.split(/\s+/).join('  .')
    : dir === 'bios' ? 'BIOS files: e.g. scph5501.bin for PlayStation.'
    : dir === 'saves' ? 'Game saves and resume points, one folder per system.'
    : dir === 'music' ? 'MP3, OGG or FLAC files for Settings › Music on the device.'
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
  if (st !== 'internal' && info.folders.find(f => f.id === dir)) dir = info.systems[0].id;
  renderNav();
  loadFiles();
});
async function loadFiles() {
  try { files = await api('/api/files?' + qs({ st, dir })); } catch { files = []; }
  files.sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
  renderFiles();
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
$('f-table').addEventListener('click', async e => {
  const b = e.target.closest('button[data-n]');
  if (!b || !confirm('Delete ' + b.dataset.n + ' from the device?')) return;
  try { await api('/api/delete?' + qs({ st, dir, name: b.dataset.n }), { method: 'POST' }); toast('Deleted'); }
  catch (err) { toast('Could not delete: ' + err.message); }
  loadFiles();
});

function upload(url, file, queueEl) {
  return new Promise(res => {
    const d = document.createElement('div');
    d.className = 'q';
    d.innerHTML = `${esc(file.name)} <span class="dim"></span><div class="meter"><i></i></div>`;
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
async function sendFiles(list) {
  let ok = 0;
  for (const f of list) ok += await upload('/api/upload?' + qs({ st, dir, name: f.name }), f, $('queue'));
  if (ok) toast(`${ok} file${ok === 1 ? '' : 's'} sent – the device picks them up by itself`);
  loadFiles();
  loadInfo();
}
const drop = $('drop');
$('pick').addEventListener('change', e => { sendFiles([...e.target.files]); e.target.value = ''; });
drop.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); $('pick').click(); } });
drop.addEventListener('dragover', e => { e.preventDefault(); drop.classList.add('over'); });
drop.addEventListener('dragleave', () => drop.classList.remove('over'));
drop.addEventListener('drop', e => { e.preventDefault(); drop.classList.remove('over'); sendFiles([...e.dataTransfer.files]); });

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
  const step = histRange <= 86400 ? 6 * 3600 : histRange <= 604800 ? 86400 : 5 * 86400;
  const first = new Date(t0 * 1000); first.setMinutes(0, 0, 0);
  if (step >= 86400) first.setHours(0);
  else first.setHours(Math.ceil(first.getHours() / 6) * 6);
  for (let t = first.getTime() / 1000; t < now; t += step) {
    if (t < t0) continue;
    el('text', { x: x(t), y: H - 6, class: 'h-ax', 'text-anchor': 'middle' }, svg).textContent = histWhen(t);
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
  // table view: one row per hour (or per reading in the last 24 h)
  const per = histRange <= 86400 ? 0 : 3600, out = [];
  let lastT = -1e12;
  for (let i = rows.length - 1; i >= 0 && out.length < 300; i--) if (lastT - rows[i][0] >= per || out.length === 0) { out.push(rows[i]); lastT = rows[i][0]; }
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
{
  const d = $('ph-drop');
  d.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); $('ph-pick').click(); } });
  d.addEventListener('dragover', e => { e.preventDefault(); d.classList.add('over'); });
  d.addEventListener('dragleave', () => d.classList.remove('over'));
  d.addEventListener('drop', e => { e.preventDefault(); d.classList.remove('over'); sendPhotos([...e.dataTransfer.files].filter(f => f.type.startsWith('image/') || /\.(heic|heif)$/i.test(f.name))); });
}
$('ph-grid').addEventListener('click', async e => {
  const b = e.target.closest('button[data-n]');
  if (!b || !confirm('Delete this photo from the device?')) return;
  try { await api('/api/delete?' + qs({ ...PH, name: b.dataset.n }), { method: 'POST' }); toast('Deleted'); } catch (err) { toast('Could not delete: ' + err.message); }
  loadPhotos();
});
loaders.photos = loadPhotos;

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

show(location.hash.slice(1) in loaders || location.hash === '#help' ? location.hash.slice(1) : 'overview');
setInterval(() => { if ($('overview').classList.contains('on')) loadOverview(); }, 10000);
loadHistory();
setInterval(() => { if ($('overview').classList.contains('on')) loadHistory(); }, 300000);
api('/api/update').then(u => { $('upd-dot').hidden = !(u.state || '').startsWith('ready'); }).catch(() => {});
