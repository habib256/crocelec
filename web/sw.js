// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Copie locale du site, pour l'ouvrir sans Internet. build_wasm.sh remplace
// @VERSION@ par l'empreinte des fichiers : une nouvelle version, un nouveau cache.
var version = '@VERSION@';
var cache = 'crocelec-' + version;
var fichiers = ['./', 'crocelec.js?v=' + version, 'crocelec.wasm?v=' + version, 'licences.txt'];

self.addEventListener('install', function (e) {
  e.waitUntil(caches.open(cache).then(function (c) {
    return c.addAll(fichiers.map(function (f) { return new Request(f, { cache: 'reload' }); }))
      .then(function () { return c.match('./'); })
      .then(function (r) { return r.text(); })
      .then(function (page) {
        // Site en cours de mise à jour : on retentera à la prochaine visite.
        if (page.indexOf(version) < 0) return caches.delete(cache).then(function () { throw new Error('versions mélangées'); });
      });
  }));
});
self.addEventListener('message', function (e) { if (e.data === 'activer') self.skipWaiting(); });
self.addEventListener('activate', function (e) {
  e.waitUntil(caches.keys().then(function (noms) {
    return Promise.all(noms.map(function (n) {
      if (n.indexOf('crocelec-') === 0 && n !== cache) return caches.delete(n);
    }));
  }));
});
self.addEventListener('fetch', function (e) {
  if (e.request.method !== 'GET') return;
  var cle = e.request.mode === 'navigate' && !/licences/.test(e.request.url) ? './' : e.request;
  e.respondWith(caches.open(cache).then(function (c) { return c.match(cle); })
    .then(function (r) { return r || fetch(e.request); }));
});
