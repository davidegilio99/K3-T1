// Pagina /installa: carica il programma nella scheda dal browser, scrive Wi-Fi e chiave, prova i pezzi.
import { ESPLoader, Transport } from 'esptool-js';
const $ = (i) => document.getElementById(i), z = (ms) => new Promise((r) => setTimeout(r, ms)), FILTRO = [{ usbVendorId: 0x303a }]; let porta = null, legge = null, coda = [], chiave = '', regole = { versoG: 1, versoI: 1, gira180: 0 }, ultimo = {};
const dice = (t, no) => { $('esito').hidden = !t; $('esito').textContent = t || ''; $('esito').className = no ? 'no' : ''; }, fatto = (n) => $('s' + n).classList.remove('dopo');
const spiega = (e) => /No port selected|cancel/i.test(e.message) ? 'Non hai scelto nessuna scheda.' : /open|in use|lost|locked/i.test(e.message) ? 'La scheda è occupata: chiudi gli altri programmi che la usano, stacca e riattacca il cavo, poi riprova.' : /connect|sync|timeout/i.test(e.message) ? 'La scheda non risponde. Tieni premuto BOOT, premi e lascia RESET, lascia BOOT, poi riprova.' : 'Qualcosa è andato storto: ' + e.message;

// ---- righe con la scheda accesa
async function apri(scegli) {
  if (legge) return true; if (!porta) { const l = await navigator.serial.getPorts(); porta = l[0] ?? (scegli ? await navigator.serial.requestPort({ filters: FILTRO }) : null); } if (!porta) return false;
  if (!porta.readable) await porta.open({ baudRate: 115200 }); const dec = new TextDecoder(); let resto = ''; const r = porta.readable.getReader(); legge = r;
  (async () => { try { for (;;) { const { value, done } = await r.read(); if (done) break; resto += dec.decode(value, { stream: true }); let i; while ((i = resto.indexOf('\n')) >= 0) { const m = /^K3> (\{.*\})/.exec(resto.slice(0, i).trim()); resto = resto.slice(i + 1); if (m) try { coda.push(JSON.parse(m[1])); } catch { /* riga spezzata */ } } } } catch { /* scheda riavviata o staccata */ } try { r.releaseLock(); } catch { /* già libera */ } legge = null; try { await porta?.close(); } catch { /* già chiusa */ } })(); return true;
}
async function chiudi() { if (legge) { try { await legge.cancel(); } catch { /* ok */ } for (let i = 0; i < 20 && legge; i++) await z(50); } }
async function scrivi(o) { const w = porta.writable.getWriter(); try { await w.write(new TextEncoder().encode(JSON.stringify(o) + '\n')); } finally { w.releaseLock(); } }
async function chiedi(o, t, ms = 2500) { coda = []; await scrivi(o); for (let q = 0; q < ms; q += 50) { const i = coda.findIndex((x) => x.t === t); if (i >= 0) return coda[i]; await z(50); } return null; }
const stato = async () => { try { if (!(await apri(false))) { porta = null; return null; } const s = await chiedi({ t: 'stato' }, 'stato', 1500); if (s) ultimo = s; return s; } catch { porta = null; return null; } };

