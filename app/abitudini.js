// K3 impara a che ora usi le cose. Ogni uso è [che cosa, quando, valore]; contano di più quelli recenti,
// alla stessa ora e nello stesso tipo di giorno (feriale o fine settimana).
const G = 864e5, FINESTRA = 1.5;
const ora = (t) => { const d = new Date(t); return d.getHours() + d.getMinutes() / 60; }, festa = (t) => [0, 6].includes(new Date(t).getDay()), giorno = (t) => { const d = new Date(t); return d.getFullYear() * 400 + d.getMonth() * 31 + d.getDate(); };
const lontano = (a, b) => { const d = Math.abs(a - b); return Math.min(d, 24 - d); };
export const segna = (uso, k, q = Date.now(), v) => { const ult = uso.findLast((u) => u[0] === k && u[2] === v); if (ult && q - ult[1] < 30 * 60000) return uso; return [...uso, v == null ? [k, q] : [k, q, v]].filter((u) => q - u[1] < 60 * G).slice(-400); };
export const forza = (uso, k, t) => { let s = 0; for (const u of uso) if (u[0] === k && u[1] <= t) s += Math.exp(-(t - u[1]) / (21 * G)) * Math.exp(-((lontano(ora(u[1]), ora(t)) / FINESTRA) ** 2)) * (festa(u[1]) === festa(t) ? 1 : .4); return s; };
const giorniVicini = (uso, k, h) => new Set(uso.filter((u) => u[0] === k && lontano(ora(u[1]), h) <= FINESTRA).map((u) => giorno(u[1]))).size;
// si parla di abitudine solo dopo tre giorni diversi alla stessa ora
export const solito = (uso, k, t) => giorniVicini(uso.filter((u) => t - u[1] < 28 * G), k, ora(t)) >= 3;
export const oraTipica = (uso, k) => { let n = 2, h = null; const mie = uso.filter((u) => u[0] === k); for (const u of mie) { const c = giorniVicini(mie, k, ora(u[1])); if (c > n) { n = c; h = ora(u[1]); } } if (h == null) return null; const vic = mie.map((u) => ora(u[1])).filter((x) => lontano(x, h) <= FINESTRA).map((x) => x - h > 12 ? x - 24 : h - x > 12 ? x + 24 : x), m = (Math.round(vic.reduce((a, b) => a + b, 0) / vic.length * 4) / 4 + 24) % 24; return { giorni: n, ora: Math.floor(m) + ':' + String(Math.round(m % 1 * 60)).padStart(2, '0') }; };
// i valori più usati (per esempio "Pasta|9"), prima quelli tipici di quest'ora
export const valori = (uso, k, t, quanti) => { const m = new Map(); for (const u of uso) if (u[0] === k && u[2] != null) m.set(u[2], (m.get(u[2]) || 0) + Math.exp(-(t - u[1]) / (30 * G)) * (.3 + Math.exp(-((lontano(ora(u[1]), ora(t)) / 2) ** 2)))); return [...m].sort((a, b) => b[1] - a[1]).slice(0, quanti).map(([v]) => v); };
