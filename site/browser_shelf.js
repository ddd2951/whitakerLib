export const asked = kind => new Promise((resolve, reject) => {
  kind.onsuccess = () => resolve(kind.result);
  kind.onerror = () => reject(kind.error);
});

export async function onShelf({ database, store }, how, use) {
  const opening = indexedDB.open(database, 1);
  opening.onupgradeneeded = () => opening.result.createObjectStore(store, { autoIncrement: true });
  const shelf = await asked(opening);
  try {
    const all = shelf.transaction(store, how);
    const done = new Promise((resolve, reject) => {
      all.oncomplete = resolve;
      all.onabort = () => reject(all.error);
    });
    const [out] = await Promise.all([use(all.objectStore(store)), done]);
    return out;
  } finally {
    shelf.close();
  }
}
