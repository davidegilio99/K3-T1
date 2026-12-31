// Tiene una copia dell'app sul telefono: si apre subito, anche senza rete
const CASSETTO = 'k3-b47bdd9881d7', FILE = ["/","/app.js","/font/oxanium-500.woff2","/font/oxanium-600.woff2","/font/oxanium-700.woff2","/font/saira-semi-condensed-400.woff2","/font/saira-semi-condensed-500.woff2","/font/saira-semi-condensed-600.woff2","/img/campo.png","/img/fessure.png","/img/icona-180.png","/img/icona-192.png","/img/icona-512.png","/img/matrice.png","/img/nucleo.png","/img/onda.png","/img/ottiche.png","/img/plancia.png","/img/prima.png","/img/sfera.png","/img/visore.png","/k3.wasm","/manifest.webmanifest","/stile.css"];
self.addEventListener('install', (e) => e.waitUntil(caches.open(CASSETTO).then((c) => c.addAll(FILE.map((f) => new Request(f, { cache: 'reload' })))).then(() => self.skipWaiting())));
self.addEventListener('activate', (e) => e.waitUntil(caches.keys().then((k) => Promise.all(k.filter((n) => n !== CASSETTO).map((n) => caches.delete(n)))).then(() => self.clients.claim())));
self.addEventListener('fetch', (e) => {
  const u = new URL(e.request.url); if (e.request.method !== 'GET' || u.origin !== location.origin || u.pathname.startsWith('/api/')) return;
  const chi = e.request.mode === 'navigate' && !u.pathname.startsWith('/installa') ? '/' : u.pathname;
  e.respondWith(caches.open(CASSETTO).then((c) => c.match(chi)).then((r) => r || fetch(e.request)));
});
// Notifiche: arrivano anche ad app chiusa
self.addEventListener('push', (e) => { let m = {}; try { m = e.data.json(); } catch (x) { /* senza testo */ } e.waitUntil(self.registration.showNotification(m.tit || 'K3-T1', { body: m.testo || '', tag: m.tag, icon: '/img/icona-192.png', badge: '/img/icona-192.png' })); });
self.addEventListener('notificationclick', (e) => { e.notification.close(); e.waitUntil(self.clients.matchAll({ type: 'window' }).then((l) => l[0] ? l[0].focus() : self.clients.openWindow('/'))); });
