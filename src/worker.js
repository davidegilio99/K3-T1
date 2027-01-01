// K3-T1, server. Un solo "Casa" (Durable Object con database SQLite) tiene account, dati e collegamenti.
import { DurableObject } from 'cloudflare:workers';
import { nuoveChiavi, spingi } from './avvisi.js';
import { occorrenze, attuale, piuGiorni } from '../app/tempo.js';
import { APP, mattino, consiglio, meteo, qui, giornoK, daLocale } from './fonti.js';
import { altezzaVoce } from '../app/orecchio.js';
import { colBimbo } from '../app/incontri.js';
import { senzaNome, NOMI } from '../app/nomi.js';
import { componi, pensa, descrivi, trascrivi, aggiusta, usa } from './cervello.js';

export default {
  async fetch(req, env) {
    const u = new URL(req.url);
    if (!u.pathname.startsWith('/api/')) return env.ASSETS.fetch(req);
    // le richieste che cambiano qualcosa devono partire dall'app stessa; il droide parla solo con il cervello, con la sua chiave
    const droide = /^\/api\/(cervello|ascolta)$/.test(u.pathname) && /^Bearer /.test(req.headers.get('authorization') || '');
    if (req.method !== 'GET' && !droide && req.headers.get('origin') !== u.origin) return no(403, 'Richiesta non valida');
    return env.CASA.getByName('casa').fetch(req);
  },
};

const CONTROLLI = [1, 4, 12, 30]; // minuti dopo una scrittura in un'altra app
const GIORNI = 180, MINUTO = 60000;
// WAV mono a 16 bit: i campioni da -1 a 1
const campioni = (b) => { const d = new DataView(b); if (d.getUint32(0) !== 0x52494646 || d.getUint32(24, true) !== 16000) throw Error('formato'); const n = Math.min(16000 * 12, (b.byteLength - 44) >> 1), x = new Float32Array(n); for (let i = 0; i < n; i++) x[i] = d.getInt16(44 + i * 2, true) / 32768; return x; };
const CHIAVI = ['tema', 'toni', 'stile', 'eye', 'indole', 'timbro', 'voceN', 'sott', 'persone', 'reg', 'extra', 'mem', 'log', 'conta', 'giorno', 'dalle', 'tMin', 'fine', 'dur', 'cuore', 'audio', 'fuso', 'timers', 'spesa', 'prom', 'idee', 'uso', 'carte', 'luogo', 'avvisi', 'fuoco', 'cMin', 'uscite', 'scontro', 'nomi'];
const SUONI = { timer: ['allarme', 'allarme'], prom: ['ehi', 'guarda'], chiama: ['ehi', 'ehi'], campanello: ['pericolo', 'ehi'], mac: ['fatto', 'ecco'], mattino: ['ciao', 'guarda'], consigli: ['ehi', 'guarda'] }, TITOLI = { chiama: 'Qualcuno ti chiama', campanello: 'Campanello', mac: 'Il Mac ha finito' };
const enc = new TextEncoder();
const si = (o = {}, h = {}) => Response.json(o, { headers: { 'cache-control': 'no-store', ...h } });
const no = (stato, errore) => Response.json({ errore }, { status: stato, headers: { 'cache-control': 'no-store' } });
const esa = (b) => [...new Uint8Array(b)].map((x) => x.toString(16).padStart(2, '0')).join('');
const caso = (n) => esa(crypto.getRandomValues(new Uint8Array(n)));
const impronta = async (t) => esa(await crypto.subtle.digest('SHA-256', enc.encode(t)));
const cifra = async (password, sale) => {
  const k = await crypto.subtle.importKey('raw', enc.encode(password), 'PBKDF2', false, ['deriveBits']);
  return esa(await crypto.subtle.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt: enc.encode(sale), iterations: 100000 }, k, 256));
};
const uguali = (a, b) => { const x = enc.encode(a), y = enc.encode(b); return x.length === y.length && crypto.subtle.timingSafeEqual(x, y); };
const biscotto = (v, secondi) => `__Host-k3=${v}; Path=/; HttpOnly; Secure; SameSite=Lax; Max-Age=${secondi}`;

