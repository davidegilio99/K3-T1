// Pagine Dadi (con iniziativa) e Rime.
import { tira, leggiDadi, VUOTO, mettiInScontro, toglieDaScontro, prossimo, schedaTurno } from './gioco.js';
export const svagoIniziale = { scontro: VUOTO, dN: 1, dC: 20, dM: 0, dV: '', dL: [], inN: '', inV: '', rimaP: '', rimaL: 'auto', rime: null, rimaDi: '' };
const BLU = 'var(--vivo)', SU = 'var(--su)', acceso = (on) => ({ on, bg: on ? 'var(--acc)' : 'var(--carta)', c: on ? SU : 'var(--t2)', ring: on ? 'inset 0 0 0 2px var(--anello)' : 'inset 0 0 0 1px var(--filo)' });
export const svago = {
  tiraDadi(formula, vantaggio, nome) { const r = tira({ formula, vantaggio, nome }); if (r.tot == null) return; this.tocco(); this.fw(r.scheda); clearTimeout(this.tD); this.tD = setTimeout(() => { this.fw({ t: 'suono', frase: r.critico ? ['wow', 'felice'] : r.nullo ? ['uffa'] : ['ecco'] }); this.setState((s) => ({ dL: [{ q: Date.now(), f: formula + (vantaggio ? ' ' + vantaggio : ''), t: r.tot, d: r.l.length > 1 ? r.l.join(', ') : '', c: r.critico ? 'var(--att)' : r.nullo ? 'var(--att)' : 'var(--t)' }, ...s.dL].slice(0, 12) })); }, 1300); return r; },
  turno(s) { this.tocco(); this.setState({ scontro: s }); const c = schedaTurno(s); if (c) { this.fw(c); this.fw({ t: 'suono', frase: ['ehi'] }); } },
  async cercaRime(p, l) { p = p.trim(); if (!p) return; this.setState({ rimaDi: 'cerco', avviso: '' }); try { const r = await this.chiedi('rime?p=' + encodeURIComponent(p) + '&l=' + l); this.setState({ rime: r.rime, rimaDi: p }); } catch (e) { this.setState({ rimaDi: '', avviso: e.message }); } },
};
export function valoriSvago(app, S) {
  const campo = (k) => (e) => app.setState({ [k]: e.target.value }), f = S.dN + 'd' + S.dC + (S.dM ? (S.dM > 0 ? '+' : '') + S.dM : ''), v = S.dN === 1 && S.dC === 20 ? S.dV : '', c = S.scontro, cerca = (l) => app.cercaRime(S.rimaP, l);
  return {
    dadi: [4, 6, 8, 10, 12, 20, 100].map((n) => ({ n: 'd' + n, ...acceso(S.dC === n), go: () => app.setState({ dC: n }) })), dN: S.dN, dM: (S.dM > 0 ? '+' : '') + S.dM, dNg: () => app.setState({ dN: Math.max(1, S.dN - 1) }), dNs: () => app.setState({ dN: Math.min(20, S.dN + 1) }), dMg: () => app.setState({ dM: Math.max(-20, S.dM - 1) }), dMs: () => app.setState({ dM: Math.min(30, S.dM + 1) }),
    dVs: S.dN === 1 && S.dC === 20, dVL: [['Normale', ''], ['Vantaggio', 'vantaggio'], ['Svantaggio', 'svantaggio']].map(([n, x]) => ({ n, ...acceso(S.dV === x), go: () => app.setState({ dV: x }) })), dBtn: 'Tira ' + f, dGo: () => leggiDadi(f) && app.tiraDadi(f, v), dL: S.dL,
    scL: c.l.map((x, i) => ({ n: x.n, v: x.v, ora: i === c.i, col: i === c.i ? 'var(--num)' : 'var(--t)', via: () => app.setState({ scontro: toglieDaScontro(c, x.n) }) })), scSi: c.l.length > 0, scTit: c.l.length ? 'Iniziativa, round ' + c.r : 'Iniziativa', scPros: () => app.turno(prossimo(c)), scFine: () => app.setState({ scontro: VUOTO }),
    inN: S.inN, setInN: campo('inN'), inV: S.inV, setInV: campo('inV'), inAgg: (e) => { e.preventDefault(); if (!S.inN.trim()) return; const x = S.inV.trim() ? +S.inV : app.tiraDadi('1d20', '', S.inN.trim()).tot; app.setState({ scontro: mettiInScontro(c, [{ n: S.inN, v: x }]), inN: '', inV: '' }); },
    rimaP: S.rimaP, setRimaP: campo('rimaP'), rimaGo: (e) => { e.preventDefault(); cerca(S.rimaL); }, rimaLing: [['Auto', 'auto'], ['Italiano', 'it'], ['Inglese', 'en']].map(([n, x]) => ({ n, ...acceso(S.rimaL === x), go: () => { app.setState({ rimaL: x }); cerca(x); } })),
    rimeL: (S.rime || []).map((n) => ({ n, go: () => { app.setState({ rimaP: n }); app.cercaRime(n, S.rimaL); } })), rimaTit: S.rimaDi === 'cerco' ? 'Cerco…' : S.rime ? (S.rime.length ? 'Rime con ' : 'Nessuna rima con ') + S.rimaDi : 'Scrivi l’ultima parola del verso.',
    rimaChiedi: () => { app.setState({ tab: 'parla' }); app.parla('Aiutami con una canzone: dammi le rime più belle con ' + S.rimaDi + ', qualche sinonimo e due immagini da usare'); }, rimaSi: !!S.rime?.length,
  };
}
