// Insegnare un suono a K3 con la bocca: si fischia o si canticchia, e qui diventa un disegno. La registrazione non viene salvata né spedita.
import { VOCI } from './parole.js';
const lim = (v, a, b) => Math.max(a, Math.min(b, v)), mediana = (l) => [...l].sort((a, b) => a - b)[l.length >> 1];
export const conVoce = (s, v) => { s.v = v || 'f'; return s; };
// altezza di un pezzetto di suono (YIN): restituisce [hertz, quanto è pulita da 0 a 1]
function altezza(x, a, W, fs) {
  const min = Math.floor(fs / 4500), max = Math.min(Math.floor(fs / 85), W); let somma = 0, prima = 0, val = 9, prec = 1, scesa = false; const d = new Float32Array(max + 2); d[0] = 1;
  for (let l = 1; l <= max; l++) { let s = 0; for (let i = 0; i < W; i += 2) { const e = x[a + i] - x[a + i + l]; s += e * e; } somma += s; d[l] = somma ? s * l / somma : 1; }
  for (let l = min; l < max; l++) { if (d[l] < .16 && d[l] <= d[l + 1]) { prima = l; val = d[l]; scesa = true; break; } if (d[l] < val) { val = d[l]; prec = l; } }
  if (!scesa) prima = prec; const p = d[prima - 1] ?? 1, q = d[prima], r = d[prima + 1] ?? 1, k = p + r - 2 * q; return [fs / (prima + (k > 0 ? (p - r) / (2 * k) : 0)), 1 - val];
}
export function dalSuono(x, fs) { // campioni -> tratti [[ms, altezza 0-100], ...] con la loro voce
  const W = Math.round(fs * .023), H = Math.round(fs * .01), L = Math.floor(fs / 85) + 2, n = Math.floor((x.length - W - L) / H), F = []; let picco = 0; if (n < 4) return [];
  for (let i = 0; i < n; i++) { const a = i * H; let e = 0, z = 0; for (let j = 1; j < W; j++) { const v = x[a + j]; e += v * v; if (v * x[a + j - 1] < 0) z++; } e = Math.sqrt(e / W); picco = Math.max(picco, e); F.push({ e, z: z * fs / 2 / W }); }
  if (picco < .006) return []; const soglia = Math.max(.004, picco * .1);
  F.forEach((f, i) => { if (f.e < soglia) return; const [hz, c] = altezza(x, i * H, W, fs); f.t = c > .6 ? 1 : 2; f.o = Math.log2(f.t === 1 ? hz : lim(f.z, 200, 6000)); });
  for (let i = 1; i < n - 1; i++) if (F[i].t && F[i - 1].t && F[i + 1].t && F[i - 1].t === F[i + 1].t) { F[i].t = F[i - 1].t; F[i].o = mediana([F[i - 1].o, F[i].o, F[i + 1].o]); } // via gli errori isolati
  const T = []; let s = null; F.forEach((f, i) => { if (!f.t) { s = null; return; } if (!s || f.t !== s.t || (f.t === 1 && Math.abs(f.o - s.l[s.l.length - 1][1]) > .42)) T.push(s = { t: f.t, l: [] }); s.l.push([i * 10, f.o]); });
  const buoni = T.filter((q) => q.l.length >= (q.t === 1 ? 4 : 6)).slice(0, 14); if (!buoni.length) return [];
  const puliti = buoni.filter((q) => q.t === 1).flatMap((q) => q.l.map((p) => p[1])), centro = puliti.length ? mediana(puliti) : 0, da = buoni[0].l[0][0], ult = buoni[buoni.length - 1].l, dur = ult[ult.length - 1][0] + 10 - da, k = dur > 1490 ? 1490 / dur : 1;
  return buoni.map((q) => { let v = q.t === 1 ? 'f' : 'u', l = q.l; const mc = q.t === 1 ? centro : mediana(l.map((p) => p[1]));
    if (v === 'f' && l.length > 14) { // vibra? si contano i cambi di direzione attorno alla linea media
      const liscia = l.map((p, i) => { const w = l.slice(Math.max(0, i - 6), i + 7); return [p[0], w.reduce((a, b) => a + b[1], 0) / w.length]; }), sc = l.map((p, i) => p[1] - liscia[i][1]); let giri = 0; for (let i = 1; i < sc.length; i++) if (sc[i] * sc[i - 1] < 0) giri++;
      const forza = Math.sqrt(sc.reduce((a, b) => a + b * b, 0) / sc.length), hz = giri / 2 / (l.length * .01); if (forza > .05 && hz > 5 && hz < 22) { v = 't'; l = liscia; } }
    return conVoce(l.map(([t, o]) => [Math.round((t - da) * k), lim(Math.round(62 + (o - mc) * 32), 5, 98)]), v); });
}
export const inventa = () => { // un suono a caso, ma con un capo e una coda
  const r = Math.random, q = 'ffnntvuc', n = 2 + Math.floor(r() * 3), l = []; let t = 0, p = 45 + r() * 30;
  for (let i = 0; i < n; i++) { const v = q[Math.floor(r() * q.length)], d = v === 'n' || v === 't' ? 160 + r() * 220 : v === 'v' ? 140 + r() * 200 : 50 + r() * 200, z = lim(p + (r() - .45) * 60, 24, 97), s = [[Math.round(t), Math.round(p)]]; if (v === 'f' && r() < .6) s.push([Math.round(t + d * .5), Math.round(lim(p + (r() - .35) * 60, 20, 98))]); s.push([Math.round(t + d), Math.round(z)]); l.push(conVoce(s, v)); p = lim(z + (r() - .5) * 30, 30, 90); t += d + 20 + r() * 50; }
  return l;
};
export const orecchio = {
  async fischia() {
    if (this.fis) return this.fis(); if (!navigator.mediaDevices?.getUserMedia || typeof MediaRecorder === 'undefined') return this.setState({ avviso: 'Qui il microfono non è disponibile: disegna il suono.' });
    let via = false; this.fis = () => { via = true; }; this.setState({ avviso: '', fisSu: 'apre' }); this.audio(); this.fw({ t: 'ferma' }); try { if (navigator.audioSession) navigator.audioSession.type = 'play-and-record'; } catch (e) { /* iPhone vecchio */ }
    const basta = (avviso) => { this.fis = null; this.audio(); this.setState({ fisSu: '', ...(avviso && { avviso }) }); };
    let st; try { st = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } }); } catch (e) { return basta('K3 non può usare il microfono: controlla il permesso in Impostazioni dell’iPhone.'); }
    if (via || this.state.tab !== 'disegna') { st.getTracks().forEach((t) => t.stop()); return basta(); }
    const tipo = ['audio/mp4', 'audio/webm;codecs=opus', 'audio/webm'].find((t) => MediaRecorder.isTypeSupported(t)), R = new MediaRecorder(st, { ...(tipo && { mimeType: tipo }), audioBitsPerSecond: 128000 }), pezzi = [];
    const fine = () => { if (R.state !== 'inactive') R.stop(); }; this.fis = fine; const tm = setTimeout(fine, 3000);
    R.ondataavailable = (e) => { if (e.data.size) pezzi.push(e.data); };
    R.onstop = async () => { clearTimeout(tm); st.getTracks().forEach((t) => t.stop()); let l = [];
      try { const b = await this.ac.decodeAudioData(await new Blob(pezzi, { type: R.mimeType }).arrayBuffer()); l = dalSuono(b.getChannelData(0), b.sampleRate); } catch (e) { return basta('Non riesco a leggere il suono: riprova.'); }
      if (this.state.tab !== 'disegna') return basta(); if (!l.length) return basta('Non ho sentito niente: avvicinati e riprova.'); basta(); this.setState({ strokes: l }, () => setTimeout(() => this.suono([l]), 350)); };
    R.start(); this.setState({ fisSu: 'su' });
  },
};
export const valoriOrecchio = (app, S) => ({
  voci: Object.entries(VOCI).map(([k, [n, x]]) => { const on = S.penna === k; return { n, x, on, bg: on ? 'var(--acc)' : 'var(--carta)', c: on ? 'var(--su)' : 'var(--t2)', ring: on ? 'inset 0 0 0 2px var(--anello)' : 'inset 0 0 0 1px var(--filo)', go: () => app.setState({ penna: k }, () => { if (!S.strokes.length) app.suono([[conVoce([[0, 50], [170, 82], [330, 66]], k)]]); }) }; }),
  vocePenna: VOCI[S.penna][0] + ': ' + VOCI[S.penna][1] + '.', cambiaTutti: S.strokes.some((s) => (s.v || 'f') !== S.penna), cambiaTuttiN: S.strokes.length === 1 ? 'Rifallo con questa voce' : 'Rifai tutto con questa voce', cambiaTuttiGo: () => { const l = S.strokes.map((s) => conVoce([...s], S.penna)); app.setState({ strokes: l }, () => app.suono([l])); },
  fisN: S.fisSu === 'su' ? 'Ti ascolto… Fermo' : S.fisSu ? 'Un attimo…' : 'Fischialo tu', fisSu: !!S.fisSu, fisBg: S.fisSu ? 'var(--acc)' : 'var(--carta)', fisC: S.fisSu ? 'var(--su)' : 'var(--t2)', fisGo: () => app.fischia(), inventaGo: () => { const l = inventa(); app.setState({ strokes: l, avviso: '' }, () => app.suono([l])); },
});
// quanto è alta la voce che parla, in hertz (0 se non si capisce): serve solo a distinguere un bambino da un adulto. Va bene anche sul server
export function altezzaVoce(x, fs) {
  const W = Math.round(fs * .032), max = Math.floor(fs / 78), min = Math.floor(fs / 520), n = Math.floor((x.length - W - max) / W); if (n < 5) return 0; const E = []; let picco = 0;
  for (let i = 0; i < n; i++) { let e = 0; for (let j = 0; j < W; j += 2) e += x[i * W + j] ** 2; E.push(e); picco = Math.max(picco, e); } if (!(picco > 0)) return 0;
  const forti = E.map((e, i) => i).filter((i) => E[i] > picco * .06), passo = Math.max(1, Math.floor(forti.length / 70)), H = [], d = new Float32Array(max + 2);
  for (let q = 0; q < forti.length; q += passo) { const a = forti[q] * W; let somma = 0, t = 0; for (let l = 1; l <= max; l++) { let s = 0; for (let i = 0; i < W; i += 2) { const e = x[a + i] - x[a + i + l]; s += e * e; } somma += s; d[l] = somma ? s * l / somma : 1; } for (let l = min; l < max; l++) if (d[l] < .18 && d[l] <= d[l + 1]) { t = l; break; } if (t > min) H.push(fs / t); }
  return H.length < 8 ? 0 : Math.round(mediana(H));
}
