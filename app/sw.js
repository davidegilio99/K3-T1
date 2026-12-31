// Tiene una copia dell'app sul telefono: si apre subito, anche senza rete
const CASSETTO = 'k3-VERSIONE', FILE = 'FILE';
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
