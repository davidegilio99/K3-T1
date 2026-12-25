// Le altre app dell'utente. K3 legge, e aggiunge una voce solo quando glielo dici (aggiungiSpesa, aggiungiOre).
import { parvisEngine } from './parvis-conti.js';
import { scarto } from '../app/tempo.js';
import { scheda } from '../app/scheda.js';

export const APP = { parvis: { db: 'PARVIS', n: 'Parvis' }, servizio: { db: 'SERVIZIO', n: 'Servizio di campo' } };
const due = (n) => String(n).padStart(2, '0'), lim = (v, a, b) => Math.max(a, Math.min(b, v));
// data e ora del posto dove sta l'utente, come se il server fosse lì
export const qui = (t, tz) => new Date(t + scarto(t, tz)), giornoK = (d) => d.toISOString().slice(0, 10);
export const daLocale = (s, tz) => { const m = /^(\d{4})-(\d{2})-(\d{2})(?:[T ](\d{1,2}):(\d{2}))?/.exec(s || ''); if (!m) return null; const u = Date.UTC(+m[1], +m[2] - 1, +m[3], +(m[4] ?? 9), +(m[5] ?? 0)); const t = u - scarto(u, tz); return u - scarto(t, tz); };
export const giorniA = (k, t, tz) => Math.round((Date.parse(k + 'T00:00:00Z') - Date.parse(giornoK(qui(t, tz)) + 'T00:00:00Z')) / 864e5);
const MESI = ['gennaio', 'febbraio', 'marzo', 'aprile', 'maggio', 'giugno', 'luglio', 'agosto', 'settembre', 'ottobre', 'novembre', 'dicembre'];
export const dataTxt = (k) => { const [, m, d] = k.split('-').map(Number); return d + ' ' + MESI[m - 1]; };
const il = (k) => (/-(?:08|11)$/.test(k) ? 'l’' : 'il ') + dataTxt(k);
export const giorni = (n) => n === 1 ? '1 giorno' : n + ' giorni';
export const eur = (v) => { const n = Math.round((+v || 0) * 100) / 100, i = Number.isInteger(n) || Math.abs(n) >= 1000; const [a, b] = Math.abs(i ? Math.round(n) : n).toFixed(i ? 0 : 2).split('.'); return (n < 0 ? '-' : '') + a.replace(/\B(?=(\d{3})+$)/g, '.') + (b ? ',' + b : '') + ' €'; };
export const ore = (h) => { const m = Math.round(h * 60); return m % 60 ? Math.floor(m / 60) + ':' + due(m % 60) + ' h' : m / 60 + ' h'; };

