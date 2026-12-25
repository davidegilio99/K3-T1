// Dadi e iniziativa per D&D: li usano l'app e il cervello.
import { scheda } from './scheda.js';
const caso = (n) => { const m = Math.floor(4294967296 / n) * n, a = new Uint32Array(1); do crypto.getRandomValues(a); while (a[0] >= m); return a[0] % n + 1; }; // ogni faccia ha la stessa probabilità
const segno = (n) => (n < 0 ? ' - ' : ' + ') + Math.abs(n);
export function leggiDadi(f) { // «2d6+3», «d20 -1», «4d6 + 1d8 + 2»
  const s = String(f || '').toLowerCase().replace(/\s+/g, '').replace(/^\+/, ''); if (!/^(?:\d{0,2}d\d{1,3}|\d{1,3})(?:[+-](?:\d{0,2}d\d{1,3}|\d{1,3}))*$/.test(s)) return null; const g = []; let m = 0, tot = 0;
  for (const p of s.match(/[+-]?[^+-]+/g)) { const v = p[0] === '-' ? -1 : 1, x = p.replace(/^[+-]/, ''), d = x.split('d'); if (d.length === 1) m += v * +x; else { const n = +(d[0] || 1), c = +d[1]; if (n < 1 || c < 2) return null; tot += n; g.push({ n, c, v }); } }
  return g.length && tot <= 40 ? { g, m } : null;
}
export function tira({ formula = '1d20', vantaggio = '', nome = '' } = {}) {
  const f = leggiDadi(formula); if (!f) return { testo: 'Non capisco i dadi: scrivili così, 2d6+3.' };
  const uno = f.g.length === 1 && f.g[0].n === 1 && f.g[0].c === 20 && f.g[0].v > 0, doppio = uno && ['vantaggio', 'svantaggio'].includes(vantaggio), l = []; let somma = f.m;
  if (doppio) { const a = caso(20), b = caso(20); l.push(a, b); somma += vantaggio === 'vantaggio' ? Math.max(a, b) : Math.min(a, b); } else for (const g of f.g) for (let i = 0; i < g.n; i++) { const x = caso(g.c); l.push(x); somma += g.v * x; }
  const puro = somma - f.m, critico = uno && puro === 20, nullo = uno && puro === 1, che = f.g.map((g, i) => (i || g.v < 0 ? (g.v < 0 ? '-' : '+') : '') + (g.n > 1 ? g.n : '') + 'd' + g.c).join('') + (f.m ? segno(f.m).replace(/ /g, '') : '');
  const dettaglio = (doppio ? 'usciti ' + l.join(' e ') : l.length > 1 ? l.slice(0, 12).join(' + ') + (l.length > 12 ? '…' : '') : String(l[0])) + (f.m ? segno(f.m) : '');
  return { tot: somma, l, critico, nullo, testo: (nome ? nome + ': ' : '') + somma + (critico ? ', venti naturale!' : nullo ? ', uno naturale.' : '') + (l.length > 1 || f.m ? ' (' + dettaglio + ')' : ''), scheda: scheda('dado', { tit: (nome || che) + (doppio ? ' ' + vantaggio : ''), n: f.g[0].c, val: String(somma), sub: critico ? 'VENTI NATURALE' : nullo ? 'UNO NATURALE' : l.length > 1 || f.m ? dettaglio : '', a: nome ? che : '', tono: nullo ? 'male' : critico ? 'attento' : 'bene', ms: 9000 }) };
}
// scontro: { l: [{ n, v }], i: di chi è il turno, r: round }
export const VUOTO = { l: [], i: 0, r: 1 };
const nomeDi = (n) => String(n || '').replace(/\s+/g, ' ').trim().slice(0, 20);
export function mettiInScontro(s, nuovi) { const di = s.l[s.i]?.n, l = s.l.filter((x) => !nuovi.some((y) => nomeDi(y.n).toLowerCase() === x.n.toLowerCase())); for (const x of nuovi) if (nomeDi(x.n)) l.push({ n: nomeDi(x.n), v: Math.round(Math.max(-20, Math.min(99, +x.v || 0))) }); l.sort((a, b) => b.v - a.v); return { l: l.slice(0, 20), i: s.r > 1 || s.i ? Math.max(0, l.findIndex((x) => x.n === di)) : 0, r: s.r }; }
export function toglieDaScontro(s, n) { const k = s.l.findIndex((x) => x.n.toLowerCase() === nomeDi(n).toLowerCase()); if (k < 0) return s; const l = s.l.filter((_, j) => j !== k); let i = k < s.i ? s.i - 1 : s.i, r = s.r; if (i >= l.length) { i = 0; if (l.length) r++; } return { l, i, r }; }
export function prossimo(s) { if (!s.l.length) return s; const i = s.i + 1; return i >= s.l.length ? { ...s, i: 0, r: s.r + 1 } : { ...s, i }; }
export function schedaTurno(s) { const n = s.l.length; if (!n) return null; const x = s.l[s.i], y = s.l[(s.i + 1) % n]; return scheda('numero', { tit: 'Round ' + s.r, val: x.n, sub: n > 1 ? 'Poi ' + y.n : '', a: 'Iniziativa ' + x.v, b: n + (n === 1 ? ' in campo' : ' in campo'), ms: 30000 }); }
