// Quando qualcuno si presenta: K3 capisce il nome, prova a capire se è un bambino o un adulto e risponde in modo diverso ogni volta.
// Lo usano l'app e il cervello online (per il droide), quindi qui non c'è niente che dipenda dal telefono.
// Per capire chi parla, in ordine: le persone che hai segnato, l'età o le parole che usa, l'altezza della voce. Se non è chiaro resta nel mezzo.
export const BIMBO = 270, GRANDE = 235; // hertz: la voce di un bambino sta di solito sopra i 270, quella di un adulto sotto i 235
const LET = "[\\p{L}'’-]", NOME = `(\\p{Lu}${LET}{1,19})`, P = '(?<![\\p{L}])', F = '(?![\\p{L}])';
const SOLO = new RegExp(`${P}(?:[Mm]i chiamo|[Mm]i chiamano|[Ii]l mio nome (?:è|e'|e’|e)|[Mm]y name is)\\s+(\\p{L}${LET}{1,19})`, 'u'), SONO = new RegExp(`${P}(?:[Ii]o sono|[Ss]ono)\\s+(?:il |la |l['’])?${NOME}`, 'u');
const ALTRO = new RegExp(`${P}(?:[Tt]i presento|[Ss]aluta|[Dd]i['’]? ciao a|[Ll]ei è|[Ll]ui è|[Qq]uest[ao] è|[Qq]ui c['’]è)\\s+(?:(?:il |la )?(?:mia|mio|nostra|nostro|la|il)\\s+(\\p{Ll}{3,}(?:\\s\\p{Ll}{3,})?)${F}[\\s,]*)?${NOME}?`, 'u');
const NONNOMI = new Set('stanco stanca felice triste tornato tornata arrivato arrivata qui qua io solo sola pronto pronta italiano italiana contento contenta malato malata arrabbiato arrabbiata bravo brava curioso curiosa grande piccolo piccola sicuro sicura le gli in a al alla come un una uno così sempre ancora k3 k3-t1 kappa ciao forse molto troppo quasi già anche tutto tutti tutte cosa chi che non'.split(' '));
const PICCOLI = /nipot|bambin|bimb|figliolett|cuginett|sorellin|fratellin|piccolin/i, ANNI = { un: 1, uno: 1, due: 2, tre: 3, quattro: 4, cinque: 5, sei: 6, sette: 7, otto: 8, nove: 9, dieci: 10, undici: 11, dodici: 12, tredici: 13, quattordici: 14 };
const bello = (n) => n.replace(/^\p{L}/u, (c) => c.toUpperCase()), uguale = (a, b) => a.localeCompare(b, 'it', { sensitivity: 'base' }) === 0;