export function bilancio(S, { cosa = 'sfizi', categoria = '', mese = 'corrente' } = {}, t, tz) {
  if (!S?.settings || !Array.isArray(S.tx)) return { testo: 'In Parvis non ci sono ancora dati.' };
  const l = qui(t, tz), E = parvisEngine(S, () => new Date(l.getUTCFullYear(), l.getUTCMonth(), l.getUTCDate(), l.getUTCHours(), l.getUTCMinutes()));
  const cur = E.curPeriod(), scorso = mese === 'scorso', p = scorso ? E.prevPeriod(cur) : cur, c = E.calc(p), M = E.MONTHS[p.lm], mancano = Math.max(0, E.daysUntil(cur.next));
  const stima = !scorso && !c.salConfirmed ? ' Lo stipendio di ' + M + ' non è ancora inserito: è una stima.' : '';
  if (cosa === 'stipendio') return { testo: mancano ? 'Lo stipendio arriva tra ' + giorni(mancano) + '.' : 'Lo stipendio arriva oggi.', scheda: scheda('conto', { tit: 'Stipendio', n: mancano, sub: dataTxt(E.ymd(cur.next)) }) };
  if (cosa === 'buoni') { const b = E.mealBal(), m = E.mealIn(cur); return { testo: `Buoni pasto: ${b}, cioè ${eur(b * E.mealV())}. Questo mese ne hai ricevuti ${m.rec} e usati ${m.used}.`, scheda: scheda('numero', { tit: 'Buoni pasto', val: String(b), sub: eur(b * E.mealV()), a: 'Usati ' + m.used, b: 'Ricevuti ' + m.rec }) }; }
  if (cosa === 'risparmi') { const y = E.yearData(p.ly), s = c.savings + c.extraSav; return { testo: `A ${M} hai messo da parte ${eur(s)}, nel ${p.ly} ${eur(y.tot.savings)}.` + stima, scheda: scheda('numero', { tit: 'Da parte a ' + M, val: eur(s), sub: 'Nel ' + p.ly + ' ' + eur(y.tot.savings) }) }; }
  if (cosa === 'recupero') { const L = E.excLedger(), o = L ? L.owe : 0; return o > 0 ? { testo: `Devi recuperare ${eur(o)}` + (L.months ? `, più o meno in ${L.months} mesi.` : '.'), scheda: scheda('numero', { tit: 'Da recuperare', val: eur(o), sub: L.months ? 'circa ' + L.months + (L.months === 1 ? ' mese' : ' mesi') : '', tono: 'attento' }) } : { testo: 'Non hai niente da recuperare.' }; }
  const N = (x) => String(x).toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '');
  if (cosa === 'categoria' && categoria) {
    const k = N(categoria), x = S.cats.find((q) => N(q.name) === k) ?? S.cats.find((q) => N(q.name).includes(k) || k.includes(N(q.name))); if (!x) return { testo: 'In Parvis non trovo la categoria ' + categoria + '. Ci sono: ' + S.cats.map((q) => q.name).join(', ') + '.' };
    const s = c.spent[x.id] || 0, b = +x.amount || 0; if (!b || x.kind === 'fun') return { testo: `${x.name} a ${M}: ${eur(s)}.`, scheda: scheda('numero', { tit: x.name, val: eur(s), sub: 'a ' + M }) };
    return { testo: `${x.name} a ${M}: ${eur(s)} su ${eur(b)}. ` + (b >= s ? `Restano ${eur(b - s)}.` : `Sei oltre di ${eur(s - b)}.`), scheda: scheda('anello', { tit: x.name, val: eur(Math.max(0, b - s)), sub: 'restano di ' + eur(b), a: 'Spesi ' + eur(s), p: (b - s) / b, tono: s > b ? 'male' : s > b * .85 ? 'attento' : 'bene' }) };
  }
  if (cosa === 'spese') { const top = S.cats.filter((x) => ['variable', 'fun'].includes(x.kind) && c.spent[x.id] > 0).sort((a, b) => c.spent[b.id] - c.spent[a.id]).slice(0, 4), max = top.length ? c.spent[top[0].id] : 1; return { testo: `Uscite di ${M}: ${eur(c.out)}. Fisse ${eur(c.fixed)}, variabili ${eur(c.varSpent)}, sfizi ${eur(c.fun)}. ` + top.map((x) => x.name + ' ' + eur(c.spent[x.id])).join(', '), scheda: scheda('lista', { tit: 'Spese ' + M, val: eur(c.out), v: top.map((x) => [x.name, eur(c.spent[x.id]), c.spent[x.id] / max]) }) }; }
  if (cosa === 'ultime') { const u = S.tx.filter((x) => x.type === 'out').sort((a, b) => b.date.localeCompare(a.date) || (b.ts || 0) - (a.ts || 0)).slice(0, 5); return u.length ? { testo: 'Ultime spese: ' + u.map((x) => (x.note || E.catOf(x.cat).name) + ' ' + eur(x.amount)).join(', '), scheda: scheda('lista', { tit: 'Ultime spese', v: u.map((x) => [x.note || E.catOf(x.cat).name, eur(x.amount), 0]) }) } : { testo: 'Nessuna spesa registrata.' }; }
  if (cosa === 'riepilogo') return { testo: `${M[0].toUpperCase() + M.slice(1)}: entrate ${eur(c.income)}, uscite ${eur(c.out)}, da parte ${eur(c.savings + c.extraSav)}, sfizi disponibili ${eur(c.residuo)}.` + stima, scheda: scheda('lista', { tit: 'Bilancio ' + M, v: [['Entrate', eur(c.income), 1], ['Uscite', eur(c.out), c.out / (c.income || 1)], ['Da parte', eur(c.savings + c.extraSav), (c.savings + c.extraSav) / (c.income || 1)], ['Sfizi liberi', eur(c.residuo), c.residuo / (c.income || 1)]] }) };
  // sfizi
  const r = c.residuo, b = c.budgetFun, al = mancano ? r / mancano : r, durata = Math.max(1, Math.round((cur.next - cur.start) / 864e5)), q = b > 0 ? r / b : 0;
  if (scorso) return { testo: `Sfizi di ${M}: spesi ${eur(c.fun)} su ${eur(b)}.`, scheda: scheda('anello', { tit: 'Sfizi ' + M, val: eur(r), sub: 'avanzati di ' + eur(b), p: q }) };
  return { testo: (r > 0 ? `Per gli sfizi ti restano ${eur(r)} su ${eur(b)}: circa ${eur(al)} al giorno per ${giorni(Math.max(1, mancano))}.` : c.savCut > 0 ? `Hai finito gli sfizi: ${eur(c.savCut)} sono già presi dai risparmi.` : 'Il budget sfizi è esaurito.') + stima, scheda: scheda('anello', { tit: 'Sfizi', val: eur(Math.max(0, r)), sub: 'restano di ' + eur(b), a: r > 0 ? eur(al) + ' al giorno' : 'Budget finito', b: giorni(mancano) + ' allo stipendio', p: q, tono: r <= 0 ? 'male' : q < mancano / durata * .7 ? 'attento' : 'bene' }) };
}

