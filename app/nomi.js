// Come si chiama K3. «K3» vale sempre; gli altri nomi li sceglie l'utente. Il confronto è sul suono, perché la trascrizione scrive come le pare.
const base = (t) => String(t || '').toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '');
const suono = (w) => w.replace(/ch/g, 'k').replace(/c(?![ie])/g, 'k').replace(/q/g, 'k').replace(/h/g, '').replace(/[yj]/g, 'i').replace(/w/g, 'v').replace(/(.)\1+/g, '$1');
const lontani = (a, b) => { let p = Array.from({ length: b.length + 1 }, (_, i) => i); for (let i = 1; i <= a.length; i++) { const q = [i]; for (let j = 1; j <= b.length; j++) q[j] = Math.min(p[j] + 1, q[j - 1] + 1, p[j - 1] + (a[i - 1] !== b[j - 1])); p = q; } return p[b.length]; };
const K3 = /^(?:k ?3|k ?tre|[kc]a?pp?a ?(?:tre|3)|[kc]at+re|che ?3|chet+re|[kc]e? ?t ?re|ki ?3|chi ?3)$/, EHI = new Set(['ei', 'e', 'oi', 'eila', 'senti', 'ok', 'okei', 'okai', 'kiao', 'skusa', 'alora']), FORTI = new Set(['ei', 'oi', 'eila', 'ok', 'okei', 'okai']);
export const NOMI = ['K3', 'Ki', 'Latina']; export const pulisciNome = (n) => String(n || '').replace(/^\s*(?:ehi|hey|ei|ok)[\s,]+/i, '').replace(/[^\p{L}\p{N} '’-]/gu, '').replace(/\s+/g, ' ').trim().slice(0, 24);
// Restituisce la frase senza il nome, oppure null se non l'hanno chiamato
export function senzaNome(frase, nomi = NOMI) {
  const P = [...String(frase || '').matchAll(/[\p{L}\p{N}]+/gu)].map((m) => ({ g: base(m[0]), s: suono(base(m[0])), da: m.index, a: m.index + m[0].length })), N = nomi.map((n) => (base(n).match(/[a-z0-9]+/g) || []).map(suono)).filter((n) => n.length && n.join('').length > 1); if (!P.length) return null;
  const qui = (i) => { for (let k = 3; k > 0; k--) if (i + k <= P.length && K3.test(P.slice(i, i + k).map((x) => x.g).join(' '))) return [k, true]; let m = null; for (const n of N) if (i + n.length <= P.length) { const a = P.slice(i, i + n.length).map((x) => x.s).join(''), b = n.join(''); if (lontani(a, b) <= (b.length > 8 ? 2 : b.length > 4 ? 1 : 0) && a[0] === b[0]) { if (!m || n.length > m[0]) m = [n.length, b.length > 3]; } } return m; };
  const taglia = (i, k, da) => (frase.slice(0, P[da].da) + ' ' + frase.slice(P[i + k - 1].a)).replace(/^[\s,.!?;:]+/, '').replace(/[\s,;:]+([.!?]*)$/, '$1').replace(/\s+/g, ' ').trim();
  for (let i = 0; i < Math.min(P.length, 5); i++) { const r = qui(i); if (!r) continue; let da = i; while (da > 0 && EHI.has(P[da - 1].s)) da--; const chiamato = da < i && FORTI.has(P[i - 1].s); // un nome corto, o in mezzo alla frase, vale solo dopo «ehi»
    if (chiamato && P[i].g === 'chi' && /^(?:sei|e|era|ha|sono|siete)$/.test(P[i + r[0]]?.g || '')) return frase.trim(); // «ehi, chi sei?»
    if (chiamato || (da === 0 && r[1])) return taglia(i, r[0], da); }
  for (let i = Math.max(1, P.length - 3); i < P.length; i++) { const r = qui(i); if (r && i + r[0] === P.length && r[1] && /[,.!?]\s*$/.test(frase.slice(0, P[i].da))) return taglia(i, r[0], i); } return null; // «che ore sono, K3?»
}
