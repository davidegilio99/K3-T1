// Il cervello, lato app: quando una frase non è un comando semplice la manda al server (src/cervello.js),
// ascolta la voce, collega le altre app e tiene le uscite musicali.
import { capisci, diretto } from './capisce.js';
import { altezzaVoce } from './orecchio.js';
import { incontro, comandi, colBimbo } from './incontri.js';

export const iniziale = { attesa: '', scelte: [], ascolto: '', appL: [], appK: '', appE: '', appP: '', appV: false, appErr: '', uscite: [], uscT: '', uscD: '', cueN: '', vedi: false };
const NOTE = /carezz|coccol|come stai|dormi|che or[ae]|ciao|\behi\b|buon ?giorno|buona ?(?:sera|notte)|\bball|voglio bene|ti amo|\bbrav|grazie|scusa|perdon|annui|destra|sinistra|stupid|brutt|cattiv|scem|odio|zitto|inutile/i;
// passo 0: prima dei comandi pratici. Passo 1: i comandi non l'hanno riconosciuta
export const daPensare = (s, passo) => {
  if (passo) return !(NOTE.test(s) && s.trim().split(/\s+/).length <= 4);
  if (diretto(s) || /^\s*(?:ehi\s+)?(?:k3[\s,:]+)?ricorda(?:ti)?\s+che\b/i.test(s)) return true;
  return capisci(s)?.k === 'meteo' && (/domani|settimana|weekend|luned|marted|mercoled|gioved|venerd|sabato|domenica/i.test(s) || /\b(?:a|ad|in|di) [A-ZÀ-Ù]/.test(s) || s.trim().split(/\s+/).length > 6);
};
const id = () => Date.now().toString(36) + Math.random().toString(36).slice(2, 6), ACCESO = { bg: 'var(--acc)', ring: 'inset 0 0 0 2px var(--anello)' }, SPENTO = { bg: 'var(--carta)', ring: 'inset 0 0 0 1px var(--filo)' };
const data = (k) => new Date(k + 'T12:00:00'), mancano = (k) => Math.round((data(k) - new Date().setHours(12, 0, 0, 0)) / 864e5);

// il backup di Cue: si cercano i progetti con un titolo e una data di uscita, senza prendere le attività da fare
export function leggiCue(o) {
  const l = [], visti = new Set(), T = ['title', 'titolo', 'name', 'nome'], D = /^(?:release|releasedate|release_date|releaseon|uscita|datauscita|data_uscita|date|data|out|due)$/i;
  const gira = (x, via, p) => {
    if (!x || typeof x !== 'object' || p > 8) return; if (Array.isArray(x)) { for (const y of x) gira(y, via, p + 1); return; }
    const t = T.map((k) => x[k]).find((v) => typeof v === 'string' && v.trim()), d = Object.entries(x).find(([k, v]) => D.test(k) && typeof v === 'string' && /^\d{4}-\d{2}-\d{2}/.test(v));
    if (t && d && !/task|todo|to_do|attiv|fare/i.test(via)) { const n = t.trim().slice(0, 40), k = n.toLowerCase(); if (!visti.has(k)) { visti.add(k); l.push({ id: id(), n, d: d[1].slice(0, 10), cue: 1 }); } }
    for (const [k, v] of Object.entries(x)) gira(v, k, p + 1);
  };
  gira(o, '', 0); return l;
}
// da qualunque registrazione del telefono a un WAV mono a 16 kHz, quello che il modello capisce sempre
async function wav(ac, blob) {
  const a = await ac.decodeAudioData(await blob.arrayBuffer()), n = Math.ceil(a.duration * 16000), off = new OfflineAudioContext(1, n, 16000), s = off.createBufferSource(); s.buffer = a; s.connect(off.destination); s.start();
  const c = (await off.startRendering()).getChannelData(0), hz = altezzaVoce(c, 16000), b = new DataView(new ArrayBuffer(44 + n * 2)), w = (p, t) => { for (let i = 0; i < t.length; i++) b.setUint8(p + i, t.charCodeAt(i)); };
  w(0, 'RIFF'); b.setUint32(4, 36 + n * 2, true); w(8, 'WAVEfmt '); b.setUint32(16, 16, true); b.setUint16(20, 1, true); b.setUint16(22, 1, true); b.setUint32(24, 16000, true); b.setUint32(28, 32000, true); b.setUint16(32, 2, true); b.setUint16(34, 16, true); w(36, 'data'); b.setUint32(40, n * 2, true);
  let max = 0; for (const x of c) max = Math.max(max, Math.abs(x)); const g = max > .001 ? Math.min(15, .9 / max) : 1; // se parli piano o da lontano si alza il volume
  for (let i = 0; i < n; i++) b.setInt16(44 + i * 2, Math.max(-1, Math.min(1, c[i] * g)) * 32767, true); return [b.buffer, hz];
}