export function servizio(S, { cosa = 'mese' } = {}, t, tz) {
  if (!S || !Array.isArray(S.logs)) return { testo: 'In Servizio di campo non ci sono ancora dati.' };
  const l = qui(t, tz), Y = l.getUTCFullYear(), m = l.getUTCMonth(), k = Y + '-' + due(m + 1), oggi = giornoK(l), somma = (f) => S.logs.reduce((a, x) => a + (f(String(x.date)) ? +x.sec || 0 : 0), 0) / 3600, reg = S.profile?.type === 'reg';
  if (cosa === 'appuntamenti') { const hm = l.toISOString().slice(11, 16), e = (S.events || []).filter((x) => x?.date && (x.date > oggi || (x.date === oggi && (!x.time || x.time >= hm)))).sort((a, b) => (a.date + (a.time || '')).localeCompare(b.date + (b.time || ''))).slice(0, 4), g = (x) => { const n = giorniA(x.date, t, tz); return (n === 0 ? 'oggi' : n === 1 ? 'domani' : +x.date.slice(8) + '/' + +x.date.slice(5, 7)) + (x.time ? ' ' + x.time : ''); }; return e.length ? { testo: 'Prossimi appuntamenti: ' + e.map((x) => (x.title || 'Appuntamento') + ', ' + g(x)).join('; '), scheda: scheda('lista', { tit: 'Appuntamenti', v: e.map((x) => [x.title || 'Appuntamento', g(x), 0]) }) } : { testo: 'Nessun appuntamento in arrivo.' }; }
  if (cosa === 'territorio') { const T = (S.terr || []).find((x) => x.id == S.even?.t) || (S.terr || []).at(-1); if (!T) return { testo: 'Non c’è nessun territorio.' }; let tot = 0, f = 0; for (const v of T.streets || []) for (const b of v.bells || []) for (const r of b.rows || []) { tot++; if (r.d) f++; } return { testo: `Territorio ${T.name || ''}: ${tot ? Math.round(f / tot * 100) : 0}% fatto, ne mancano ${tot - f}.`, scheda: scheda('anello', { tit: 'Territorio', val: String(tot - f), sub: 'da fare di ' + tot, a: T.name || '', p: tot ? f / tot : 0 }) }; }
  if (cosa === 'settimana') { const v = []; for (let i = 6; i >= 0; i--) { const d = new Date(l - i * 864e5), g = giornoK(d); v.push(['dlmmgvs'[d.getUTCDay()].toUpperCase(), somma((x) => x === g)]); } const max = Math.max(...v.map((x) => x[1]), .01), tot = v.reduce((a, x) => a + x[1], 0); return { testo: 'Negli ultimi sette giorni ' + ore(tot) + '.', scheda: scheda('barre', { tit: 'Ultimi 7 giorni', val: ore(tot), v: v.map(([a, h]) => [a, h ? String(Math.round(h * 10) / 10).replace('.', ',') : '', h / max]) }) }; }
  if (cosa === 'anno') { const y0 = m >= 8 ? Y : Y - 1, da = y0 + '-09', a = y0 + 1 + '-08', fatte = somma((x) => x.slice(0, 7) >= da && x.slice(0, 7) <= a), meta = reg ? 600 : Object.entries(S.goals || {}).reduce((z, [q, v]) => z + (q >= da && q <= a ? +v || 0 : 0), 0); return meta ? { testo: `Quest’anno di servizio ${ore(fatte)} su ${meta}.`, scheda: scheda('anello', { tit: 'Anno di servizio', val: ore(fatte), sub: 'di ' + meta + ' h', a: ore(Math.max(0, meta - fatte)) + ' da fare', p: fatte / meta }) } : { testo: `Quest’anno di servizio ${ore(fatte)}.`, scheda: scheda('numero', { tit: 'Anno di servizio', val: ore(fatte) }) }; }
  const fatte = somma((x) => x.startsWith(k)), og = somma((x) => x === oggi), meta = reg ? 50 : +(S.goals || {})[k] || 0, fine = new Date(Date.UTC(Y, m + 1, 0)).getUTCDate(), rest = fine - l.getUTCDate() + (og ? 0 : 1);
  if (!meta) return { testo: `Questo mese ${ore(fatte)} di servizio, senza una meta impostata.`, scheda: scheda('numero', { tit: 'Servizio ' + MESI[m], val: ore(fatte), sub: og ? 'oggi ' + ore(og) : '' }) };
  const manca = Math.max(0, meta - fatte), al = rest ? manca / rest : manca;
  return { testo: manca ? `Questo mese ${ore(fatte)} su ${meta}. Mancano ${ore(manca)}` + (rest ? `, circa ${ore(al)} al giorno per ${giorni(rest)}.` : '.') : `Meta raggiunta: ${ore(fatte)} su ${meta}.`, scheda: scheda('anello', { tit: 'Servizio ' + MESI[m], val: ore(fatte), sub: 'di ' + meta + ' h', a: manca ? 'Mancano ' + ore(manca) : 'Meta raggiunta', b: manca && rest ? ore(al) + ' al giorno' : '', p: fatte / meta, tono: manca && fatte / meta < (l.getUTCDate() - 1) / fine * .75 ? 'attento' : 'bene' }) };
}

