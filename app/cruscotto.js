// Che cosa mostrare sulla Dashboard, e in che ordine: urgenza, abitudini, ora del giorno.
import { forza, solito } from './abitudini.js';
export const fascia = (t) => { const h = new Date(t).getHours(); return h >= 5 && h < 11 ? 0 : h >= 11 && h < 18 ? 1 : h >= 18 && h < 22 ? 2 : 3; };
// quanto conta ogni riquadro di mattina, di giorno, di sera, di notte (22-5)
const PESO = { momento: [95, 34, 46, 95], timer: [22, 38, 42, 8], prom: [52, 28, 26, 30], spesa: [14, 28, 30, 4], idee: [16, 22, 24, 36], conc: [32, 40, 10, 4], umore: [20, 21, 40, 26], diario: [9, 15, 38, 40], insieme: [10, 12, 29, 14], detto: [15, 14, 16, 12], memoria: [7, 9, 8, 7], davanti: [6, 7, 6, 3], rete: [3, 5, 4, 2], chiama: [8, 13, 14, 3] };
export const CARTE = Object.keys(PESO);
// quel che apri di solito a quest'ora sale; "vivo" è l'urgenza del momento (0 niente, 300 adesso)
export const ordina = ({ uso, scelte, vivo, t }) => CARTE.map((k) => {
  const f = forza(uso, k, t), v = vivo[k] || 0, sc = scelte[k];
  return { k, p: PESO[k][fascia(t)] + Math.min(70, f * 14) + v + (sc === 'si' ? 60 : 0), urge: v >= 150, solito: solito(uso, k, t), fissa: sc === 'si', mai: sc === 'no' && v < 150 };
}).sort((a, b) => a.mai - b.mai || b.p - a.p);
export const inVista = (l, n = 7) => { const ok = l.filter((c) => !c.mai), si = new Set(ok.slice(0, n).map((c) => c.k)); for (const c of ok) if (c.fissa || c.urge) si.add(c.k); return ok.filter((c) => si.has(c.k)); };