export class Casa extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`
      CREATE TABLE IF NOT EXISTS utente (id INTEGER PRIMARY KEY CHECK (id = 1), email TEXT, sale TEXT, password TEXT, chiave TEXT);
      CREATE TABLE IF NOT EXISTS sessioni (token TEXT PRIMARY KEY, fino INTEGER);
      CREATE TABLE IF NOT EXISTS tentativi (ip TEXT PRIMARY KEY, n INTEGER, fino INTEGER);
      CREATE TABLE IF NOT EXISTS dati (k TEXT PRIMARY KEY, v TEXT);
      CREATE TABLE IF NOT EXISTS diario (id TEXT PRIMARY KEY, q INTEGER, o TEXT, t TEXT, m REAL);
      CREATE INDEX IF NOT EXISTS diario_q ON diario (q);
      CREATE TABLE IF NOT EXISTS voci (id TEXT PRIMARY KEY, tipo TEXT, q INTEGER, b BLOB);
      CREATE TABLE IF NOT EXISTS telefoni (endpoint TEXT PRIMARY KEY, p256dh TEXT, auth TEXT);
      CREATE TABLE IF NOT EXISTS segreti (k TEXT PRIMARY KEY, v TEXT);
      CREATE TABLE IF NOT EXISTS mandati (id TEXT PRIMARY KEY, q INTEGER);`);
    if (!this.sql.exec('PRAGMA table_info(diario)').toArray().some((c) => c.name === 'p')) this.sql.exec('ALTER TABLE diario ADD COLUMN p TEXT'); // le parole dette, per riascoltarle
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair('ping', 'pong'));
  }

  uno(q, ...a) { return this.sql.exec(q, ...a).toArray()[0]; }

  async fetch(req) {
    const via = new URL(req.url).pathname.slice(5), m = req.method + ' ' + via;
    try {
      if (m === 'GET io') return si({ creato: !!this.utente(), codice: !!this.env.CODICE_INVITO, dentro: !!(await this.dentro(req)) });
      if (m === 'POST crea') return await this.crea(req);
      if (m === 'POST entra') return await this.entra(req);
      if (m === 'GET filo') return await this.filo(req);
      if (m === 'POST cervello' || m === 'POST ascolta') return await this.cervello(req, via);
      const token = await this.dentro(req);
      if (!token) return no(401, 'Devi entrare');
      if (m === 'POST esci') { this.sql.exec('DELETE FROM sessioni WHERE token = ?', token); return si({}, { 'set-cookie': biscotto('', 0) }); }
      if (m === 'GET dati') return si(this.leggi());
      if (m === 'PATCH dati') return await this.scrivi(req);
      if (m === 'GET chiave') return si({ chiave: this.utente().chiave });
      if (m === 'POST password') return await this.cambia(req, token);
      const voce = /^voce\/([a-z0-9]{4,24})$/.exec(via); if (voce) return await this.voce(req, voce[1]);
      if (m === 'POST vedi') return await this.vedi(req);
      if (m === 'GET rime') { const p = new URL(req.url).searchParams, r = await usa(this.contesto(), 'rime', { parola: p.get('p') || '', lingua: p.get('l') || 'auto' }); return si({ rime: r.rime || [] }); }
      if (m === 'GET app') return si({ app: this.legami() });
      if (m === 'POST app') return await this.collega(req);
      if (m === 'DELETE app') { this.sql.exec('DELETE FROM segreti WHERE k = ?', 'app-' + String((await corpo(req)).app)); return si({ app: this.legami() }); }
      if (m === 'GET push') return si({ chiave: (await this.chiavi()).pub });
      if (m === 'POST push') return await this.iscrivi(req);
      if (m === 'DELETE push') { this.sql.exec('DELETE FROM telefoni WHERE endpoint = ?', String((await corpo(req)).endpoint)); return si(); }
      if (m === 'POST push/prova') { await this.notifica({ tit: 'K3-T1', testo: 'Le notifiche funzionano.' }); return si(); }
      return no(404, 'Non trovato');
    } catch (e) {
      if (e instanceof Errore) return no(e.stato, e.message);
      console.error(e); return no(500, 'Qualcosa non ha funzionato');
    }
  }

  // ---- account
  utente() { return this.uno('SELECT * FROM utente'); }
  async dentro(req) {
    const c = /(?:^|;\s*)__Host-k3=([0-9a-f]{64})/.exec(req.headers.get('cookie') || ''); if (!c) return null;
    const t = await impronta(c[1]); return this.uno('SELECT token FROM sessioni WHERE token = ? AND fino > ?', t, Date.now()) ? t : null;
  }
  async apri() {
    const t = caso(32); this.sql.exec('DELETE FROM sessioni WHERE fino < ?', Date.now());
    this.sql.exec('INSERT INTO sessioni VALUES (?, ?)', await impronta(t), Date.now() + GIORNI * 864e5); return si({}, { 'set-cookie': biscotto(t, GIORNI * 86400) });
  }
  frena(req) { // dopo 8 errori, 5 minuti di attesa
    const ip = req.headers.get('cf-connecting-ip') || 'locale', r = this.uno('SELECT * FROM tentativi WHERE ip = ?', ip), ora = Date.now();
    if (r && r.n >= 8 && r.fino > ora) throw new Errore(429, 'Troppi tentativi: riprova tra qualche minuto');
    this.sql.exec('INSERT INTO tentativi VALUES (?, 1, ?) ON CONFLICT (ip) DO UPDATE SET n = iif(fino < ?, 1, n + 1), fino = excluded.fino', ip, ora + 5 * MINUTO, ora); return ip;
  }
  async crea(req) {
    if (this.utente()) return no(409, 'L’account esiste già');
    const ip = this.frena(req), b = await corpo(req), email = String(b.email || '').trim().toLowerCase(), pw = String(b.password || '');
    if (this.env.CODICE_INVITO && !uguali(String(b.codice || ''), this.env.CODICE_INVITO)) return no(403, 'Codice non valido');
    if (!/^\S+@\S+\.\S+$/.test(email)) return no(400, 'Controlla l’email');
    if (pw.length < 10 || pw.length > 200) return no(400, 'La password deve avere almeno 10 caratteri');
    const sale = caso(16), p = await cifra(pw, sale);
    if (this.utente()) return no(409, 'L’account esiste già');
    this.sql.exec('INSERT INTO utente VALUES (1, ?, ?, ?, ?)', email, sale, p, caso(24)); this.sql.exec('DELETE FROM tentativi WHERE ip = ?', ip);
    return this.apri();
  }
  async entra(req) {
    const ip = this.frena(req), b = await corpo(req), u = this.utente(), pw = String(b.password || '').slice(0, 200), email = String(b.email || '').trim().toLowerCase();
    const p = await cifra(pw, u?.sale ?? 'nessuno'); let ok = u && email === u.email && uguali(p, u.password);
    if (!ok && u && email === u.email && this.env.NUOVA_PASSWORD?.length >= 10 && uguali(pw, this.env.NUOVA_PASSWORD)) { this.sql.exec('UPDATE utente SET password = ?', p); this.sql.exec('DELETE FROM sessioni'); ok = true; } // password dimenticata, vedi README
    if (!ok) return no(401, 'Email o password non corrette');
    this.sql.exec('DELETE FROM tentativi WHERE ip = ?', ip); return this.apri();
  }
  async cambia(req, token) {
    const ip = this.frena(req), b = await corpo(req), u = this.utente(), nuova = String(b.nuova || '');
    if (!uguali(await cifra(String(b.vecchia || '').slice(0, 200), u.sale), u.password)) return no(403, 'La password attuale non è corretta');
    if (nuova.length < 10 || nuova.length > 200) return no(400, 'La password deve avere almeno 10 caratteri');
    const sale = caso(16); this.sql.exec('UPDATE utente SET sale = ?, password = ?', sale, await cifra(nuova, sale));
    this.sql.exec('DELETE FROM sessioni WHERE token <> ?', token); this.sql.exec('DELETE FROM tentativi WHERE ip = ?', ip); return si();
  }

  // ---- dati dell'app: una riga per voce, così due dispositivi non si cancellano a vicenda
  leggi() {
    const dati = {}; for (const r of this.sql.exec('SELECT k, v FROM dati')) dati[r.k] = JSON.parse(r.v);
    return { dati, dia: this.sql.exec('SELECT id, q, o, t, m, p FROM diario ORDER BY q DESC LIMIT 200').toArray().map((d) => ({ ...d, p: d.p ? JSON.parse(d.p) : undefined })), chi: this.chi() };
  }
  async scrivi(req) {
    const b = await corpo(req);
    this.ctx.storage.transactionSync(() => {
      for (const [k, v] of Object.entries(b.dati || {})) if (CHIAVI.includes(k)) this.sql.exec('INSERT INTO dati VALUES (?, ?) ON CONFLICT (k) DO UPDATE SET v = excluded.v', k, JSON.stringify(v ?? null));
      for (const d of (Array.isArray(b.dia) ? b.dia : []).slice(0, 200)) if (d?.via) this.sql.exec('DELETE FROM diario WHERE id = ?', String(d.id)); else if (d && Number.isFinite(d.q)) this.sql.exec('INSERT OR IGNORE INTO diario (id, q, o, t, m, p) VALUES (?, ?, ?, ?, ?, ?)', String(d.id).slice(0, 40), d.q, String(d.o).slice(0, 5), String(d.t).slice(0, 400), Number(d.m) || 0, Array.isArray(d.p) ? JSON.stringify(d.p.slice(0, 12).map((x) => String(x).slice(0, 16))) : null);
      this.sql.exec('DELETE FROM diario WHERE q < ?', Date.now() - 366 * 864e5);
    });
    if (b.dati && ('timers' in b.dati || 'prom' in b.dati || 'fuso' in b.dati || 'avvisi' in b.dati)) await this.sveglia();
    this.spargi('app', JSON.stringify({ t: 'cambiato', da: String(b.da || '').slice(0, 40) })); return si();
  }
  dato(k, altro) { const r = this.uno('SELECT v FROM dati WHERE k = ?', k); return (r && JSON.parse(r.v)) ?? altro; }
  fuso() { const f = this.dato('fuso'); try { new Intl.DateTimeFormat('it', { timeZone: f }); return f || 'Europe/Rome'; } catch { return 'Europe/Rome'; } }

  // ---- il cervello: dalla frase (o dalla voce) alla risposta, vedi cervello.js
  async cervello(req, via) {
    const u = this.utente(), a = (req.headers.get('authorization') || '').replace(/^Bearer /, ''), droide = !!(a && u && uguali(a, u.chiave)); if (!droide && !(await this.dentro(req))) return no(401, 'Devi entrare');
    const ora = Date.now(), sempre = new URL(req.url).searchParams.has('chiamato'), f = sempre ? 'freno2' : 'freno'; this[f] = (this[f] || []).filter((q) => q > ora - MINUTO); if (this[f].length >= (sempre ? 40 : 20)) return no(429, 'Un momento: troppe domande insieme'); this[f].push(ora);
    let sentito = 0, frase, hz = 0, bimbo = false, voce = via === 'ascolta', vocab = [], animo = [], storia = []; const daDati = () => this.dato('log', []).slice(-6).map((x) => ({ io: x?.io, t: x?.t }));
    if (via === 'ascolta') {
      const b = await req.arrayBuffer(); if (b.byteLength < 1000 || b.byteLength > 3000000) return no(400, 'Registrazione non valida'); if (!this.env.AI) return no(503, 'Il cervello non è ancora acceso');
      try { vocab = await this.vocabolario(); frase = await trascrivi(this.env.AI, b, vocab);
        sentito = Date.now() - ora; const detta = senzaNome(frase, this.dato('nomi', NOMI)); // ascolta sempre: se non l'hanno chiamato e non stava già parlando con qualcuno, la frase si butta senza salvarla
        if (sempre && detta == null && ora - (this.parlato || 0) > 20000) return si({ frase: '', ignora: true });
        if (sempre && frase) { if (detta != null) this.spargi('k3', '{"t":"chiamato"}'); if (detta === '') { this.parlato = Date.now(); return si({ domanda: frase, ...componi({ testo: 'Dimmi.', schermo: 'Dimmi', emozione: 'curioso', frase: ['si', 'domanda'] }, null), dati: {} }); } this.spargi('k3', '{"t":"pensa","on":1}'); } // «Ehi K3» e basta: resta in ascolto
        if (detta) frase = detta; this.note ??= new Set(await this.elenco('it')); frase = aggiusta(frase, vocab, this.note); } catch (e) { console.error('Voce', e?.message); return no(503, 'Adesso non riesco a capire la voce: scrivimi'); }
      if (!frase || new URL(req.url).searchParams.has('solo')) return si({ frase }); storia = daDati(); try { hz = altezzaVoce(campioni(b), 16000); } catch { /* non è un WAV a 16 kHz: si resta nel dubbio */ }
    } else { const b = await corpo(req); frase = String(b.testo || '').replace(/\s+/g, ' ').trim().slice(0, 500); if (!frase) return no(400, 'Non hai scritto niente'); bimbo = b.bimbo === true; if (b.voce) { voce = true; vocab = await this.vocabolario(); } animo = Array.isArray(b.animo) ? b.animo : []; storia = Array.isArray(b.storia) ? b.storia.filter((x) => x && typeof x === 'object') : daDati(); }
    const num = (v, d) => Number.isFinite(+v) && v != null ? Math.max(-1, Math.min(1, +v)) : d, cambi = {};
    this.incM ??= {}; const r = await pensa(this.contesto({ ai: this.env.AI, hz, incM: this.incM, bimbo: bimbo || (droide && colBimbo(this.incM)), incontri: droide, voce, vocab, animo: [num(animo[0], .3), num(animo[1], .6), num(animo[2], .3), !!animo[3]], metti: (k, v) => { this.salva(k, v); cambi[k] = v; } }), frase, storia); if (voce && sentito) { this.tieni('tempi', { voce: sentito, pensa: Date.now() - ora - sentito }); this.presenze(); }
    if (cambi.timers || cambi.prom) await this.sveglia();
    if (Object.keys(cambi).length) this.spargi('app', JSON.stringify({ t: 'cambiato', da: 'cervello' }));
    if (droide) this.parlato = Date.now(); if (droide && cambi.timers) r.fw.push(this.timerK3() ?? { t: 'timer', sec: 0 });
    if (droide) { // l'app non ha visto la domanda: resta nella conversazione
      this.salva('log', [...this.dato('log', []), { io: frase, p: r.frase, t: r.testo, e: r.emo }].slice(-30)); this.spargi('app', JSON.stringify({ t: 'cambiato', da: 'cervello' })); }
    return si({ domanda: frase, ...r, dati: cambi });
  }
  contesto(altro) { // tutto quello che gli strumenti possono usare
    return { ora: Date.now(), tz: this.fuso(), chi: () => this.chi(), spargi: (...x) => this.spargi(...x), collegata: (k) => !!this.legame(k), datiApp: (k) => this.datiApp(k), dato: (k, d) => this.dato(k, d), metti: (k, v) => this.salva(k, v), scriviApp: (k, f) => this.scriviApp(k, f), annulla: () => this.annulla(), mattino: () => this.mattino(), elenco: (l) => this.elenco(l), sospeso: (v) => { if (v !== undefined) return this.tieni('sospeso', v && { ...v, q: Date.now() }); const x = this.segreto('sospeso', null); return x && Date.now() - x.q < 10 * MINUTO ? x : null; }, detti: [], frase: '', ...altro };
  }
  async vedi(req) { // «che cosa vedi?»: l'immagine va al modello e non viene conservata
    const ora = Date.now(); this.freno = (this.freno || []).filter((q) => q > ora - MINUTO); if (this.freno.length >= 20) return no(429, 'Un momento: troppe domande insieme'); this.freno.push(ora);
    const b = await req.arrayBuffer(); if (b.byteLength < 500 || b.byteLength > 300000) return no(400, 'Immagine non valida'); if (!this.env.AI) return no(503, 'Il cervello non è ancora acceso');
    try { return si({ testo: await descrivi(this.env.AI, b) }); } catch (e) { console.error('Vedi', e?.message); return no(503, 'Adesso non riesco a descriverla: riprova tra poco.'); }
  }
  async vocabolario() { // nomi e parole tue, per capire meglio la voce
    if (!this.voc || Date.now() - this.voc.q > 10 * MINUTO) { const P = await this.leggiApp('parvis'); this.voc = { q: Date.now(), l: (P?.cats || []).map((x) => x.name) }; }
    return [...new Set([...this.dato('nomi', NOMI), 'sfizi', 'Parvis', 'servizio', ...(this.dato('persone', []) || []).map((x) => x?.n), 'iniziativa', 'promemoria', ...this.voc.l, ...this.dato('uscite', []).map((x) => x.n), ...(this.dato('scontro', {}).l || []).map((x) => x.n), ...this.dato('uso', []).filter((u) => u[0] === 'timer' && u[2]).map((u) => u[2].split('|')[0]), ...Object.keys(this.dato('spesa', { s: {} }).s || {}).slice(0, 15)].map((x) => String(x || '').trim()).filter(Boolean))];
  }
  async elenco(l) { this.parole ??= {}; if (!this.parole[l]) { const r = await this.env.ASSETS.fetch('https://k3/rime/' + (l === 'en' ? 'en' : 'it') + '.txt'); if (!r.ok) throw Error('rime'); this.parole[l] = (await r.text()).split('\n'); } return this.parole[l]; }
  async leggiApp(k) { try { return this.legame(k) ? await this.datiApp(k) : null; } catch (e) { console.warn('App', k, e?.message); return null; } }
  segreto(k, d) { const r = this.uno('SELECT v FROM segreti WHERE k = ?', k); return r ? JSON.parse(r.v) : d; }
  tieni(k, v) { this.sql.exec('INSERT OR REPLACE INTO segreti VALUES (?, ?)', k, JSON.stringify(v)); }

  // ---- scrivere nelle altre app: si salva solo se nel frattempo nessuno ha cambiato i dati, altrimenti si rilegge e si riprova
  async cambiaApp(k, f) {
    const L = this.legame(k), db = this.env[APP[k].db]; for (let i = 0; i < 4; i++) {
      const r = await db.prepare('SELECT json, updated FROM data WHERE user_id = ?').bind(L.id).first(); if (!r) return { errore: 'In ' + APP[k].n + ' non ci sono ancora dati.' }; const D = JSON.parse(r.json), x = f(D); if (x.errore) return x;
      const w = await db.prepare('UPDATE data SET json = ?, updated = ? WHERE user_id = ? AND updated = ?').bind(JSON.stringify(D), Math.max(Date.now(), r.updated + 1), L.id, r.updated).run(); if (w.meta?.changes === 1) return { ...x, dati: D };
    } return { errore: APP[k].n + ' sta salvando altro: riprova tra poco.' };
  }
  async scriviApp(k, f) { const r = await this.cambiaApp(k, f); if (r.x) { this.tieni('scritti', [...this.segreto('scritti', []), { k, id: r.x.id, q: Date.now(), t: r.testo, x: r.x }].slice(-30)); await this.sveglia(); const q = Date.now(); this.sql.exec('INSERT INTO diario (id, q, o, t, m) VALUES (?, ?, ?, ?, ?)', 'r-' + caso(6), q, new Intl.DateTimeFormat('it', { timeZone: this.fuso(), hour: 'numeric', minute: '2-digit' }).format(q), r.testo, .6); this.spargi('app', JSON.stringify({ t: 'cambiato', da: 'cervello' })); } return r; }
  async annulla() {
    const l = this.segreto('scritti', []), u = l.at(-1); if (!u || Date.now() - u.q > 864e5) return 'Non ho registrato niente nelle ultime 24 ore.'; if (!this.legame(u.k)) return APP[u.k].n + ' non è più collegata.';
    let c = true; const r = await this.cambiaApp(u.k, (D) => { const w = u.k === 'parvis' ? 'tx' : 'logs', n = D[w].length; D[w] = D[w].filter((x) => x.id !== u.id); c = D[w].length < n; return {}; }); if (r.errore) return r.errore; this.tieni('scritti', l.slice(0, -1)); return c ? 'Annullato: ' + u.t : 'Non c’era già più: ' + u.t;
  }
  // Se Parvis era aperta su dati vecchi può coprire la spesa appena segnata. Nella prima mezz'ora K3 ricontrolla e, una volta sola, la rimette
  async ricontrolla() {
    const l = this.segreto('scritti', []), ora = Date.now(); let cambiato = false; for (const s of l) { const passi = CONTROLLI.filter((m) => s.q + m * MINUTO <= ora).length; if (passi <= (s.c || 0)) continue; s.c = passi; cambiato = true; if (s.rif || !s.x || !this.legame(s.k) || ora - s.q > 45 * MINUTO) continue;
      let messo = false; try { await this.cambiaApp(s.k, (D) => { const w = s.k === 'parvis' ? 'tx' : 'logs'; messo = false; if (!Array.isArray(D[w]) || D[w].some((y) => y.id === s.id)) return { errore: 'c’è' }; D[w].push(s.x); messo = true; return {}; }); } catch (e) { console.warn('Ricontrollo', e?.message); continue; }
      if (messo) { s.rif = 1; await this.notifica({ tit: 'Registrazione rimessa', testo: s.t + ' ' + APP[s.k].n + ' l’aveva coperta con dati vecchi. Se l’avevi tolta tu, toglila di nuovo.', tag: s.id }); } }
    if (cambiato) { const vive = this.segreto('scritti', []); this.tieni('scritti', vive.map((v) => l.find((x) => x.id === v.id) ?? v)); }
  }
  spariti(k, D) { // Parvis salva tutto in blocco: se era aperta su dati vecchi può coprire una spesa. Meglio dirlo
    const l = this.segreto('scritti', []), w = k === 'parvis' ? 'tx' : 'logs', ora = Date.now(); if (!Array.isArray(D?.[w])) return ''; const via = l.filter((x) => x.k === k && ora - x.q < 3 * 864e5 && !D[w].some((y) => y.id === x.id)); if (!via.length) return ''; this.tieni('scritti', l.filter((x) => !via.includes(x)));
    return via.map((x) => x.t).join(' ') + ' In ' + APP[k].n + ' non c’è più: se non l’hai tolto tu, ridimmelo.';
  }

  // ---- riassunto del mattino e consigli
  async mattino() {
    const ora = Date.now(), tz = this.fuso(), oggi = giornoK(qui(ora, tz)), L = this.dato('luogo', null), prom = this.dato('prom', []).filter((p) => !p.v).map((p) => ({ t: p.t, q: attuale(p, ora, tz) })).filter((p) => giornoK(qui(p.q, tz)) === oggi);
    const [P, S, luogo] = await Promise.all([this.leggiApp('parvis'), this.leggiApp('servizio'), L ? Promise.race([meteo(L), new Promise((ok) => setTimeout(ok, 6000))]).catch(() => null) : null]); return mattino({ P, S, prom, luogo, usc: this.dato('uscite', []) }, ora, tz);
  }
  orari(ora, tz) { // quando parlare da solo, oggi
    const g = giornoK(qui(ora, tz)), h = this.dato('avvisi', {}).mattino?.h, l = [['mattino', /^\d\d:\d\d$/.test(h) ? h : '08:00'], ['consigli', '18:30']]; return l.map(([k, o]) => ({ k, g, q: daLocale(g + 'T' + o, tz) }));
  }
  async daSolo(k) {
    let tit, testo, sch; if (k === 'mattino') { const r = await this.mattino(); tit = 'Buongiorno'; testo = r.testo; sch = r.scheda; }
    else { const [P, S] = await Promise.all([this.leggiApp('parvis'), this.leggiApp('servizio')]), perso = [this.spariti('parvis', P), this.spariti('servizio', S)].filter(Boolean).join(' '), gia = this.segreto('consigli', {}), c = perso ? { tit: 'Controlla una registrazione', testo: perso } : consiglio({ P, S, usc: this.dato('uscite', []) }, gia, Date.now(), this.fuso()); if (!c) return; if (c.k) { gia[c.k] = Date.now(); this.tieni('consigli', Object.fromEntries(Object.entries(gia).filter(([, q]) => Date.now() - q < 40 * 864e5))); } ({ tit, testo } = c); sch = c.scheda; }
    if (sch) { this.spargi('k3', JSON.stringify(sch)); this.spargi('k3', JSON.stringify({ t: 'suono', frase: this.dato('avvisi', {})[k]?.s ?? SUONI[k] })); } else this.suona(k, tit); this.spargi('app', JSON.stringify({ t: 'avviso', k, testo: (k === 'mattino' ? '' : tit + '. ') + testo, sch })); await this.notifica({ tit, testo, tag: k });
  }
  salva(k, v) { if (CHIAVI.includes(k)) this.sql.exec('INSERT INTO dati VALUES (?, ?) ON CONFLICT (k) DO UPDATE SET v = excluded.v', k, JSON.stringify(v ?? null)); }

  // ---- le altre app: si collegano una volta con le loro credenziali, K3 tiene solo il numero dell'account e legge
  legame(k) { const r = Object.hasOwn(APP, k) && this.uno('SELECT v FROM segreti WHERE k = ?', 'app-' + k); return r ? JSON.parse(r.v) : null; }
  legami() { return Object.keys(APP).map((k) => ({ k, n: APP[k].n, email: this.legame(k)?.email || '', c: !!this.env[APP[k].db] })); }
  async collega(req) {
    const ip = this.frena(req), b = await corpo(req), k = String(b.app || ''), email = String(b.email || '').trim().toLowerCase(), A = Object.hasOwn(APP, k) && APP[k]; if (!A || !this.env[A.db]) return no(404, 'App non disponibile');
    const u = await this.env[A.db].prepare('SELECT id, email, hash, salt FROM users WHERE email = ?').bind(email).first(), p = await cifra(String(b.password || '').slice(0, 200), u?.salt ?? 'nessuno');
    if (!u) { console.warn('Collegamento', k, 'email sconosciuta'); return no(403, 'In ' + A.n + ' non esiste un account con questa email. Usa quella con cui entri in ' + A.n + ', può essere diversa da quella di K3.'); }
    if (!uguali(p, u.hash)) { console.warn('Collegamento', k, 'password diversa'); return no(403, 'L’email è giusta, ma la password non è quella di ' + A.n + '. Controlla che l’iPhone non abbia inserito quella di K3.'); }
    this.sql.exec('INSERT OR REPLACE INTO segreti VALUES (?, ?)', 'app-' + k, JSON.stringify({ id: u.id, email })); this.sql.exec('DELETE FROM tentativi WHERE ip = ?', ip); return si({ app: this.legami() });
  }
  async datiApp(k) { const L = this.legame(k), r = L && await this.env[APP[k].db].prepare('SELECT json FROM data WHERE user_id = ?').bind(L.id).first(); return r ? JSON.parse(r.json) : null; }

  // ---- registrazioni delle idee
  async voce(req, id) {
    if (req.method === 'GET') { const v = this.uno('SELECT tipo, b FROM voci WHERE id = ?', id); return v ? new Response(v.b, { headers: { 'content-type': v.tipo, 'cache-control': 'private, max-age=604800', 'content-disposition': 'attachment' } }) : no(404, 'Registrazione non trovata'); }
    if (req.method === 'DELETE') { this.sql.exec('DELETE FROM voci WHERE id = ?', id); return si(); }
    if (req.method !== 'PUT') return no(405, 'Richiesta non valida');
    const tipo = /^audio\/[\w.+-]{1,20}/.exec(req.headers.get('content-type') || '')?.[0]; if (!tipo) return no(400, 'Non è una registrazione');
    const b = await req.arrayBuffer(); if (!b.byteLength || b.byteLength > 1900000) return no(413, 'Registrazione troppo lunga');
    this.sql.exec('INSERT OR REPLACE INTO voci VALUES (?, ?, ?, ?)', id, tipo, Date.now(), b); return si();
  }

  // ---- avvisi: timer e promemoria suonano anche ad app chiusa
  async chiavi() { const r = this.uno("SELECT v FROM segreti WHERE k = 'push'"); if (r) return JSON.parse(r.v); const n = await nuoveChiavi(); this.sql.exec("INSERT OR IGNORE INTO segreti VALUES ('push', ?)", JSON.stringify(n)); return JSON.parse(this.uno("SELECT v FROM segreti WHERE k = 'push'").v); }
  async iscrivi(req) {
    const b = await corpo(req), e = String(b.endpoint || ''), k = b.keys || {}; if (!/^https:\/\/[^/\s]+\.[a-z]+\//.test(e) || e.length > 1000 || !/^[\w-]{80,100}$/.test(k.p256dh) || !/^[\w-]{16,40}$/.test(k.auth)) return no(400, 'Iscrizione non valida');
    this.sql.exec("INSERT OR REPLACE INTO segreti VALUES ('sito', ?)", new URL(req.url).origin); this.sql.exec('INSERT OR REPLACE INTO telefoni VALUES (?, ?, ?)', e, k.p256dh, k.auth); return si();
  }
  async notifica(dati) {
    const l = this.sql.exec('SELECT * FROM telefoni').toArray(); if (!l.length) return; const c = await this.chiavi(), sito = this.uno("SELECT v FROM segreti WHERE k = 'sito'")?.v;
    await Promise.all(l.map(async (t) => { try { const s = await spingi(t, dati, c, sito); if (s === 404 || s === 410) this.sql.exec('DELETE FROM telefoni WHERE endpoint = ?', t.endpoint); else if (s >= 400) console.warn('Notifica rifiutata', s); } catch (e) { console.warn('Notifica non partita', e); } }));
  }
  vuole(k) { return this.dato('avvisi', {})[k]?.on !== false; }
  suona(k, testo) { this.spargi('k3', JSON.stringify({ t: 'schermo', testo, ms: 12000 })); this.spargi('k3', JSON.stringify({ t: 'suono', frase: this.dato('avvisi', {})[k]?.s ?? SUONI[k] })); }
  primaVolta(id) { if (this.uno('SELECT id FROM mandati WHERE id = ?', id)) return false; this.sql.exec('INSERT INTO mandati VALUES (?, ?)', id, Date.now()); return true; }
  async sveglia() { // la prossima cosa in scadenza
    const ora = Date.now(), tz = this.fuso(), l = this.dato('timers', []).map((t) => t.fine).filter((q) => q > ora); for (const p of this.dato('prom', [])) if (!p.v) { const q = occorrenze(p, ora, tz).dopo; if (q) l.push(q); }
    for (const s of this.segreto('scritti', [])) if (!s.rif && s.x) for (const m of CONTROLLI) if (s.q + m * MINUTO > ora) l.push(s.q + m * MINUTO);
    for (const x of this.orari(ora, tz)) if (this.vuole(x.k)) l.push(x.q > ora ? x.q : piuGiorni(x.q, 1, tz));
    if (l.length) await this.ctx.storage.setAlarm(Math.min(...l)); else await this.ctx.storage.deleteAlarm();
  }
  async alarm() {
    await this.ricontrolla();
    const ora = Date.now() + 500, tz = this.fuso(), da = ora - 15 * MINUTO, l = [];
    for (const t of this.dato('timers', [])) if (t.fine <= ora && t.fine > da && this.primaVolta(t.id)) l.push(['timer', t.c === 'lavoro' ? 'Concentrazione finita' : t.c === 'pausa' ? 'Pausa finita' : t.n || 'Timer finito', t.c === 'lavoro' ? 'Alzati un attimo.' : t.c ? 'Quando vuoi, si riparte.' : 'Tempo scaduto.', t.id]);
    for (const p of this.dato('prom', [])) if (!p.v) { const q = occorrenze(p, ora, tz).prima; if (q && q > da && q > (p.fatto || 0) && this.primaVolta(p.id + q)) { l.push(['prom', p.t, 'Promemoria', p.id]); if (this.vuole('prom')) this.suona('prom', p.t); } }
    const soli = this.orari(ora, tz).filter((x) => this.vuole(x.k) && x.q <= ora && x.q > ora - 60 * MINUTO && this.primaVolta(x.k + '-' + x.g));
    this.sql.exec('DELETE FROM mandati WHERE q < ?', ora - 2 * 864e5); await this.sveglia();
    for (const [k, tit, testo, tag] of l) if (this.vuole(k)) await this.notifica({ tit, testo, tag });
    for (const x of soli) try { await this.daSolo(x.k); } catch (e) { console.error('Da solo', x.k, e?.message); }
  }
  async daFuori(m) { // messaggi di K3 e del Mac che valgono un avviso
    if (m.t === 'avviso' && Object.hasOwn(TITOLI, m.k)) {
      const q = Date.now(), testo = String(m.testo || TITOLI[m.k]).slice(0, 120), o = new Intl.DateTimeFormat('it', { timeZone: this.fuso(), hour: 'numeric', minute: '2-digit' }).format(q);
      this.sql.exec('INSERT INTO diario (id, q, o, t, m) VALUES (?, ?, ?, ?, ?)', 'c-' + caso(6), q, o, testo === TITOLI[m.k] ? testo : TITOLI[m.k] + ': ' + testo, .6); this.spargi('app', JSON.stringify({ t: 'cambiato', da: '' }));
      if (this.vuole(m.k)) { if (m.k !== 'chiama') this.suona(m.k, testo); await this.notifica({ tit: TITOLI[m.k], testo: m.testo ? testo : '' }); }
    } else if (m.t === 'stimolo' && ['arriva', 'bentornato'].includes(m.n) && this.vuole('prom')) for (const p of this.dato('prom', [])) if (p.v && p.q <= Date.now() && this.primaVolta(p.id + p.q)) { this.suona('prom', p.t); await this.notifica({ tit: p.t, testo: 'Me l’avevi chiesto per quando ti rivedevo.', tag: p.id }); }
  }

  // ---- il filo: app, K3 e Mac restano collegati qui e si passano messaggi JSON
  async filo(req) {
    if (req.headers.get('upgrade') !== 'websocket') return no(426, 'Serve un WebSocket');
    const u = this.utente(), a = (req.headers.get('authorization') || '').replace(/^Bearer /, ''); let ruolo = 'app';
    if (a) { ruolo = req.headers.get('x-ruolo'); if (!u || !uguali(a, u.chiave) || !['k3', 'mac', 'occhio'].includes(ruolo)) return no(401, 'Chiave non valida'); }
    else if (req.headers.get('origin') !== new URL(req.url).origin || !(await this.dentro(req))) return no(401, 'Devi entrare');
    else { const p = new URL(req.url).searchParams.get('ruolo'); if (p === 'guarda' || p === 'occhio') ruolo = p; if (p === 'occhio' && this.aperti('occhio').some((w) => w.deserializeAttachment()?.vero)) return no(409, 'L’occhio di K3 è già collegato'); } // un telefono o un computer può fare da occhio di prova
    if (ruolo === 'guarda' && this.aperti('guarda').length >= 3) return no(429, 'Stanno già guardando in tre');
    if (ruolo !== 'app' && ruolo !== 'guarda') for (const w of this.ctx.getWebSockets(ruolo)) w.close(4000, 'Sostituito');
    const { 0: fuori, 1: qui } = new WebSocketPair(); this.ctx.acceptWebSocket(qui, [ruolo]); qui.serializeAttachment({ vero: !!a, da: Date.now() }); this.presenze(); if (ruolo === 'occhio' || ruolo === 'guarda') this.occhio(); return new Response(null, { status: 101, webSocket: fuori });
  }
  aperti(r) { return this.ctx.getWebSockets(r).filter((w) => w.readyState === 1); }
  chi() { return { k3: this.aperti('k3').length > 0, mac: this.aperti('mac').length > 0, occhio: this.aperti('occhio').length > 0, ...this.segreto('k3v', {}), tempi: this.segreto('tempi', null) }; }
  spargi(ruolo, testo, tranne) { for (const w of this.aperti(ruolo)) if (w !== tranne) try { w.send(testo); } catch { /* già chiuso */ } }
  presenze() { this.spargi(undefined, JSON.stringify({ t: 'chi', ...this.chi() })); }
  // ---- la telecamera: le immagini passano di qui verso chi guarda e non vengono mai salvate. Se nessuno guarda, l'occhio è spento
  occhio() { const on = this.aperti('guarda').length > 0 && this.aperti('occhio').length > 0; this.spargi('occhio', JSON.stringify({ t: 'camera', on })); for (const r of ['k3', 'app']) this.spargi(r, JSON.stringify({ t: 'guardato', on: on ? 1 : 0 })); }
  immagine(m) {
    if (m.byteLength > 150000) return; const ora = Date.now(); let n = 0; this.volo ??= new Map(); for (const w of this.aperti('guarda')) {
      const v = this.volo.get(w) ?? { n: 0, q: ora }; this.volo.set(w, v); if (ora - v.q > 12000 || ora - (w.deserializeAttachment()?.da ?? 0) > 20 * MINUTO) { this.volo.delete(w); try { w.close(4001, 'Pausa'); } catch { /* già chiuso */ } continue; } // telefono bloccato o dimenticato acceso
      n++; if (v.n >= 3) continue; if (!v.n) v.q = ora; v.n++; try { w.send(m); } catch { /* già chiuso */ } }
    if (!n) this.occhio();
  }
  // ---- il droide vero: quando si collega dice la sua versione e riceve aspetto, parole insegnate e timer in corso, anche con l'app chiusa
  accoglie(ws, o) {
    this.tieni('k3v', { v: String(o.v || '').slice(0, 40), orecchie: o.voce ? 1 : 0 }); this.presenze(); const a = this.segreto('aspettoK3', { c: null, p: {} }); try { if (a.c) ws.send(JSON.stringify(a.c)); for (const x of Object.values(a.p)) ws.send(JSON.stringify(x)); const t = this.timerK3(); if (t) ws.send(JSON.stringify(t)); } catch { /* già chiuso */ }
  }
  ricordaAspetto(o) { // config e parole mandate dall'app
    if (o.t === 'orecchie') { this.tieni('k3v', { ...this.segreto('k3v', {}), orecchie: o.on ? 1 : 0 }); return this.presenze(); } if (o.t !== 'config' && o.t !== 'parola') return; const a = this.segreto('aspettoK3', { c: null, p: {} }), prima = JSON.stringify(a);
    if (o.t === 'config') a.c = { ...a.c, ...o }; else if (typeof o.id === 'string' && (Object.hasOwn(a.p, o.id) || Object.keys(a.p).length < 70)) a.p[o.id] = o; if (JSON.stringify(a) !== prima) this.tieni('aspettoK3', a);
  }
  timerK3() { const ora = Date.now(), l = this.dato('timers', []).filter((t) => t.fine > ora).sort((x, y) => x.fine - y.fine), s = (t) => Math.max(.1, (t.fine - ora) / 1000), n = (t) => (t.n || 'Timer').toUpperCase().slice(0, 14), [a, b, c] = l; return a ? { t: 'timer', sec: s(a), tot: a.dur, nome: n(a), suono: this.vuole('timer') ? (this.dato('avvisi', {}).timer?.s ?? SUONI.timer).join(' ') : '~1', ...(b && { s1: s(b), t1: b.dur, n1: n(b) }), ...(c && { s2: s(c), t2: c.dur, n2: n(c) }) } : null; }
  // la voce del droide arriva a pezzi mentre si parla (PCM mono a 16 kHz): alla fine della frase è già tutta qui
  async haSentito(ws) {
    const v = this.udito; this.udito = null; if (!v || v.n < 6400) return; const p = new Int16Array(v.n >> 1); let k = 0; for (const b of v.l) { p.set(new Int16Array(b.slice(0, b.byteLength & ~1)), k); k += b.byteLength >> 1; }
    let mx = 1; for (const x of p) mx = Math.max(mx, Math.abs(x)); const g = Math.min(12, 29000 / mx), w = new DataView(new ArrayBuffer(44 + k * 2)), t = (i, x) => { for (let j = 0; j < x.length; j++) w.setUint8(i + j, x.charCodeAt(j)); }; // chi parla piano si sente lo stesso
    t(0, 'RIFF'); w.setUint32(4, 36 + k * 2, true); t(8, 'WAVEfmt '); w.setUint32(16, 16, true); w.setUint16(20, 1, true); w.setUint16(22, 1, true); w.setUint32(24, 16000, true); w.setUint32(28, 32000, true); w.setUint16(32, 2, true); w.setUint16(34, 16, true); t(36, 'data'); w.setUint32(40, k * 2, true); for (let i = 0; i < k; i++) w.setInt16(44 + i * 2, p[i] * g, true);
    const manda = (o) => { try { ws.send(JSON.stringify(o)); } catch { /* si è scollegato */ } }; let o = {}; try { o = await (await this.cervello(new Request('https://k3/api/ascolta' + (v.sempre ? '?chiamato' : ''), { method: 'POST', headers: { authorization: 'Bearer ' + this.utente().chiave }, body: w.buffer }), 'ascolta')).json(); } catch (e) { console.error('Voce del droide', e?.message); o = { errore: 'Non riesco a pensare' }; }
    if (o.fw) { for (const x of o.fw) manda(x); return manda({ t: 'inteso', ok: 1 }); } if (v.sempre && (o.ignora || !o.errore)) return; manda({ t: 'pensa', on: 0 }); if (o.errore && !v.sempre) manda({ t: 'schermo', testo: o.errore, ms: 5000 }); else if (!v.sempre) manda({ t: 'testa', mossa: 'dubbio' });
  }
  async webSocketMessage(ws, m) {
    const [chi] = this.ctx.getTags(ws); if (chi === 'occhio') { if (typeof m !== 'string') this.immagine(m); return; }
    if (chi === 'guarda') { if (typeof m !== 'string' || m.length > 200) return; if (m === 'v') { const v = this.volo?.get(ws); if (v) { v.n = Math.max(0, v.n - 1); v.q = Date.now(); } return; } let o; try { o = JSON.parse(m); } catch { return; } if (o?.t === 'testa' && Number.isFinite(o.gira) && Number.isFinite(o.inclina)) this.spargi('occhio', JSON.stringify({ t: 'testa', gira: Math.max(-90, Math.min(90, o.gira)), inclina: Math.max(-20, Math.min(20, o.inclina)) })); return; }
    const da = chi; if (da === 'k3' && typeof m !== 'string') { const v = this.udito; if (v && v.n + m.byteLength <= 420000) { v.l.push(m); v.n += m.byteLength; } return; }
    if (typeof m !== 'string' || m.length > 4096) return; let o; try { o = JSON.parse(m); } catch { o = null; } if (da === 'k3' && o?.t === 'voce') { if (o.fine) return await this.haSentito(ws); this.udito = o.via ? null : { l: [], n: 0, sempre: !!o.chiamato }; return; } if (da === 'k3' && o?.t === 'sono') return this.accoglie(ws, o); if (da === 'app' && o && typeof o === 'object') this.ricordaAspetto(o);
    if (da === 'k3' && (o?.t === 'vivo' || o?.t === 'eco')) return this.spargi('app', m); // specchio: lo schermo di K3 in diretta, solo per l'app
    for (const r of ['app', 'k3', 'mac']) if (r !== da) this.spargi(r, m, ws);
    if (da !== 'app') { if (o && typeof o === 'object') await this.daFuori(o); }
  }
  webSocketClose(ws, c) { try { ws.close(c === 1005 || c === 1006 ? 1000 : c); } catch { /* già chiuso */ } this.volo?.delete(ws); this.presenze(); if (/occhio|guarda/.test(this.ctx.getTags(ws)[0])) this.occhio(); }
  webSocketError(ws) { this.volo?.delete(ws); this.presenze(); this.occhio(); }
}

class Errore extends Error { constructor(stato, m) { super(m); this.stato = stato; } }
async function corpo(req) {
  const t = await req.text(); if (t.length > 300000) throw new Errore(413, 'Troppi dati');
  try { const o = JSON.parse(t); if (o && typeof o === 'object') return o; } catch { /* sotto */ } throw new Errore(400, 'Richiesta non valida');
}