export function uscite(l, t, tz) {
  const f = l.filter((x) => /^\d{4}-\d{2}-\d{2}$/.test(x.d) && giorniA(x.d, t, tz) >= 0).sort((a, b) => a.d.localeCompare(b.d)); if (!f.length) return { testo: 'Non conosco ancora la data della prossima uscita. Dimmela così: «Boston esce il 15 gennaio».' };
  const n = giorniA(f[0].d, t, tz); return { testo: (n ? `Mancano ${giorni(n)} a ${f[0].n}, ${il(f[0].d)}.` : `Oggi esce ${f[0].n}!`) + (f[1] ? ` Poi ${f[1].n}, ${il(f[1].d)}.` : ''), scheda: scheda('conto', { tit: f[0].n, n, sub: 'esce ' + il(f[0].d), a: f[1] ? 'Poi ' + f[1].n : '' }) };
}

const CIELO = (c) => c === 0 ? 'sereno' : c <= 2 ? 'poco nuvoloso' : c === 3 ? 'coperto' : c <= 48 ? 'nebbia' : c <= 57 ? 'pioviggine' : c <= 67 ? 'pioggia' : c <= 77 ? 'neve' : c <= 82 ? 'rovesci' : c <= 86 ? 'neve' : 'temporale';
export async function meteo(L, { giorno = 0, citta = '' } = {}) {
  if (citta) { const o = await (await fetch('https://geocoding-api.open-meteo.com/v1/search?count=1&language=it&name=' + encodeURIComponent(citta))).json(), x = o.results?.[0]; if (!x) return { testo: 'Non trovo la città ' + citta + '.' }; L = { n: x.name, la: x.latitude, lo: x.longitude }; }
  if (!L) return { testo: 'Non so dove sei: scegli la città in Buongiorno, oppure dimmela.' };
  const o = await (await fetch(`https://api.open-meteo.com/v1/forecast?latitude=${L.la}&longitude=${L.lo}&current=temperature_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=auto&forecast_days=7`)).json(), D = o.daily, i = lim(Math.round(+giorno || 0), 0, 6), g = i === 0 ? 'oggi' : i === 1 ? 'domani' : dataTxt(D.time[i]), su = Math.round(D.temperature_2m_max[i]), giu = Math.round(D.temperature_2m_min[i]), p = D.precipitation_probability_max[i] ?? 0, c = i ? D.weather_code[i] : o.current.weather_code, v = i ? su : Math.round(o.current.temperature_2m);
  return { testo: `${L.n}, ${g}: ${CIELO(c)}, ` + (i ? '' : `ora ${v}°, `) + `da ${giu}° a ${su}°, pioggia ${p}%.`, scheda: scheda('meteo', { tit: L.n + ' ' + g, val: v + '°', sub: CIELO(c), a: giu + '° / ' + su + '°', b: 'Pioggia ' + p + '%', n: c }) };
}
export async function enciclopedia(voce) {
  const H = { headers: { 'user-agent': 'K3-T1 (app personale)' } }, r = await (await fetch('https://it.wikipedia.org/w/api.php?action=query&format=json&generator=search&gsrlimit=1&prop=extracts&exintro=1&explaintext=1&exchars=1100&gsrsearch=' + encodeURIComponent(voce), H)).json(), x = Object.values(r.query?.pages || {})[0];
  return { testo: x?.extract ? 'Da Wikipedia, voce ' + x.title + ': ' + x.extract : 'Wikipedia non ha una voce su ' + voce + '.' };
}
export function calcola(e) { // solo numeri e operazioni, niente eval
  const s = String(e).toLowerCase().replace(/\s+/g, '').replace(/,/g, '.').replace(/[x×]/g, '*').replace(/[:÷]/g, '/').replace(/\^/g, '**'); const T = s.match(/\d+(?:\.\d+)?|\*\*|[-+*/()%]/g); if (!T || T.join('') !== s) return null; let i = 0;
  const base = () => { const x = T[i++]; if (x === '-') return -base(); if (x === '+') return base(); if (x === '(') { const v = somma(); if (T[i++] !== ')') throw 0; return v; } const v = Number(x); if (!Number.isFinite(v)) throw 0; return v; };
  const uno = () => { let v = base(); while (T[i] === '%') { i++; v /= 100; } return v; }, pot = () => { const v = uno(); if (T[i] === '**') { i++; return v ** pot(); } return v; };
  const per = () => { let v = pot(); while (T[i] === '*' || T[i] === '/') v = T[i++] === '*' ? v * pot() : v / pot(); return v; }, somma = () => { let v = per(); while (T[i] === '+' || T[i] === '-') v = T[i++] === '+' ? v + per() : v - per(); return v; };
  try { const v = somma(); return i === T.length && Number.isFinite(v) ? Math.round(v * 1e6) / 1e6 : null; } catch { return null; }
}

