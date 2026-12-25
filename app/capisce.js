// Capisce le richieste pratiche scritte (o dette, quando ci sarà il Mac) e le trasforma in azioni.
const NOTI = ['pasta', 'riso', 'forno', 'pizza', 'tè', 'the', 'uova', 'uovo', 'lavatrice', 'asciugatrice', 'lavastoviglie', 'caffè', 'torta', 'pane', 'patate', 'verdure', 'pollo', 'arrosto', 'sugo', 'zuppa'];
const GIORNI = ['domenica', 'lunedì', 'martedì', 'mercoledì', 'giovedì', 'venerdì', 'sabato'];
const su = (s) => s.charAt(0).toUpperCase() + s.slice(1), pulito = (s) => s.replace(/[.!?]+$/, '').replace(/\s+/g, ' ').trim();
const ART = /^(?:il|lo|la|i|gli|le|un|una|uno|del|dello|della|dei|degli|delle|l['’])\s*/i;
const PAROLE = { un: 1, uno: 1, una: 1, due: 2, tre: 3, quattro: 4, cinque: 5, sei: 6, sette: 7, otto: 8, nove: 9, dieci: 10, dodici: 12, quindici: 15, venti: 20, trenta: 30, quaranta: 40, "mezz'ora": 30 };
const numeri = (s) => s.replace(/mezz['’ ]?ora/gi, '30 minuti').replace(/un['’]ora/gi, '1 ora').replace(/\b(uno?|una|due|tre|quattro|cinque|sei|sette|otto|nove|dieci|dodici|quindici|venti|trenta|quaranta)\b(?=\s+(?:minut|or[ae]\b|second))/gi, (w) => PAROLE[w.toLowerCase()]);
const elenco = (s) => pulito(s).split(/\s*,\s*|\s+e\s+/).map((x) => su(x.replace(ART, '').trim())).filter(Boolean);
const minuti = (n, u = '') => /^(or|h)/.test(u) ? n * 60 : /^s/.test(u) ? n / 60 : n;

function timer(s, noti) {
  const conT = /\btimer\b/.test(s), pezzi = s.split(/\s*,\s*|\s+e\s+/), l = [];
  for (const x of pezzi) {
    const m = /(\d+(?:[.,]\d+)?)\s*(minut[oi]|min\b|or[ae]\b|h\b|second[oi]|sec\b)?/.exec(x); if (!m) return null;
    const nome = (x.slice(0, m.index) + ' ' + x.slice(m.index + m[0].length)).replace(/\b(metti|mettimi|imposta|avvia|fai|fammi|un|una|il|lo|la|i|gli|le|timer|da|di|per|tra|fra|a)\b/g, ' ').replace(/l['’]/g, ' ').replace(/[.!?]/g, '').replace(/\s+/g, ' ').trim();
    if (nome.split(' ').length > 3) return null; l.push({ n: su(nome), m: minuti(parseFloat(m[1].replace(',', '.')), m[2]), unita: !!m[2] });
  }
  const conosce = (n) => noti.includes(n.toLowerCase()); if (!(conT || l.every((x) => x.unita && (conosce(x.n) || l.length > 1)) || l.every((x) => conosce(x.n)))) return null;
  return l.length <= 5 && l.every((x) => x.m > 0 && x.m <= 600) ? { k: 'timer', l: l.map(({ n, m }) => ({ n, m })) } : null;
}
function quando(s, ora) { // toglie dal testo le parole di tempo e ne ricava il momento
  let q = null, r = '', vede = false, giorno = null, h = null, min = 0; const d = new Date(ora), prendi = (re, f) => { const m = re.exec(s); if (!m) return; s = (s.slice(0, m.index) + ' ' + s.slice(m.index + m[0].length)); f(m); };
  prendi(/\bogni (giorno|mattina|sera|settimana)\b|\btutti i giorni\b/, (m) => { r = m[1] === 'settimana' ? 'settimana' : 'giorno'; if (m[1] === 'mattina') h = 8; if (m[1] === 'sera') h = 20; });
  prendi(/\b(nei )?giorni feriali\b|\bdal lunedì al venerdì\b/, () => { r = 'feriali'; });
  prendi(/\bquando (?:ti |mi )?(?:passo|vedi|rivedi|torno|arrivo|scendo|salgo|mi alzo|alzo)(?: davanti(?: a te)?)?/, () => { vede = true; });
  prendi(/\b(?:tra|fra) (\d+)\s*(minut[oi]|min|or[ae]|h)\b/, (m) => { q = ora + minuti(+m[1], m[2]) * 60000; });
  prendi(/\bdopodomani\b/, () => { giorno = 2; }); prendi(/\bdomattina\b|\bdomani mattina\b/, () => { giorno = 1; h = 8; }); prendi(/\bdomani sera\b/, () => { giorno = 1; h = 20; }); prendi(/\bdomani\b/, () => { giorno ??= 1; });
  prendi(/\bstasera\b/, () => { giorno = 0; h = 20; }); prendi(/\boggi pomeriggio\b|\bpomeriggio\b/, () => { giorno ??= 0; h = 16; }); prendi(/\boggi\b/, () => { giorno = 0; });
  GIORNI.forEach((g, i) => prendi(new RegExp('(?:^|\\s)(?:ogni )?' + g.replace('ì', '[iì]') + '(?=\\s|$)'), (m) => { giorno = (i - d.getDay() + 7) % 7 || 7; if (/ogni/.test(m[0])) r = 'settimana'; }));
  prendi(/\b(?:alle|all['’]|per le)\s*(\d{1,2})(?:[:.](\d{2})| e (mezza|un quarto))?(?: (?:di|del) (mattina|pomeriggio|sera))?/, (m) => { const sera = h >= 16 && +m[1] < 12; h = +m[1]; min = m[2] ? +m[2] : m[3] === 'mezza' ? 30 : m[3] ? 15 : 0; if ((sera || /pomeriggio|sera/.test(m[4] || '')) && h < 12) h += 12; if (m[4] === 'mattina') giorno ??= null; });
  prendi(/\ba (mezzogiorno|mezzanotte)\b/, (m) => { if (m[1] === 'mezzogiorno') h = 12; else { h = 0; giorno = (giorno ?? 0) + 1; } });
  if (h > 23 || min > 59) h = null;
  if (vede) { const x = new Date(d); x.setDate(x.getDate() + (giorno ?? 0)); x.setHours(h === 8 ? 5 : h ?? (giorno ? 5 : d.getHours()), min, 0, 0); q = giorno || h != null ? Math.max(ora, +x) : ora + 10 * 60000; } // se lo dici adesso, vale dalla prossima volta
  else if (q == null && (giorno != null || h != null || r)) { const x = new Date(d); x.setDate(x.getDate() + (giorno ?? 0)); x.setHours(h ?? 9, min, 0, 0); if (+x <= ora) x.setDate(x.getDate() + (r === 'settimana' ? 7 : 1)); q = +x; }
  if (q == null) { vede = true; q = ora + 10 * 60000; }
  return { q, r: vede ? '' : r, v: vede, resto: pulito(s).replace(/^(?:di|del|della|dei|delle|che|a|,)\s+/, '').replace(/\s+(?:di|a|,)$/, '') };
}
export function capisci(testo, ora = Date.now(), noti = []) {
  const o = pulito(testo.replace(/^\s*(?:ehi\s+)?k3[\s,:]+/i, '')), s = numeri(o).toLowerCase(); let m;
  if (/^(?:vado via|esco|sto uscendo|spegni (?:lo )?studio)\b/.test(s)) return { k: 'momento', m: 'esco' };
  if (/^(?:sono (?:arrivato|tornato|a casa|rientrato)|accendi (?:lo )?studio)\b/.test(s)) return { k: 'momento', m: 'torno' };
  if (/^buon ?giorno\b/.test(s)) return { k: 'momento', m: 'giorno' }; if (/^buona ?notte\b/.test(s)) return { k: 'momento', m: 'notte' };
  if ((m = /^(?:ricordami|ricorda|promemoria)\b[\s:,]*(.*)$/.exec(s))) { const w = quando(m[1], ora), come = new Map(o.split(/[\s,]+/).map((x) => [x.toLowerCase(), x])); return w.resto ? { k: 'prom', t: su(w.resto.split(' ').map((x) => come.get(x) ?? x).join(' ')), q: w.q, r: w.r, v: w.v } : { k: 'apri', p: 'prom' }; }
  if ((m = /^(?:segna(?:ti)?|idea|appunta(?:ti)?|annota)\b[\s:,]*(.*)$/i.exec(o))) return m[1] ? { k: 'idea', t: su(m[1]) } : { k: 'apri', p: 'idee' };
  if (/\b(?:che cosa|cosa|che) (?:devo|c['’]è da) comprare\b|\blista della spesa\??$/.test(s) && !/aggiungi|metti/.test(s)) return { k: 'lista' };
  if ((m = /^(?:aggiungi|metti|scrivi)\s+(.+?)\s+(?:(?:al)?la|nella|in|sulla)\s+(?:lista(?: della spesa)?|spesa)$/.exec(s)) || (m = /^(?:è|e'|sono)\s+(?:finit[oaie]|terminat[oaie])\s+(.+)$/.exec(s)) || (m = /^(?:manca|mancano|compra|comprare|devo comprare|da comprare)\s+(.+)$/.exec(s))) return { k: 'spesa', l: elenco(m[1]) };
  if (/^(?:ferma|annulla|togli|basta)\b.*\btimer\b/.test(s)) return { k: 'ferma' };
  if (/\bche tempo\b|\bpiov|\bpiogg|\bombrello\b|\bmeteo\b|\btemperatura\b|\bquanti gradi\b/.test(s)) return { k: 'meteo' };
  if ((m = /\bconcentra|\bpomodoro\b(?!i)/.exec(s)) && !/compr/.test(s)) { const n = /(\d+)/.exec(s); return { k: 'conc', m: n ? Math.min(120, Math.max(5, +n[1])) : 25 }; }
  return timer(s, [...NOTI, ...noti.map((x) => x.toLowerCase())]);
}

// Domande sulle altre app che il cervello risolve senza IA: subito, e senza consumare la quota. Restituisce [strumento, richiesta]
export function diretto(frase) {
  const q = ' ' + frase.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^a-z0-9]+/g, ' ').trim() + ' ', h = (re) => re.test(q); if (q.trim().split(' ').length > 16 || h(/ (perche|consigli\w*|secondo te|spiega\w*|confronta|e se|segna|ricorda\w*|aggiungi|esce il|uscira il) /)) return null;
  const scorso = h(/ scorso | precedente /) ? 'scorso' : 'corrente';
  if (h(/ sfizi | sfizio /)) return ['bilancio', { cosa: 'sfizi', mese: scorso }];
  if (h(/ servizio | ministero /) && h(/ (come|quant\w+|ore|mese|messo|messa|manca\w*|anno|settimana|punto) /)) return ['servizio', { cosa: h(/ anno /) ? 'anno' : h(/ settimana | ultimi giorni /) ? 'settimana' : 'mese' }];
  if (h(/ (quando|quanti|quanto|manca\w*) /) && h(/ (uscita|esce|pezzo|singolo|brano|album|canzone) /) && h(/ (prossim\w+|mio|mia|nuov\w+) /)) return ['uscite', { azione: 'prossima' }];
  if (h(/ stipendio /) && h(/ (quando|quanto|quanti|manca\w*|arriva) /)) return ['bilancio', { cosa: 'stipendio' }];
  if (h(/ buoni pasto | buono pasto /)) return ['bilancio', { cosa: 'buoni' }];
  if (h(/ (bilancio|budget) /)) return ['bilancio', { cosa: h(/ rest\w+ | rimane | rimangono /) ? 'sfizi' : 'riepilogo', mese: scorso }];
  if (h(/ quanto ho speso (questo mese |il mese scorso |lo scorso mese )?$/)) return ['bilancio', { cosa: 'spese', mese: scorso }];
  if (h(/ ultime spese /)) return ['bilancio', { cosa: 'ultime' }];
  return null;
}