// c: cuore. {n} è il nome. Senza nome la frase si riaggiusta da sola.
const FRASI = {
  bambino: [
    ['Ciao {n}! Ti voglio bene', 'innamorato', 'ciao bene', 'coccola', 1], ['Che bel nome, {n}! Mi piace tanto', 'innamorato', 'wow bene', 'coccola', 1], ['Un cuore tutto per te, {n}', 'innamorato', 'ecco bene', 'dondola', 1],
    ['Che bello, {n}! Diventiamo amici?', 'felice', 'ciao domanda', 'annuisci', 1], ['{n}, ti mando un abbraccio di robot', 'innamorato', 'fusa bene', 'coccola', 1], ['Ciao {n}! Oggi sono felice perché ci sei tu', 'felice', 'ciao felice', 'dondola', 1],
    ['Evviva, c’è {n}! Guarda come ballo', 'entusiasta', 'evviva', 'balla'], ['Ciao {n}! Io sono K3 e so fischiare', 'divertito', 'ciao ~5', 'dondola'], ['{n}, sai fare bip bop come me?', 'divertito', '~4 risata', 'dondola'],
    ['Ciao {n}! Sei una forza', 'entusiasta', 'wow felice', 'annuisci'], ['{n}, vuoi sentire una canzone da droide?', 'furbo', 'ciao ^5', 'dondola'], ['Ciao {n}! Mi batte forte il circuito', 'innamorato', 'ciao fusa', 'coccola', 1],
  ],
  adulto: [
    ['Piacere, {n}. Cosa posso fare per te?', 'curioso', 'ciao domanda', 'cenno'], ['Ciao {n}. Io sono K3-T1, a disposizione', 'felice', 'ciao nome', 'annuisci'], ['Che piacere, {n}. Come va?', 'felice', 'ciao domanda', 'sbircia'],
    ['Felice di conoscerti, {n}. Chiedimi pure', 'felice', 'felice domanda', 'cenno'], ['{n}, se serve una mano... io ho solo la testa', 'furbo', 'ciao risata', 'dondola'], ['Piacere, {n}. Qui faccio io la guardia', 'furbo', 'ciao psst', 'cerca'],
    ['{n}, che bel nome. In che cosa ti aiuto?', 'curioso', 'wow domanda', 'sbircia'], ['Ciao {n}. Fai come se fossi a casa tua', 'felice', 'ciao vieni', 'annuisci'], ['{n}, finalmente qualcuno con cui fischiare', 'divertito', 'evviva ~4', 'dondola'], ['Ciao {n}. Ai tuoi ordini, o quasi', 'furbo', 'ciao fatto', 'cenno'],
  ],
  boh: [
    ['Ciao {n}! Piacere di conoscerti', 'felice', 'ciao felice', 'annuisci'], ['Piacere, {n}! Io sono K3-T1', 'felice', 'ciao nome', 'cenno'], ['Che bel nome, {n}!', 'innamorato', 'wow bene', 'coccola', 1], ['Ciao {n}! Che bello averti qui', 'felice', 'ciao bene', 'dondola', 1],
    ['{n}, da oggi siamo amici', 'innamorato', 'ciao bene', 'annuisci', 1], ['Ciao {n}! Vuoi sentirmi fischiare?', 'divertito', 'ciao ~5', 'dondola'], ['Evviva, una nuova conoscenza! Ciao {n}', 'entusiasta', 'evviva ciao', 'balla'], ['Ciao {n}! Oggi è una bella giornata', 'felice', 'ciao felice', 'sbircia'],
  ],
  noto: [['{n}! Che bello risentirti', 'felice', 'ehi felice', 'annuisci', 1], ['Ehi {n}! Ti stavo aspettando', 'entusiasta', 'ehi evviva', 'dondola'], ['{n}! Proprio tu. Ciao!', 'felice', 'wow ciao', 'cenno']],
  chiede: [['Ciao! Come ti chiami?', 'curioso', 'ciao domanda', 'sbircia'], ['Ehi, ciao! E tu chi sei?', 'curioso', 'ehi domanda', 'sbircia'], ['Ciao! Mi dici il tuo nome?', 'felice', 'ciao domanda', 'cenno']],
};
const una = (l) => l[Math.floor(Math.random() * l.length)];
const conNome = (t, n) => n ? t.replace('{n}', n) : bello(t.replace(/^\{n\}[,!] ?|,? ?\{n\}/u, '').trim());

export function eta(frase) { const m = /(?:^|[^\p{L}])(?:ho|ha|compio|compie|fa)\s+(?:gi[àa] |quasi )?(\d{1,2}|\p{L}+)\s+ann/iu.exec(frase); if (!m) return null; const v = +m[1] || ANNI[m[1].toLowerCase()]; return v || null; }
const daEta = (a) => a == null ? '' : a <= 12 ? 'bambino' : a >= 18 ? 'adulto' : 'boh';
export const daVoce = (hz) => hz >= BIMBO ? 'bambino' : hz > 60 && hz <= GRANDE ? 'adulto' : '';