// ---- registrare a voce. Lavorano sui dati dell'app e restituiscono anche che cosa hanno aggiunto, per poterlo annullare
const N = (x) => String(x || '').toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^a-z0-9]+/g, ' ').trim(), nuovoId = () => Date.now().toString(36) + Math.random().toString(36).slice(2, 7);
const FISSE = ['variable', 'fun'], scegli = (S) => S.cats.filter((c) => FISSE.includes(c.kind));
export function indovinaCategoria(S, nota, detta) { // per nome, oppure come l'hai messa l'ultima volta
  const l = scegli(S), w = N(detta), t = ' ' + N(nota) + ' '; if (w) { const c = l.find((x) => N(x.name) === w) ?? l.find((x) => N(x.name).includes(w) || w.includes(N(x.name))); if (c) return c; }
  const c = l.find((x) => N(x.name).length > 2 && t.includes(' ' + N(x.name) + ' ')); if (c) return c;
  const parole = t.split(' ').filter((x) => x.length > 3), voti = new Map(); if (!parole.length) return null;
  for (const x of S.tx.slice(-600)) if (x.type === 'out' && x.note && l.some((q) => q.id === x.cat)) { const n = ' ' + N(x.note) + ' '; if (parole.some((p) => n.includes(' ' + p + ' '))) voti.set(x.cat, (voti.get(x.cat) || 0) + 1); }
  const m = [...voti].sort((a, b) => b[1] - a[1])[0]; return m ? l.find((q) => q.id === m[0]) : null;
}
export function aggiungiSpesa(S, { importo, nota = '', categoria = '', data = '' }, t, tz) {
  if (!S?.settings || !Array.isArray(S.tx) || !Array.isArray(S.cats)) return { errore: 'In Parvis non ci sono ancora dati.' };
  const v = Math.round(+importo * 100) / 100, g = /^\d{4}-\d{2}-\d{2}$/.test(data) ? data : giornoK(qui(t, tz)); if (!(v > 0) || v > 100000) return { errore: 'Manca l’importo.' }; if (giorniA(g, t, tz) > 0) return { errore: 'Quella data non è ancora arrivata.' };
  if ((S.reports || []).some((r) => g >= r.start && g <= r.end)) return { errore: 'Quel mese in Parvis è già chiuso: aggiungila da lì.' };
  const c = indovinaCategoria(S, nota, categoria); if (!c) return { errore: 'Non so in che categoria metterla. Le categorie sono: ' + scegli(S).map((x) => x.name).join(', ') + '. Scegli quella giusta o chiedi all’utente.', dubbio: true, categorie: scegli(S).map((x) => x.name) };
  const x = { id: nuovoId(), date: g, note: String(nota).trim().slice(0, 60), ts: t, type: 'out', amount: v, cat: c.id }; S.tx.push(x); return { x, testo: `Segnati ${eur(v)} in ${c.name}` + (x.note ? ', ' + x.note : '') + '.', c };
}
export function aggiungiOre(S, { ore: h, data = '' }, t, tz) {
  if (!S || !Array.isArray(S.logs)) return { errore: 'In Servizio di campo non ci sono ancora dati.' };
  const sec = Math.round(+h * 60) * 60, g = /^\d{4}-\d{2}-\d{2}$/.test(data) ? data : giornoK(qui(t, tz)); if (!(sec > 0) || sec > 16 * 3600) return { errore: 'Mancano le ore.' }; if (giorniA(g, t, tz) > 0) return { errore: 'Quella data non è ancora arrivata.' };
  const x = { id: t, date: g, sec }; S.logs.push(x); return { x, testo: `Segnate ${ore(sec / 3600)} di servizio` + (giorniA(g, t, tz) ? ', ' + dataTxt(g) : '') + '.' };
}

