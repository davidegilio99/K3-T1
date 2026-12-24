// Notifiche web push: testo cifrato (RFC 8291) e firma del server (VAPID, RFC 8292), solo con WebCrypto.
const enc = new TextEncoder(), C = { name: 'ECDH', namedCurve: 'P-256' }, F = { name: 'ECDSA', namedCurve: 'P-256' };
export const b64 = (b) => btoa(String.fromCharCode(...new Uint8Array(b))).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
export const da64 = (t) => Uint8Array.from(atob(t.replace(/-/g, '+').replace(/_/g, '/')), (c) => c.charCodeAt(0));
const unisci = (...l) => { const o = new Uint8Array(l.reduce((n, x) => n + x.length, 0)); let k = 0; for (const x of l) { o.set(x, k); k += x.length; } return o; };
const deriva = async (segreto, salt, info, byte) => new Uint8Array(await crypto.subtle.deriveBits({ name: 'HKDF', hash: 'SHA-256', salt, info }, await crypto.subtle.importKey('raw', segreto, 'HKDF', false, ['deriveBits']), byte * 8));

export async function nuoveChiavi() { const k = await crypto.subtle.generateKey(F, true, ['sign', 'verify']); return { pub: b64(await crypto.subtle.exportKey('raw', k.publicKey)), priv: await crypto.subtle.exportKey('jwk', k.privateKey) }; }
export async function cifraPush(testo, p256dh, auth) {
  const lui = da64(p256dh), io = await crypto.subtle.generateKey(C, true, ['deriveBits']), mia = new Uint8Array(await crypto.subtle.exportKey('raw', io.publicKey)), salt = crypto.getRandomValues(new Uint8Array(16));
  const comune = new Uint8Array(await crypto.subtle.deriveBits({ name: 'ECDH', public: await crypto.subtle.importKey('raw', lui, C, false, []) }, io.privateKey, 256));
  const ikm = await deriva(comune, da64(auth), unisci(enc.encode('WebPush: info\0'), lui, mia), 32), cek = await deriva(ikm, salt, enc.encode('Content-Encoding: aes128gcm\0'), 16), nonce = await deriva(ikm, salt, enc.encode('Content-Encoding: nonce\0'), 12);
  const corpo = new Uint8Array(await crypto.subtle.encrypt({ name: 'AES-GCM', iv: nonce }, await crypto.subtle.importKey('raw', cek, 'AES-GCM', false, ['encrypt']), unisci(enc.encode(testo), new Uint8Array([2]))));
  return unisci(salt, new Uint8Array([0, 0, 16, 0, mia.length]), mia, corpo);
}
export async function gettone(endpoint, chiavi, sito) { const t = b64(enc.encode(JSON.stringify({ typ: 'JWT', alg: 'ES256' }))) + '.' + b64(enc.encode(JSON.stringify({ aud: new URL(endpoint).origin, exp: Math.floor(Date.now() / 1000) + 12 * 3600, sub: sito }))); return t + '.' + b64(await crypto.subtle.sign({ name: 'ECDSA', hash: 'SHA-256' }, await crypto.subtle.importKey('jwk', chiavi.priv, F, false, ['sign']), enc.encode(t))); }
// restituisce lo stato HTTP: 404 e 410 vogliono dire che quel telefono non c'è più
export async function spingi(tel, dati, chiavi, sito) { const r = await fetch(tel.endpoint, { method: 'POST', headers: { 'content-encoding': 'aes128gcm', 'content-type': 'application/octet-stream', ttl: '3600', urgency: 'high', authorization: `vapid t=${await gettone(tel.endpoint, chiavi, sito)}, k=${chiavi.pub}` }, body: await cifraPush(JSON.stringify(dati), tel.p256dh, tel.auth) }); await r.body?.cancel(); return r.status; }
