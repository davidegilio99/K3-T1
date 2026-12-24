// K3-T1, server. Un solo "Casa" (Durable Object con database SQLite) tiene account, dati e collegamenti.
import { DurableObject } from 'cloudflare:workers';
import { nuoveChiavi, spingi } from './avvisi.js';
import { occorrenze } from '../app/tempo.js';

export default {
  async fetch(req, env) {
    const u = new URL(req.url);
    if (!u.pathname.startsWith('/api/')) return env.ASSETS.fetch(req);
    // le richieste che cambiano qualcosa devono partire dall'app stessa
    if (req.method !== 'GET' && req.headers.get('origin') !== u.origin) return no(403, 'Richiesta non valida');
    return env.CASA.getByName('casa').fetch(req);
  },
};

const GIORNI = 180, MINUTO = 60000;
const CHIAVI = ['stile', 'eye', 'indole', 'timbro', 'reg', 'extra', 'mem', 'log', 'conta', 'giorno', 'dalle', 'tMin', 'fine', 'dur', 'cuore', 'audio', 'fuso', 'timers', 'spesa', 'prom', 'idee', 'uso', 'carte', 'luogo', 'avvisi', 'fuoco', 'cMin'];
const SUONI = { timer: ['allarme', 'allarme'], prom: ['ehi', 'guarda'], chiama: ['ehi', 'ehi'], campanello: ['pericolo', 'ehi'], mac: ['fatto', 'ecco'] }, TITOLI = { chiama: 'Qualcuno ti chiama', campanello: 'Campanello', mac: 'Il Mac ha finito' };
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
      const token = await this.dentro(req);
      if (!token) return no(401, 'Devi entrare');
      if (m === 'POST esci') { this.sql.exec('DELETE FROM sessioni WHERE token = ?', token); return si({}, { 'set-cookie': biscotto('', 0) }); }
      if (m === 'GET dati') return si(this.leggi());
      if (m === 'PATCH dati') return await this.scrivi(req);
      if (m === 'GET chiave') return si({ chiave: this.utente().chiave });
      if (m === 'POST password') return await this.cambia(req, token);
      const voce = /^voce\/([a-z0-9]{4,24})$/.exec(via); if (voce) return await this.voce(req, voce[1]);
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
    if (b.dati && ('timers' in b.dati || 'prom' in b.dati || 'fuso' in b.dati)) await this.sveglia();
    this.spargi('app', JSON.stringify({ t: 'cambiato', da: String(b.da || '').slice(0, 40) })); return si();
  }
  dato(k, altro) { const r = this.uno('SELECT v FROM dati WHERE k = ?', k); return (r && JSON.parse(r.v)) ?? altro; }
  fuso() { const f = this.dato('fuso'); try { new Intl.DateTimeFormat('it', { timeZone: f }); return f || 'Europe/Rome'; } catch { return 'Europe/Rome'; } }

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
    if (l.length) await this.ctx.storage.setAlarm(Math.min(...l)); else await this.ctx.storage.deleteAlarm();
  }
  async alarm() {
    const ora = Date.now() + 500, tz = this.fuso(), da = ora - 15 * MINUTO, l = [];
    for (const t of this.dato('timers', [])) if (t.fine <= ora && t.fine > da && this.primaVolta(t.id)) l.push(['timer', t.c === 'lavoro' ? 'Concentrazione finita' : t.c === 'pausa' ? 'Pausa finita' : t.n || 'Timer finito', t.c === 'lavoro' ? 'Alzati un attimo.' : t.c ? 'Quando vuoi, si riparte.' : 'Tempo scaduto.', t.id]);
    for (const p of this.dato('prom', [])) if (!p.v) { const q = occorrenze(p, ora, tz).prima; if (q && q > da && q > (p.fatto || 0) && this.primaVolta(p.id + q)) { l.push(['prom', p.t, 'Promemoria', p.id]); if (this.vuole('prom')) this.suona('prom', p.t); } }
    this.sql.exec('DELETE FROM mandati WHERE q < ?', ora - 2 * 864e5); await this.sveglia();
    for (const [k, tit, testo, tag] of l) if (this.vuole(k)) await this.notifica({ tit, testo, tag });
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
    if (a) { ruolo = req.headers.get('x-ruolo'); if (!u || !uguali(a, u.chiave) || !['k3', 'mac'].includes(ruolo)) return no(401, 'Chiave non valida'); }
    else if (req.headers.get('origin') !== new URL(req.url).origin || !(await this.dentro(req))) return no(401, 'Devi entrare');
    if (ruolo !== 'app') for (const w of this.ctx.getWebSockets(ruolo)) w.close(4000, 'Sostituito');
    const { 0: fuori, 1: qui } = new WebSocketPair(); this.ctx.acceptWebSocket(qui, [ruolo]); this.presenze(); return new Response(null, { status: 101, webSocket: fuori });
  }
  aperti(r) { return this.ctx.getWebSockets(r).filter((w) => w.readyState === 1); }
  chi() { return { k3: this.aperti('k3').length > 0, mac: this.aperti('mac').length > 0 }; }
  spargi(ruolo, testo, tranne) { for (const w of this.aperti(ruolo)) if (w !== tranne) try { w.send(testo); } catch { /* già chiuso */ } }
  presenze() { this.spargi(undefined, JSON.stringify({ t: 'chi', ...this.chi() })); }
  async webSocketMessage(ws, m) {
    if (typeof m !== 'string' || m.length > 4096) return; const [da] = this.ctx.getTags(ws);
    for (const r of ['app', 'k3', 'mac']) if (r !== da) this.spargi(r, m, ws);
    if (da !== 'app') { let o; try { o = JSON.parse(m); } catch { return; } if (o && typeof o === 'object') await this.daFuori(o); }
  }
  webSocketClose(ws, c) { try { ws.close(c === 1005 || c === 1006 ? 1000 : c); } catch { /* già chiuso */ } this.presenze(); }
  webSocketError() { this.presenze(); }
}

class Errore extends Error { constructor(stato, m) { super(m); this.stato = stato; } }
async function corpo(req) {
  const t = await req.text(); if (t.length > 300000) throw new Errore(413, 'Troppi dati');
  try { const o = JSON.parse(t); if (o && typeof o === 'object') return o; } catch { /* sotto */ } throw new Errore(400, 'Richiesta non valida');
}
