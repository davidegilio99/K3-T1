// I colori dell'app: da due scelte (sfondo e dettagli) ricava tutta la tavolozza e la tiene leggibile
export const SFONDI = [['Panna', '#f4f1e9'], ['Grigio', '#eceef0'], ['Beige', '#e8e0d2'], ['Bianco', '#fbfbfa'], ['Grafite', '#1d1f22'], ['Notte', '#0a1c42']];
export const DETTAGLI = [['Blu', '#1f5fd6'], ['Petrolio', '#0f7c86'], ['Verde', '#3b7d43'], ['Ambra', '#b9721a'], ['Rosso', '#c23b2e'], ['Viola', '#6d4fc4']];
export const TEMA = { f: '#f4f1e9', d: '#1f5fd6' };
const buono = (x) => /^#[0-9a-f]{6}$/i.test(x || ''), rgb = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16)), hex = (c) => '#' + c.map((x) => Math.round(Math.max(0, Math.min(255, x))).toString(16).padStart(2, '0')).join('');
const misto = (a, b, t) => { const x = rgb(a), y = rgb(b); return hex(x.map((v, i) => v + (y[i] - v) * t)); };
const luce = (h) => { const [r, g, b] = rgb(h).map((v) => { v /= 255; return v <= .03928 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4; }); return .2126 * r + .7152 * g + .0722 * b; };
export const contrasto = (a, b) => { const x = luce(a), y = luce(b); return (Math.max(x, y) + .05) / (Math.min(x, y) + .05); };
// avvicina un colore all'inchiostro finché si legge bene su tutti i fondi indicati
const leggi = (c, verso, fondi, min) => { for (let t = 0; t < 1; t += .04) { const x = misto(c, verso, t); if (fondi.every((f) => contrasto(x, f) >= min)) return x; } return verso; };
export const tavolozza = (scelta) => {
  const f = buono(scelta?.f) ? scelta.f : TEMA.f, d = buono(scelta?.d) ? scelta.d : TEMA.d, chiaro = contrasto(f, '#17191c') >= contrasto(f, '#ffffff'), limite = chiaro ? '#000000' : '#ffffff';
  const t = leggi(chiaro ? '#1d2024' : '#f1f3f6', limite, [f], 7), carta = misto(f, chiaro ? '#ffffff' : '#000000', chiaro ? .62 : .26), piatto = chiaro ? misto(f, t, .07) : misto(f, '#ffffff', .1), fondi = [f, carta, piatto];
  const acc = (() => { for (let k = 0; k < 1; k += .04) { const x = misto(d, '#000000', k); if (contrasto(x, '#ffffff') >= 4.5 && contrasto(x, f) >= (chiaro ? 3 : 1.25)) return x; } return leggi(d, '#ffffff', [f], 3); })(), su = contrasto(acc, '#ffffff') >= 4.5 ? '#ffffff' : '#101214';
  const lk = leggi(d, limite, fondi, 4.6), vivo = leggi(d, limite, [f, carta], 3.2);
  return { chiaro, f, t, t2: misto(t, f, .1), tt: leggi(misto(t, f, .42), limite, fondi, 4.6), num: lk, lk, vivo, medio: misto(vivo, f, .28), alone: misto(vivo, f, chiaro ? .45 : .2), filo: misto(t, f, .82), filo2: misto(t, f, .88), bordo: misto(t, f, .76), carta, piatto, acc, su, anello: chiaro ? misto(acc, '#000000', .25) : misto(acc, '#ffffff', .55), att: leggi(chiaro ? '#b8501d' : '#e9a06a', limite, fondi, 4.6), attf: chiaro ? misto(f, '#d9622b', .24) : misto(f, '#d9622b', .5), cornice: chiaro ? '#26282b' : misto(f, '#000000', .35),
    luce: chiaro ? '0 0 0 0 transparent' : `0 0 3px 1px ${misto(vivo, '#ffffff', .4)}, 0 0 9px 2px ${vivo}`, ombra: chiaro ? 'rgba(40,36,28,.22)' : 'rgba(0,0,0,.6)', premi: chiaro ? '.93' : '1.35' };
};
export const colora = (scelta) => { const v = tavolozza(scelta), s = document.documentElement.style; for (const k in v) if (k !== 'chiaro') s.setProperty('--' + k, v[k]); s.colorScheme = v.chiaro ? 'light' : 'dark'; document.querySelector('meta[name=theme-color]')?.setAttribute('content', v.f); return v; };

// ---- schermo di K3: ogni armonia ha un tono profondo e uno acceso della stessa famiglia; le emozioni li variano appena
export const ARMONIE = { blu: ['Blu', '#1a5fdc', '#96dcff'], turchese: ['Turchese', '#0b8590', '#a4f7e0'], verde: ['Verde', '#1f8a48', '#c6f2a4'], giallo: ['Giallo', '#bd8510', '#fff0a0'], arancio: ['Arancio', '#cf5314', '#ffcf86'], rosso: ['Rosso', '#bd1a24', '#ffa27c'], rosa: ['Rosa', '#c4316f', '#ffc0cc'], viola: ['Viola', '#643ad2', '#dcb6ff'], avorio: ['Avorio', '#7d7362', '#fbf1da'] };
const inHsl = (h) => { const [r, g, b] = rgb(h).map((v) => v / 255), M = Math.max(r, g, b), m = Math.min(r, g, b), d = M - m, l = (M + m) / 2; return [d ? (M === r ? 60 * (g - b) / d + 360 : M === g ? 120 + 60 * (b - r) / d : 240 + 60 * (r - g) / d) % 360 : 40, d ? d / (1 - Math.abs(2 * l - 1)) : 0, l]; };
const daHsl = (h, s, l) => { const f = (n) => { const k = (n + h / 30) % 12; return 255 * (l - s * Math.min(l, 1 - l) * Math.max(-1, Math.min(k - 3, 9 - k, 1))); }; return hex([f(0), f(8), f(4)]); };
// da un colore qualsiasi: il profondo resta suo, l'acceso scivola di poco verso la luce più vicina (giallo o ciano), come fa un fosforo vero
export const armonia = (c) => {
  const [h, s] = inHsl(c), meta = h < 60 || h >= 330 ? 48 : h < 150 ? 95 : h < 190 ? 165 : h < 250 ? 198 : 275, d = ((meta - h + 540) % 360) - 180, a = (h + Math.max(-26, Math.min(26, d * .6)) + 360) % 360;
  let p = daHsl(h, Math.min(.86, s), .44); for (let l = .44; luce(p) > .3 && l > .2; l -= .02) p = daHsl(h, Math.min(.86, s), l); for (let l = .44; luce(p) < .07 && l < .62; l += .02) p = daHsl(h, Math.min(.86, s), l);
  return [p, daHsl(a, Math.min(1, s * 1.15), .81)];
};
export const toniDi = (x) => ARMONIE[x] ? ARMONIE[x].slice(1) : buono(x) ? armonia(x) : null;
