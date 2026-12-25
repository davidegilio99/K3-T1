// Date dei promemoria. Lo usano sia l'app sia il server, così suonano alla stessa ora.
const G = 864e5;
export const scarto = (t, tz) => { // millisecondi tra ora locale e UTC in quel momento
  const p = {}; for (const x of new Intl.DateTimeFormat('en-US', { timeZone: tz, hourCycle: 'h23', year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric', second: 'numeric' }).formatToParts(t)) p[x.type] = +x.value;
  return Date.UTC(p.year, p.month - 1, p.day, p.hour, p.minute, p.second) - Math.floor(t / 1000) * 1000;
};
// stesso orario, k giorni dopo, anche a cavallo dell'ora legale
export const piuGiorni = (q, k, tz) => { const t = q + k * G; return t + scarto(q, tz) - scarto(t, tz); };
const vale = (t, r, tz) => { if (r !== 'feriali') return true; const g = new Date(t + scarto(t, tz)).getUTCDay(); return g > 0 && g < 6; };
// p: { q: primo momento, r: '' | 'giorno' | 'feriali' | 'settimana', fatto: ultimo fatto }
export const occorrenze = (p, ora, tz) => {
  if (!p.r) return p.q <= ora ? { prima: p.q, dopo: null } : { prima: null, dopo: p.q };
  const passo = p.r === 'settimana' ? 7 : 1, n = Math.floor((ora - p.q) / G / passo); let prima = null, dopo = null;
  for (let k = Math.max(0, n - 4); k <= Math.max(0, n) + 5; k++) { const t = piuGiorni(p.q, k * passo, tz); if (!vale(t, p.r, tz)) continue; if (t <= ora) prima = t; else { dopo = t; break; } }
  return { prima, dopo };
};
// il momento che conta adesso: quello passato e non ancora fatto, altrimenti il prossimo
export const attuale = (p, ora, tz) => { const { prima, dopo } = occorrenze(p, ora, tz); return prima != null && prima > (p.fatto || 0) ? prima : dopo ?? prima ?? p.q; };
