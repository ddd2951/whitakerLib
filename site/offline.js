const OURS = 'whitakerLib-';
const VERSION = `${OURS}@VERSION@`;
const FILES = '@FILES@'.split(' ');

async function keepVersion() {
  const kept = await caches.open(VERSION);
  // NOTE: Without reload the browser can give files it remembers from the old version.
  await kept.addAll(FILES.map(file => new Request(file, { cache: 'reload' })));
}

async function dropOldVersions() {
  const names = await caches.keys();
  const old = names.filter(name => name.startsWith(OURS) && name !== VERSION);
  await Promise.all(old.map(name => caches.delete(name)));
}

async function answer(request) {
  const kept = await caches.open(VERSION);
  return await kept.match(request) ?? fetch(request);
}

addEventListener('install', event => event.waitUntil(keepVersion()));
addEventListener('activate', event => event.waitUntil(dropOldVersions()));
addEventListener('fetch', event => event.respondWith(answer(event.request)));

// NOTE: Only once the page is drawn, or it could get files of both versions.
addEventListener('message', ({ data }) => { if (data === 'take over') skipWaiting(); });