// ---- la giornata in una schermata
const GIORNI7 = ['Domenica', 'Lunedì', 'Martedì', 'Mercoledì', 'Giovedì', 'Venerdì', 'Sabato'];
export function mattino({ P, S, prom, luogo, usc }, t, tz) { // prom: [{t, q}] di oggi, luogo: risposta di meteo()
  const d = qui(t, tz), oggi = giornoK(d), v = [], righe = []; let sm;
  if (luogo?.scheda) righe.push(luogo.testo);
  const ev = (S?.events || []).filter((e) => e?.date === oggi).map((e) => ({ t: e.title || 'Appuntamento', h: e.time || '' })), im = [...prom.map((p) => ({ t: p.t, h: qui(p.q, tz).toISOString().slice(11, 16) })), ...ev].sort((a, b) => a.h.localeCompare(b.h));
  for (const x of im.slice(0, 2)) v.push([x.t, x.h]); if (im.length > 2) v[1] = ['Altri impegni', String(im.length - 1)]; righe.push(im.length ? 'Impegni: ' + im.map((x) => x.t + (x.h ? ' ' + x.h : '')).join(', ') + '.' : 'Nessun impegno.');
  try { if (S && (sm = servizio(S, {}, t, tz)).scheda?.b) { v.push(['Servizio al giorno', sm.scheda.b.replace(' al giorno', '')]); righe.push(sm.testo); } } catch (e) { console.warn('mattino', e); }
  try { if (P) { const b = bilancio(P, { cosa: 'sfizi' }, t, tz); if (b.scheda) { v.push(['Sfizi al giorno', / al giorno/.test(b.scheda.a) ? b.scheda.a.replace(' al giorno', '') : '0 €']); righe.push(b.testo); } } } catch (e) { console.warn('mattino', e); }
  const u = uscite(usc, t, tz); if (u.scheda) { v.push([u.scheda.tit[0] + u.scheda.tit.slice(1).toLowerCase(), u.scheda.n ? giorni(u.scheda.n) : 'oggi']); righe.push(u.testo); }
  const m = luogo?.scheda; return { testo: righe.join(' '), scheda: scheda('mattino', { tit: GIORNI7[d.getUTCDay()] + ' ' + dataTxt(oggi), val: m?.val, sub: m?.a, n: m?.n, v: v.length ? v : [['Giornata libera', '']], ms: 20000 }) };
}

