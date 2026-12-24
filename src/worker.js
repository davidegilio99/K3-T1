// K3-T1, server. Un solo "Casa" (Durable Object con database SQLite) tiene account, dati e collegamenti.
import { DurableObject } from 'cloudflare:workers';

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
const CHIAVI = ['stile', 'eye', 'indole', 'timbro', 'reg', 'extra', 'mem', 'log', 'conta', 'giorno', 'dalle', 'tMin', 'fine', 'dur', 'cuore', 'audio'];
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
      CREATE INDEX IF NOT EXISTS diario_q ON diario (q);`);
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
    this.spargi('app', JSON.stringify({ t: 'cambiato', da: String(b.da || '').slice(0, 40) })); return si();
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
  webSocketMessage(ws, m) {
    if (typeof m !== 'string' || m.length > 4096) return; const [da] = this.ctx.getTags(ws);
    for (const r of ['app', 'k3', 'mac']) if (r !== da) this.spargi(r, m, ws);
  }
  webSocketClose(ws, c) { try { ws.close(c === 1005 || c === 1006 ? 1000 : c); } catch { /* già chiuso */ } this.presenze(); }
  webSocketError() { this.presenze(); }
}

class Errore extends Error { constructor(stato, m) { super(m); this.stato = stato; } }
async function corpo(req) {
  const t = await req.text(); if (t.length > 300000) throw new Errore(413, 'Troppi dati');
  try { const o = JSON.parse(t); if (o && typeof o === 'object') return o; } catch { /* sotto */ } throw new Errore(400, 'Richiesta non valida');
}