// ---- 1. programma
async function carica() {
  $('carica').disabled = true; dice(''); let tr; try {
    await chiudi(); porta = await navigator.serial.requestPort({ filters: FILTRO }); dice('Preparo la scheda…');
    const F = [['bootloader.bin', 0], ['partizioni.bin', 0x8000], ['ota_data_initial.bin', 0xf000], ['k3.bin', 0x20000]], fileArray = await Promise.all(F.map(async ([n, address]) => { const r = await fetch('/firmware/' + n, { cache: 'no-store' }); if (!r.ok || /html/.test(r.headers.get('content-type') || '')) throw Error('manca ' + n); return { data: new Uint8Array(await r.arrayBuffer()), address }; }));
    tr = new Transport(porta, false); const l = new ESPLoader({ transport: tr, baudrate: 460800, terminal: { clean() {}, writeLine() {}, write() {} } }), chip = await l.main(); if (!/S3/.test(chip)) throw Error('questa non è la scheda di K3 (' + chip + ')');
    $('barra').hidden = false; const tot = fileArray.reduce((a, f) => a + f.data.length, 0); dice('Carico il programma: non staccare il cavo.');
    await l.writeFlash({ fileArray, flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep', eraseAll: false, compress: true, reportProgress: (i, w, t) => { const prima = fileArray.slice(0, i).reduce((a, f) => a + f.data.length, 0); $('barra').value = 100 * (prima + fileArray[i].data.length * w / t) / tot; } });
    await l.after('hard_reset'); await tr.disconnect(); tr = null; $('barra').value = 100; dice('Programma caricato. Adesso il Wi-Fi.'); fatto(2); fatto(3); $('rete').focus();
  } catch (e) { console.error(e); try { await tr?.disconnect(); } catch { /* ok */ } dice(spiega(e), 1); } $('carica').disabled = false;
}
// ---- 2. Wi-Fi
$('wifi').onsubmit = async (e) => {
  e.preventDefault(); const k = chiave || $('chiave').value.trim(), rete = $('rete').value; if (!rete || !k) return dice(rete ? 'Manca la chiave di K3.' : 'Scrivi il nome del Wi-Fi.', 1);
  try { if (!(await apri(true))) return; dice('Scrivo le impostazioni…'); if (!(await chiedi({ t: 'installa', rete, password: $('pass').value, server: location.host, chiave: k }, 'salvato', 4000))) throw Error('timeout'); $('pass').value = ''; dice('Salvato. K3 si riavvia e prova a collegarsi…'); await chiudi(); await z(3500);
    for (let i = 0; i < 20; i++) { const s = await stato(); if (s?.app) { mostra(s); return dice('K3 è in rete e collegato all’app.'); } await z(2000); } dice('K3 non riesce a collegarsi. Controlla nome e password del Wi-Fi, e che la rete sia a 2,4 GHz.', 1);
  } catch (x) { console.error(x); dice(spiega(x), 1); }
};
// ---- 3. prove
function mostra(s) { $('pezzi').replaceChildren(...[['Schermo', s.schermo], ['Altoparlante e microfoni', s.audio], ['Comandi interni della scheda', s.espansore], ['Luci sul petto', s.luci], ['Motorini pronti', s.corpo], ['Il radar vede qualcuno', s.vicino], ['Collegato all’app', s.app]].map(([n, v]) => { const l = document.createElement('li'), b = document.createElement('span'); l.textContent = n; b.textContent = v ? 'Sì' : 'No'; b.className = v ? 'ok' : 'ko'; l.append(b); return l; }), (() => { const l = document.createElement('li'); l.textContent = `Versione ${s.v}, ${s.fps} immagini al secondo`; return l; })()); }
const prova = (f) => async () => { try { if (await apri(true)) await f(); } catch (x) { console.error(x); porta = null; dice(spiega(x), 1); } };
$('controlla').onclick = prova(async () => { const s = await stato(); if (s) { mostra(s); dice(''); } else dice('La scheda non risponde: il programma è stato caricato?', 1); });
for (const b of document.querySelectorAll('[data-c]')) b.onclick = prova(() => scrivi(JSON.parse(b.dataset.c)));
for (const b of document.querySelectorAll('[data-z]')) b.onclick = prova(async () => { const [k, d] = b.dataset.z.split(','), s = await stato(); if (!s) return; await chiedi({ t: 'regola', [k]: s[k] + +d }, 'stato'); await scrivi({ t: 'testa', gira: 0, inclina: 0, ms: 8000 }); });
for (const b of document.querySelectorAll('[data-v]')) b.onclick = prova(async () => { const k = b.dataset.v, s = await stato(); if (s && s[k] != null) regole[k] = s[k]; regole[k] = k === 'gira180' ? +!regole[k] : -regole[k]; await chiedi({ t: 'regola', [k]: regole[k] }, 'stato'); if (k === 'gira180') dice('Stacca e riattacca il cavo per vedere lo schermo girato.'); });

// quale LED sta in quale posto: se ne accende uno per volta e si tocca dove lo si vede
const POSTI = ['Colonna, 1° dall’alto', 'Colonna, 2°', 'Colonna, 3°', 'Colonna, 4°', 'Destra, alto', 'Destra, centro', 'Destra, basso']; let giro = null;
async function luce() { const { k, o } = giro; $('posti').hidden = false; $('qualeLuce').textContent = `Luce ${k + 1} di 7: dove la vedi accesa?`; [...$('postiB').children].forEach((b, i) => { b.disabled = o[i] != null; }); await scrivi({ t: 'led', n: k }); }
$('postiB').replaceChildren(...POSTI.map((n, i) => { const b = document.createElement('button'); b.textContent = n; b.onclick = prova(async () => { giro.o[i] = giro.k++; if (giro.k < 7) return luce(); const led = giro.o; giro = null; $('posti').hidden = true; await scrivi({ t: 'led', n: -1 }); dice((await chiedi({ t: 'regola', led }, 'stato')) ? 'Luci sistemate.' : 'La scheda non risponde: riprova.'); }); return b; }));
$('luci').onclick = prova(async () => { giro = { k: 0, o: Array(7).fill(null) }; await luce(); });

(async () => {
  if (!navigator.serial) { $('intro').textContent = 'Questo browser non può parlare con la scheda. Apri questa pagina con Chrome o Edge, su Mac o PC.'; for (const b of document.querySelectorAll('button')) b.disabled = true; }
  $('carica').onclick = carica; try { const r = await fetch('/api/chiave'); if (r.ok) chiave = (await r.json()).chiave || ''; } catch { /* senza accesso la si scrive a mano */ } $('lchiave').hidden = !!chiave;
  try { const r = await fetch('/firmware/versione.json', { cache: 'no-store' }), v = (await r.json()).v; $('ver').textContent = 'Versione ' + v + '. Ci vuole circa un minuto.'; $('carica').disabled = !navigator.serial; } catch { $('ver').textContent = 'Il programma non è ancora pubblicato.'; }
})();