// ---- consigli: al massimo uno al giorno, solo se serve davvero. Restituisce { k, pausa in giorni, tit, testo, scheda }
export function consiglio({ P, S, usc }, gia, t, tz) {
  const libero = (k, g) => !gia[k] || t - gia[k] > g * 864e5, l = qui(t, tz), gg = l.getUTCDate();
  for (const x of usc) if (/^\d{4}-\d{2}-\d{2}$/.test(x.d)) { const n = giorniA(x.d, t, tz), k = 'u' + x.id + '-' + x.d + '-' + n; if ([30, 14, 7, 3, 1, 0].includes(n) && libero(k, 5)) { const r = uscite([x], t, tz); return { k, tit: n ? (n === 1 ? 'Domani esce ' : 'Tra ' + giorni(n) + ' esce ') + x.n : 'Oggi esce ' + x.n + '!', testo: n > 7 ? 'Buon momento per preparare i post.' : n > 1 ? 'Controlla copertina, link e post.' : n ? 'Ultimi controlli.' : 'In bocca al lupo.', scheda: r.scheda }; } }
  try { const r = P && bilancio(P, { cosa: 'sfizi' }, t, tz), c = r?.scheda; if (c?.tono === 'male' && libero('sfizi0', 25)) return { k: 'sfizi0', tit: 'Sfizi finiti', testo: r.testo, scheda: c }; if (c?.tono === 'attento' && libero('sfizi0', 5) && libero('sfizi', 5)) return { k: 'sfizi', tit: 'Stai spendendo in fretta', testo: r.testo, scheda: c }; } catch (e) { console.warn('consiglio', e); }
  try { const r = S && gg > 7 && servizio(S, {}, t, tz); if (r?.scheda?.tono === 'attento' && libero('servizio', 5)) return { k: 'servizio', tit: 'Sei indietro col servizio', testo: r.testo, scheda: r.scheda }; } catch (e) { console.warn('consiglio', e); }
  return null;
}