export const pensiero = {
  // qualcuno si presenta: risponde subito, anche senza rete, e mai due volte uguale
  incM: {}, hz: 0,
  incontra(s) {
    const r = incontro(s, { persone: this.state.persone, hz: this.hz, mem: this.incM }); if (!r) return false; this.tocco(); this.piu('saluti'); this.dillo = 'Gli hai detto “' + s + '”. Ha risposto: '; for (const o of comandi(r)) this.fw(o);
    this.setState((x) => ({ emo: r.emo, ult: r.frase, dorme: false, testo: '', scambio: { io: 'Tu: ' + s, testo: r.testo }, log: [...x.log, { io: s, p: r.frase, t: r.testo, e: r.emo }].slice(-60) }), () => { if (this.eLog) this.eLog.scrollTop = 1e5; }); return true;
  },
  async pensa(s) {
    if (this.state.attesa) return this.setState({ avviso: 'Sto ancora pensando alla frase di prima.' }); this.setState({ avviso: '', scelte: [] }); const voce = !!this.daVoce; this.tocco(); this.piu('parole'); this.setState({ attesa: s, testo: '', dorme: false }, () => { if (this.eLog) this.eLog.scrollTop = 1e5; }); this.fw({ t: 'pensa', on: true });
    const gio = capisci(s)?.m === 'giorno'; if (gio) { this.segnaUso('momento'); this.segnaUso('m:giorno'); this.nota('Buongiorno'); }
    let r; try { clearTimeout(this.tP); await this.spedisci(); const st = (k) => this.K ? this.K.k3_stato(k) : .3; // prima arriva al server quello che hai appena cambiato
      r = await Promise.race([new Promise((_, no) => setTimeout(() => no(Object.assign(Error('Ci sto mettendo troppo: riprova tra poco.'), { stato: 1 })), 55000)), this.chiedi('cervello', 'POST', { testo: s, voce, bimbo: colBimbo(this.incM), animo: [st(0), st(1), st(2), !!st(3)], storia: this.state.log.slice(-6).map((x) => ({ io: x.io, t: x.t })) })]); if (!r || !Array.isArray(r.fw)) throw Error('Non ho ricevuto la risposta: riprova.');
    } catch (e) { if (e.stato === 401) { this.setState({ attesa: '' }); return this.fuori(); } const l = e.stato === 0 && this.esegui(s, s); if (l) { this.fw({ t: 'pensa', on: false }); return this.setState((x) => ({ attesa: '', log: [...x.log, { io: s, p: l[1], t: l[2], e: l[0] }].slice(-60) })); } r = { testo: e.message, emo: 'confuso', frase: ['boh'], fw: [{ t: 'pensa', on: false }, { t: 'faccia', e: 'confuso', ms: 5000 }, { t: 'suono', frase: ['boh'] }] }; }
    try { if (r.dati && Object.keys(r.dati).length) this.prendi(r.dati); this.dillo = 'Gli hai detto “' + s + '”. Ha risposto: '; for (const o of r.fw) this.fw(o); } catch (e) { console.error(e); } // qualunque cosa succeda, la risposta scritta arriva
    this.setState((x) => ({ attesa: '', scelte: r.scelte || [], emo: r.emo, ult: r.frase, scambio: { io: 'Tu: ' + s, testo: r.testo }, log: [...x.log, { io: r.capito || s, p: r.frase, t: r.testo, e: r.emo }].slice(-60) }), () => { for (const t of [0, 350]) setTimeout(() => { if (this.eLog) this.eLog.scrollTop = 1e5; }, t); });
  },
  // tocchi, parli, e si ferma da solo quando hai finito
  async ascoltaVoce() {
    if (this.reg2) return this.reg2.fine(); if (this.state.ascolto || this.state.attesa) return; if (!navigator.mediaDevices?.getUserMedia || typeof MediaRecorder === 'undefined') return this.setState({ avviso: 'Qui il microfono non è disponibile: scrivi.' });
    this.tocco(); this.setState({ avviso: '', ascolto: 'apre' }); this.fw({ t: 'ascolta', on: true }); // zitto da subito
    const C = window.AudioContext || window.webkitAudioContext, mio = this.ac?.state === 'running' ? null : new C(), ac = mio ?? this.ac; if (mio) mio.resume().catch(() => {}); try { if (navigator.audioSession) navigator.audioSession.type = 'play-and-record'; } catch (e) { /* iPhone vecchio */ }
    let st; try { st = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: true, channelCount: 1 } }); } catch (e) { this.fw({ t: 'ascolta', on: false }); mio?.close(); this.audio(); return this.setState({ ascolto: '', avviso: 'K3 non può usare il microfono: controlla il permesso in Impostazioni dell’iPhone.' }); }
    const tipo = ['audio/mp4', 'audio/webm;codecs=opus', 'audio/webm'].find((t) => MediaRecorder.isTypeSupported(t)), R = new MediaRecorder(st, { ...(tipo && { mimeType: tipo }), audioBitsPerSecond: 128000 }), pezzi = [], da = Date.now(); let an = null, nodo = null, buona = true, sentito = 0, zitto = da, fondo = .02;
    try { nodo = ac.createMediaStreamSource(st); an = ac.createAnalyser(); an.fftSize = 1024; nodo.connect(an); } catch (e) { /* senza livello si ferma con un tocco */ } const v = new Uint8Array(512);
    const fine = () => { if (R.state !== 'inactive') R.stop(); }, giro = setInterval(() => { const ora = Date.now(); if (an) { an.getByteTimeDomainData(v); let m = 0; for (const x of v) m += (x - 128) ** 2; m = Math.sqrt(m / v.length) / 128; fondo = Math.min(.05, m < fondo ? m : fondo * 1.004 + .00001); if (this.K) this.K.k3_mic(Math.min(1, m * 6)); if (m > Math.max(.01, fondo * 2.4)) { sentito++; zitto = ora; } if ((sentito > 3 && ora - zitto > 1900) || (sentito <= 3 && ora - da > 8000)) fine(); } if (ora - da > 25000) fine(); }, 60);
    this.reg2 = { fine, via: () => { buona = false; fine(); } }; R.ondataavailable = (e) => { if (e.data.size) pezzi.push(e.data); };
    R.onstop = async () => {
      clearInterval(giro); this.reg2 = null; nodo?.disconnect(); for (const t of st.getTracks()) t.stop(); this.fw({ t: 'ascolta', on: false }); this.audio(); if (!buona) { mio?.close(); return this.setState({ ascolto: '' }); } if (an && sentito <= 3) { mio?.close(); return this.setState({ ascolto: '', avviso: 'Non ho sentito niente: riprova più vicino.' }); }
      this.setState({ ascolto: 'capisce' }); this.fw({ t: 'pensa', on: true });
      try { const [b, hz] = await wav(ac, new Blob(pezzi, { type: R.mimeType || 'audio/mp4' })), r = await fetch('/api/ascolta?solo', { method: 'POST', headers: { 'content-type': 'audio/wav' }, body: b }), o = await r.json().catch(() => ({})); if (!r.ok) throw Error(o.errore || 'Non riesco a capire la voce'); this.fw({ t: 'pensa', on: false }); this.setState({ ascolto: '', ...(!o.frase && { avviso: 'Non ho capito: riprova.' }) }); if (o.frase) { this.daVoce = true; this.hz = hz; this.parla(o.frase); this.daVoce = false; this.hz = 0; } }
      catch (e) { this.fw({ t: 'pensa', on: false }); this.setState({ ascolto: '', avviso: e instanceof TypeError ? 'Sei senza rete: riprova tra poco.' : e.message }); } mio?.close();
    }; R.start(250); this.setState({ ascolto: 'sente' });
  },
  async guardaApp(zitto) { try { const r = await this.chiedi('app'); this.setState({ appL: r.app }); } catch (e) { if (!zitto) this.setState({ avviso: e.message }); } },
  async collegaApp(k) { if (!this.state.appE.trim() || !this.state.appP) return this.setState({ appErr: 'Scrivi email e password.' }); this.setState({ avviso: '', appErr: '', occupato: true }); try { const r = await this.chiedi('app', 'POST', { app: k, email: this.state.appE, password: this.state.appP }); this.setState({ appL: r.app, appK: '', appP: '', appV: false }); this.tocco(); this.fw({ t: 'faccia', e: 'felice', ms: 4000 }); this.fw({ t: 'suono', frase: ['fatto', 'ecco'] }); } catch (e) { this.setState({ appErr: e.message }); } this.setState({ occupato: false }); },
  async scollegaApp(k) { try { const r = await this.chiedi('app', 'DELETE', { app: k }); this.setState({ appL: r.app, avviso: '' }); } catch (e) { this.setState({ avviso: e.message }); } },
  async importaCue(e) {
    const c = e.target, f = c.files?.[0]; if (!f) return; let l; try { l = leggiCue(JSON.parse(await f.text())); } catch (x) { l = null; } c.value = '';
    if (!l) return this.setState({ avviso: 'Questo file non è un backup di Cue.' }); if (!l.length) return this.setState({ avviso: 'Nel backup non ci sono progetti con una data di uscita.' });
    this.setState((s) => ({ avviso: '', cueN: l.length === 1 ? 'Importata 1 uscita da Cue.' : 'Importate ' + l.length + ' uscite da Cue.', uscite: [...s.uscite.filter((x) => !x.cue && !l.some((y) => y.n.toLowerCase() === x.n.toLowerCase())), ...l].slice(-40) })); this.fw({ t: 'suono', frase: ['fatto'] });
  },
};

