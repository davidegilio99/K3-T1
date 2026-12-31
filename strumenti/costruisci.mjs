// Costruisce public/ da app/: traduce schermate.html in codice, unisce la logica, copia font e versione.
import { readFileSync, writeFileSync, copyFileSync, mkdirSync, readdirSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { build } from 'esbuild';

const VUOTI = new Set(['input', 'img', 'br']);
function leggi(html) { // albero semplice di elementi e testi
  const radice = { figli: [] }, pila = [radice], re = /<!--[\s\S]*?-->|<\/([\w-]+)>|<([\w-]+)((?:\s+[\w:-]+(?:="[^"]*")?)*)\s*(\/?)>|([^<]+)/g; let m, fine = 0;
  while ((m = re.exec(html))) {
    if (m.index !== fine) throw Error('Non capisco: ' + html.slice(fine, fine + 80)); fine = re.lastIndex; const su = pila[pila.length - 1];
    if (m[1]) { if (pila.pop().nome !== m[1]) throw Error('Chiusura sbagliata: ' + m[1]); }
    else if (m[2]) { const e = { nome: m[2], attr: [...m[3].matchAll(/([\w:-]+)(?:="([^"]*)")?/g)].map((a) => [a[1], a[2] ?? 'true']), figli: [] }; su.figli.push(e); if (!m[4] && !VUOTI.has(m[2])) pila.push(e); }
    else if (m[5] && (m[5].trim() || !m[5].includes('\n'))) su.figli.push({ testo: m[5] });
  }
  if (pila.length !== 1) throw Error('Manca la chiusura di ' + pila.pop().nome); return radice.figli;
}
const nome = (e, dentro) => { e = e.trim(); if (/^(true|false|\d+)$/.test(e)) return e; if (!/^[\w.]+$/.test(e)) throw Error('Espressione: ' + e); return dentro.includes(e.split('.')[0]) ? e : 'v.' + e; };
const valore = (t, d) => { const solo = /^\{\{([^}]+)\}\}$/.exec(t); if (solo) return nome(solo[1], d); return t.includes('{{') ? '`' + t.replace(/[`\\]/g, '\\$&').replace(/\{\{([^}]+)\}\}/g, (_, e) => '${' + nome(e, d) + '}') + '`' : JSON.stringify(t); };
const scrivi = (n, d) => {
  if (n.testo) return n.testo.split(/(\{\{[^}]+\}\})/).filter(Boolean).map((t) => valore(t, d)).join(', ');
  const a = Object.fromEntries(n.attr), figli = (dd) => n.figli.map((f) => scrivi(f, dd)).filter(Boolean).join(', ');
  if (n.nome === 'sc-if') return `${valore(a.value, d)} ? [${figli(d)}] : null`;
  if (n.nome === 'sc-for') return `${valore(a.list, d)}.map((${a.as}) => [${figli([...d, a.as])}])`;
  const p = n.attr.map(([k, t]) => { if (k === 'onChange') k = 'onInput'; const v = k === 'disabled' && t === '' ? 'true' : valore(t, d); return JSON.stringify(k) + ': ' + v; }).join(', ');
  const f = figli(d); return `h('${n.nome}', {${p}}${f ? ', ' + f : ''})`;
};
const albero = leggi(readFileSync('app/schermate.html', 'utf8').trim());
writeFileSync('app/schermate.gen.js', `// File generato da schermate.html: non modificarlo a mano\nimport { h } from 'preact';\nexport default (v) => ${scrivi(albero[0], [])};\n`);

mkdirSync('public/font', { recursive: true });
for (const [f, pesi] of [['oxanium', [500, 600, 700]], ['saira-semi-condensed', [400, 500, 600]]]) for (const p of pesi) copyFileSync(`node_modules/@fontsource/${f}/files/${f}-latin-${p}-normal.woff2`, `public/font/${f}-${p}.woff2`);
await build({ entryPoints: ['app/logica.js'], bundle: true, minify: true, format: 'esm', target: 'es2021', outfile: 'public/app.js', legalComments: 'none' });
await build({ entryPoints: ['app/installa.js'], bundle: true, minify: true, format: 'esm', target: 'es2022', outfile: 'public/installa.js', legalComments: 'none' });
copyFileSync('app/stile.css', 'public/stile.css');
// la versione cambia solo se cambia il contenuto: così il telefono scarica solo le novità
const file = ['app.js', 'stile.css', 'k3.wasm', 'index.html', 'manifest.webmanifest', ...readdirSync('public/img').map((f) => 'img/' + f), ...readdirSync('public/font').map((f) => 'font/' + f)].sort();
const im = createHash('sha256'); for (const f of file) im.update(readFileSync('public/' + f));
writeFileSync('public/sw.js', readFileSync('app/sw.js', 'utf8').replace('VERSIONE', im.digest('hex').slice(0, 12)).replace("'FILE'", JSON.stringify(['/', ...file.filter((f) => f !== 'index.html').map((f) => '/' + f)])));
console.log('Fatto: public/ è pronta');
