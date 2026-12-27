// Guarda: il video in diretta dalla testa di K3. L'occhio manda immagini JPEG al server, che le passa a chi guarda senza salvarle.
export const guardaIniziale = { gv: '', gvF: 0, gvG: 0, gvI: 0, gvD: '', gvP: false, oc: false };
const DURA = 5 * 60000, lim = (v, a, b) => Math.max(a, Math.min(b, v)), filo = (r) => { const w = new WebSocket(location.origin.replace(/^http/, 'ws') + '/api/filo?ruolo=' + r); w.binaryType = 'arraybuffer'; return w; };
export const guarda = {
  iniziaGuarda() {
    if (this.gvW) return; this.tocco(); this.segnaUso('guarda'); this.setState({ gv: 'apre', gvF: 0, gvD: '', avviso: '' }); const w = this.gvW = filo('guarda'); let n = 0, ultima = Date.now(), disegna = false;
    w.onmessage = async (e) => {
      if (typeof e.data === 'string') return; w.send('v'); this.gvB = e.data; ultima = Date.now(); n++; if (this.state.gv !== 'vivo') this.setState({ gv: 'vivo' }); if (disegna) return; disegna = true;
      try { const b = await createImageBitmap(new Blob([e.data], { type: 'image/jpeg' })), c = this.eVista; if (c) { if (c.width !== b.width || c.height !== b.height) { c.width = b.width; c.height = b.height; } c.getContext('2d').drawImage(b, 0, 0); } b.close(); } catch (x) { /* immagine rovinata: si aspetta la prossima */ } disegna = false;
    };
    this.gvT = setInterval(() => { if (this.state.gv === 'vivo') { this.setState({ gvF: n }); if (Date.now() - ultima > 5000) this.setState({ gv: 'apre' }); } n = 0; if (Date.now() - ultima > 15000) this.smettiGuarda('muto'); }, 1000);
    this.gvS = setTimeout(() => this.smettiGuarda('pausa'), DURA); w.onclose = (e) => { if (this.gvW === w) this.smettiGuarda(e.code === 4001 ? 'pausa' : 'perso'); };
  },
  smettiGuarda(perche = '') {
    const w = this.gvW; if (!w) return; this.gvW = null; clearInterval(this.gvT); clearTimeout(this.gvS); clearTimeout(this.gvM); this.gvM = null; w.onclose = null; if (this.state.gvG || this.state.gvI) this.giraTesta(0, 0, w); w.close(); this.setState({ gv: perche, gvF: 0, gvG: 0, gvI: 0 });
  },
  giraTesta(gira, inclina, w = this.gvW) { gira = Math.round(lim(gira, -90, 90)); inclina = Math.round(lim(inclina, -20, 20)); if (w?.readyState === 1) w.send(JSON.stringify({ t: 'testa', gira, inclina })); this.fw({ t: 'testa', gira, inclina, ms: gira || inclina ? 60000 : 800 }); },
  muoviTesta(g, i) { this.setState({ gvG: lim(g, -90, 90), gvI: lim(i, -20, 20) }); if (!this.gvM) this.gvM = setTimeout(() => { this.gvM = null; this.giraTesta(this.state.gvG, this.state.gvI); }, 110); }, // al massimo nove comandi al secondo
  async fotoGuarda() {
    if (!this.gvB) return; const d = new Date(), f = new File([this.gvB], 'K3 ' + d.toLocaleDateString('sv') + ' ' + d.toTimeString().slice(0, 8).replace(/:/g, '.') + '.jpg', { type: 'image/jpeg' }); this.fw({ t: 'suono', frase: ['ecco'] });
    try { if (navigator.canShare?.({ files: [f] })) return await navigator.share({ files: [f] }); } catch (e) { if (e.name === 'AbortError') return; } const a = document.createElement('a'); a.href = URL.createObjectURL(f); a.download = f.name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
  },
  async cheVedi() {
    if (!this.gvB || this.state.gvP) return; this.tocco(); this.setState({ gvP: true, gvD: '', avviso: '' }); this.fw({ t: 'pensa', on: true });
    try { const r = await fetch('/api/vedi', { method: 'POST', headers: { 'content-type': 'image/jpeg' }, body: this.gvB }), o = await r.json().catch(() => ({})); if (!r.ok) throw Error(o.errore || 'Non riesco a descriverla'); this.setState({ gvD: o.testo }); this.fw({ t: 'pensa', on: false }); this.fw({ t: 'faccia', e: 'curioso', ms: 4000 }); this.fw({ t: 'suono', frase: ['ecco', 'guarda'] }); }
    catch (e) { this.fw({ t: 'pensa', on: false }); this.setState({ avviso: e instanceof TypeError ? 'Sei senza rete: riprova tra poco.' : e.message }); } this.setState({ gvP: false });
  },
  // un telefono o un computer fa da occhio, per provare prima che arrivino i pezzi
  async faOcchio() {
    if (this.ocF) return this.smettiOcchio(); this.setState({ avviso: '' }); if (!navigator.mediaDevices?.getUserMedia) return this.setState({ avviso: 'Qui la telecamera non è disponibile.' }); let st; const io = this.ocF = { v: true };
    try { st = await navigator.mediaDevices.getUserMedia({ video: { facingMode: { ideal: 'environment' }, width: { ideal: 640 }, height: { ideal: 480 } }, audio: false }); } catch (e) { this.ocF = null; return this.setState({ avviso: 'K3 non può usare la telecamera: controlla il permesso.' }); }
    if (this.ocF !== io) { for (const t of st.getTracks()) t.stop(); return; } const v = document.createElement('video'), c = document.createElement('canvas'); v.muted = true; v.playsInline = true; v.srcObject = st; await v.play().catch(() => {}); const w = filo('occhio'); let on = false, lavora = false; c.width = 640; c.height = 480;
    w.onmessage = (e) => { try { const o = JSON.parse(e.data); if (o.t === 'camera') on = o.on; } catch (x) { /* altro */ } };
    const giro = setInterval(() => { if (!on || lavora || w.readyState !== 1 || w.bufferedAmount > 150000 || !v.videoWidth) return; lavora = true; const k = Math.max(640 / v.videoWidth, 480 / v.videoHeight), a = v.videoWidth * k, b = v.videoHeight * k; c.getContext('2d').drawImage(v, (640 - a) / 2, (480 - b) / 2, a, b); c.toBlob(async (f) => { try { if (f && w.readyState === 1) w.send(await f.arrayBuffer()); } finally { lavora = false; } }, 'image/jpeg', .6); }, 100);
    io.via = () => { clearInterval(giro); w.onclose = null; w.close(); for (const t of st.getTracks()) t.stop(); v.srcObject = null; }; w.onclose = () => { if (this.ocF === io) { this.smettiOcchio(); this.setState({ avviso: 'La prova si è fermata: forse un altro dispositivo fa già da occhio.' }); } }; this.setState({ oc: true });
  },
  smettiOcchio() { const o = this.ocF; if (!o) return; this.ocF = null; o.via?.(); this.setState({ oc: false }); },
};
export function valoriGuarda(app, S) {
  const vivo = S.gv === 'vivo', c = S.chi.occhio, dove = (n, p, m) => Math.abs(n) < 1 ? '' : Math.abs(Math.round(n)) + '° ' + (n > 0 ? p : m), t = [dove(S.gvG, 'a destra', 'a sinistra'), dove(S.gvI, 'in su', 'in giù')].filter(Boolean).join(', ');
  return {
    rVista: (e) => { app.eVista = e; }, gvVivo: vivo, gvFermo: !vivo, gvO: vivo ? 1 : S.gv ? .25 : 0, gvFps: S.gvF, gvPuoi: c && S.gv !== 'apre', gvBtn: S.gv === 'pausa' ? 'Continua' : 'Guarda adesso', gvVia: () => app.iniziaGuarda(), gvStop: () => app.smettiGuarda(),
    gvTxt: S.gv === 'apre' ? 'Apro gli occhi…' : !c ? 'L’occhio di K3 non è ancora collegato.' : S.gv === 'pausa' ? 'In pausa dopo 5 minuti, per non scaldare la telecamera.' : S.gv === 'muto' ? 'Non arrivano immagini.' : S.gv === 'perso' ? 'Collegamento interrotto.' : 'Pronto.',
    gvTesta: t ? 'Testa: ' + t : 'Trascina il dito sul video per girargli la testa.', gvCentro: () => app.muoviTesta(0, 0), gvFoto: () => app.fotoGuarda(), gvVedi: () => app.cheVedi(), gvVediN: S.gvP ? 'Sto guardando…' : 'Che cosa vedi?', gvDice: S.gvD,
    gvGiu: (e) => { if (!vivo) return; e.currentTarget.setPointerCapture?.(e.pointerId); app.gvP0 = { x: e.clientX, y: e.clientY, g: S.gvG, i: S.gvI }; }, gvSu: () => { app.gvP0 = null; },
    gvMuovi: (e) => { const p = app.gvP0; if (!p) return; const r = e.currentTarget.getBoundingClientRect(); app.muoviTesta(p.g - (e.clientX - p.x) / r.width * 62, p.i + (e.clientY - p.y) / r.height * 48); }, // l'immagine segue il dito
    ocSu: S.oc, ocBtn: S.oc ? 'Smetti di fare da occhio' : 'Usa la telecamera di questo dispositivo', ocGo: () => app.faOcchio(), ocTxt: S.oc ? 'Questo dispositivo fa da occhio di K3 finché resti in questa pagina. Puoi guardare da qui o da un altro telefono con lo stesso account.' : 'Finché non arrivano i pezzi, un telefono o un computer può fare da occhio.',
  };
}