export function valoriPensiero(app, S, tab) {
  const campo = (k) => (e) => app.setState({ [k]: e.target.value }), chiede = (t) => () => { app.setState({ tab: 'parla' }); app.parla(t); }, su = S.ascolto === 'sente';
  const T = { parvis: ['Sfizi, spese, stipendio, buoni pasto. K3 legge, e segna una spesa solo se glielo dici.', 'Quanto resta?', 'Quanto mi resta per gli sfizi?'], servizio: ['Ore del mese e dell’anno, appuntamenti, territorio. K3 legge, e segna le ore solo se glielo dici.', 'Come sono messo?', 'Come sono messo col servizio questo mese?'] };
  return {
    attesa: S.attesa, conScelte: S.scelte.length > 0, senzaScelte: !S.scelte.length, scelteL: S.scelte.map((n) => ({ n, go: () => app.pensa(n) })), ascoltaGo: () => app.ascoltaVoce(), ascoltaSu: su, ascoltaN: su ? 'Ho finito di parlare' : 'Parla a K3', ascoltaP: su ? 'Ti ascolto' : S.ascolto ? 'Un momento' : 'Scrivi a K3', ascoltaBg: (su ? ACCESO : SPENTO).bg, ascoltaC: su ? 'var(--su)' : 'var(--t)', ascoltaRing: (su ? ACCESO : SPENTO).ring, ascoltaD: su ? 'M8 8h10v10H8z' : 'M13 3a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V6a3 3 0 0 0-3-3zM6 12.500a7 7 0 0 0 14 0M13 19.500V23',
    appL: (tab === 'app' ? S.appL : []).map(({ k, n, email }) => { const ap = S.appK === k; return { n, x: email || 'Non collegata', c: email ? 'var(--lk)' : 'var(--tt)', d: T[k][0], si: !!email, no: !email && !ap, modulo: !email && ap, prova: chiede(T[k][2]), provaN: T[k][1], via: () => app.scollegaApp(k), apri: () => app.setState({ appK: k, appE: S.appE || S.email, appP: '', appV: false, appErr: '', avviso: '' }), collega: (e) => { e.preventDefault(); if (!S.occupato) app.collegaApp(k); }, emailN: 'Email di ' + n, passN: 'Password di ' + n, btn: S.occupato ? 'Controllo…' : 'Collega ' + n }; }),
    appE: S.appE, setAppE: campo('appE'), appP: S.appP, setAppP: campo('appP'), appErr: S.appErr, appT: S.appV ? 'text' : 'password', appVn: S.appV ? 'Nascondi' : 'Mostra', appVgo: () => app.setState({ appV: !S.appV }),
    uscL: [...S.uscite].sort((a, b) => a.d.localeCompare(b.d)).map((x) => { const n = mancano(x.d); return { n: x.n, c: n < 0 ? 'var(--tt)' : 'var(--t)', q: n === 0 ? 'oggi' : n === 1 ? 'domani' : n > 0 ? 'tra ' + n + ' giorni' : data(x.d).toLocaleDateString('it-IT', { day: 'numeric', month: 'short', year: 'numeric' }), via: () => app.setState((s) => ({ uscite: s.uscite.filter((y) => y.id !== x.id) })) }; }), uscN: S.uscite.length ? '' : 'Nessuna',
    uscT: S.uscT, setUscT: campo('uscT'), uscD: S.uscD, setUscD: campo('uscD'), uscAgg: (e) => { e.preventDefault(); const n = S.uscT.trim(); if (!n || !S.uscD) return app.setState({ avviso: 'Scrivi il titolo e scegli la data.' }); app.setState((s) => ({ uscite: [...s.uscite.filter((y) => y.n.toLowerCase() !== n.toLowerCase()), { id: id(), n, d: s.uscD }].slice(-40), uscT: '', uscD: '', avviso: '' })); app.fw({ t: 'suono', frase: ['fatto'] }); },
    cueFile: (e) => app.importaCue(e), cueTxt: S.cueN || 'Cue tiene i dati solo sul telefono: apri Cue, Profilo, Esporta backup, poi scegli qui quel file. Rifallo quando cambi una data.',
  };
}