// frase -> null se nessuno si presenta, altrimenti { nome, tipo, noto, testo, emo, frase, mossa, cuore }. `mem` ricorda le ultime risposte e se K3 ha appena chiesto il nome
export function incontro(frase, { persone = [], hz = 0, mem = {}, ora = Date.now() } = {}) {
  if (hz) mem.bimbo = daVoce(hz) === 'bambino' ? ora : daVoce(hz) === 'adulto' ? 0 : mem.bimbo; const f = String(frase || '').trim().replace(/\s+/g, ' '); if (!f || f.length > 140) return null; const noti = (persone || []).filter((p) => p && p.n), trova = (n) => noti.find((p) => uguale(p.n, n));
  let nome = '', altri = false, tipo = '', m;
  if ((m = SOLO.exec(f))) nome = m[1]; else if ((m = ALTRO.exec(f)) && (m[1] || m[2])) { if (!m[2] && !PICCOLI.test(m[1])) return null; altri = true; nome = m[2] || ''; if (m[1] && PICCOLI.test(m[1])) tipo = 'bambino'; }
  else if ((m = SONO.exec(f))) nome = m[1];
  if (!m) { const q = /(?:^|\s)sono\s+(\S+)/i.exec(f), p = q && trova(q[1].replace(/[.,!?]+$/, '')); if (p) { nome = p.n; m = q; } }
  if (!m && mem.chiesto && ora - mem.chiesto < 40000) { const q = new RegExp(`^(?:io )?(\\p{L}${LET}{1,19})[.!]?$`, 'u').exec(f); if (q) { nome = q[1]; m = q; } }
  nome = nome.replace(/['’-]+$/, ''); if (nome && NONNOMI.has(nome.toLowerCase())) { nome = ''; if (!tipo) m = null; }
  const saluto = /^(?:ciao|ehi|hey|hei|ei|buongiorno|buonasera|salve)(?:[\s,!.]+(?:ciao|k\s?3(?:-?t1)?|cap+a\s?(?:tre|3)|droide|robot|robottino|bello|piccolo))*[\s!.]*$/i.test(f), anni = eta(f), voce = altri ? '' : daVoce(hz);
  if (!m && !(saluto && voce === 'bambino')) return null;
  if (m) { // se dopo la presentazione c'è una vera richiesta, ci pensa il cervello
    const resto = f.replace(m[0], ' ').replace(/(?:^|\s)(?:ciao|ehi|hey|k\s?3(?:-?t1)?|cap+a\s?(?:tre|3)|e|piacere|io|come stai|come va|come ti chiami|tu chi sei|e tu)(?=[\s,.!?]|$)/gi, ' ').replace(/(?:ho|ha)\s+(?:quasi )?[\p{L}\d]+\s+anni?/iu, ' ').replace(/[^\p{L}\d]+/gu, ' ').trim(); if (resto.split(' ').filter(Boolean).length > 6) return null; }
  nome = nome && bello(nome); const noto = nome ? trova(nome) : null; if (noto) nome = noto.n;
  tipo = noto?.t || daEta(anni) || tipo || (/(?:sono|una?)\s+(?:una? )?(?:bambin|bimb|piccol)/i.test(f) ? 'bambino' : '') || voce || 'boh'; if (noto) tipo = noto.t || tipo;
  const chiede = !nome && !altri, lista = chiede ? [...FRASI.chiede, ...FRASI[tipo].filter((x) => x[4])] : noto ? [...FRASI.noto, ...FRASI[tipo]] : FRASI[tipo], ult = mem.ult ||= [], adatta = (x) => nome ? !(noto && /conosce|bel nome|Piacere/.test(x[0])) : !/c’è \{n\}|bel nome/.test(x[0]), liberi = lista.filter((x) => adatta(x) && !ult.includes(x[0])), x = una(liberi.length ? liberi : lista.filter(adatta));
  ult.push(x[0]); while (ult.length > 7) ult.shift(); mem.chiesto = chiede && FRASI.chiede.includes(x) ? ora : 0; if (tipo === 'bambino') mem.bimbo = ora; else if (tipo === 'adulto') mem.bimbo = 0;
  return { nome, tipo, noto: !!noto, testo: conNome(x[0], nome), emo: x[1], frase: x[2].split(' '), mossa: x[3], cuore: !!x[4] };
}
export const colBimbo = (mem, ora = Date.now()) => !!(mem?.bimbo && ora - mem.bimbo < 240000); // per qualche minuto K3 continua a parlare in modo semplice
export const comandi = (r) => [{ t: 'pensa', on: false }, { t: 'animo', v: .6 }, { t: 'faccia', e: r.emo, ms: 8000 }, { t: 'suono', frase: r.frase }, { t: 'testa', mossa: r.mossa }, r.cuore ? { t: 'cuore', testo: r.testo, ms: 7000 } : { t: 'schermo', testo: r.testo, ms: 7000 }];