// ---- rime: parole vere, dalle più usate. L'italiano si guarda dalla fine scritta, l'inglese dal suono
const senza = (w) => w.normalize('NFD').replace(/[\u0300-\u036f]/g, '');
export function rimeIt(elenco, parola, quante = 24) {
  const w = String(parola).toLowerCase().replace(/[^a-zàèéìòù]/g, ''); if (w.length < 2) return []; const tronca = /[àèéìòù]$/.test(w), fine = tronca ? [w.slice(-2), w.slice(-1)] : [/[aeiou][^aeiou]*[aeiou]+$/.exec(w)?.[0] ?? w.slice(-3), w.slice(-3)], visti = new Set([w]), l = [];
  for (const f of fine) { if (f.length < (tronca ? 1 : 3) || l.length >= quante) continue; const c = []; for (const x of elenco) if (x.endsWith(f) && !visti.has(x)) c.push(x); // le più vicine nel suono prima, poi le più comuni
    const piu = w.slice(-f.length - 1); c.sort((a, b) => b.endsWith(piu) - a.endsWith(piu)); const vicine = c.filter((x) => x.endsWith(piu)).slice(0, quante / 2 | 0), altre = c.filter((x) => !x.endsWith(piu)); for (const x of [...vicine, ...altre]) { if (l.length >= quante) break; visti.add(x); l.push(x); } }
  return l;
}
export function rimeEn(gruppi, parola, quante = 24) { const w = String(parola).toLowerCase().replace(/[^a-z']/g, ''), g = gruppi.find((x) => (' ' + x + ' ').includes(' ' + w + ' ')); return g ? g.split(' ').filter((x) => x !== w && x.length > 1).slice(0, quante) : []; }

// ---- regole di D&D 2024: System Reference Document 5.2 da Open5e, in inglese
export async function regole({ tipo = 'spells', cerca = '' }) {
  const T = { incantesimo: 'spells', condizione: 'conditions', mostro: 'creatures', oggetto: 'magicitems', arma: 'weapons', regola: 'rules' }[tipo] || 'spells', k = String(cerca).trim().slice(0, 60); if (!k) return { testo: 'Dimmi che cosa cerco' };
  const r = await fetch(`https://api.open5e.com/v2/${T}/?limit=8&document__key=srd-2024&name__icontains=${encodeURIComponent(k)}`, { headers: { accept: 'application/json' }, signal: AbortSignal.timeout(9000) }); if (!r.ok) throw Error('Open5e ' + r.status);
  const l = (await r.json()).results || [], x = l.find((y) => y.name?.toLowerCase() === k.toLowerCase()) ?? l.sort((a, b) => a.name.length - b.name.length)[0]; if (!x) return { testo: 'Non c’è nelle regole libere 2024 (SRD 5.2). Non inventare: di’ di guardare il Manuale.' };
  const nome = (v) => v && typeof v === 'object' ? (Array.isArray(v) ? v.map(nome).join(', ') : v.name ?? v.key ?? JSON.stringify(v).slice(0, 120)) : v, campi = ['level', 'school', 'casting_time', 'range_text', 'range', 'duration', 'concentration', 'saving_throw_ability', 'damage_roll', 'damage_types', 'armor_class', 'hit_points', 'challenge_rating', 'speed', 'rarity', 'requires_attunement'];
  const testi = x.desc || (x.descriptions || []).filter((d) => !d.document || /2024/.test(nome(d.document) + JSON.stringify(d.document))).map((d) => d.desc).join(' ') || '';
  return { testo: `SRD 5.2 (2024), ${x.name}. ` + campi.filter((c) => x[c] != null && x[c] !== '' && x[c] !== false).map((c) => c + ': ' + nome(x[c])).join('; ') + '. ' + testi.slice(0, 1500) + (x.higher_level ? ' Higher level: ' + x.higher_level.slice(0, 250) : ''), nome: x.name };
}
