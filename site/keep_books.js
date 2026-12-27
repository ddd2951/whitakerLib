// INFO: The reader's books and decks, kept in this browser. Each is on its own, so only the one that changed is
//  written.
const asked = kind => new Promise((resolve, reject) => {
  kind.onsuccess = () => resolve(kind.result);
  kind.onerror = () => reject(kind.error);
});

async function onShelf(how, use) {
  const opening = indexedDB.open('sager-books', 1);
  opening.onupgradeneeded = () => opening.result.createObjectStore('books', { autoIncrement: true });
  const shelf = await asked(opening);
  try {
    const all = shelf.transaction('books', how);
    const done = new Promise((resolve, reject) => {
      all.oncomplete = resolve;
      all.onabort = () => reject(all.error);
    });
    const [out] = await Promise.all([use(all.objectStore('books')), done]);
    return out;
  } finally {
    shelf.close();
  }
}

// INFO: Where each of the page's books is kept, and which writing of it the page has seen.
const places = new Map();
const newWriting = () => crypto.getRandomValues(new Uint32Array(2)).join('-');

// NOTE: A book that another tab has written since is left alone, and this one is kept beside it.
async function putOnShelf(store, place, text) {
  const isMine = place && (await asked(store.get(place.id)))?.writing === place.writing;
  const isRemoved = !text;
  if (isRemoved) {
    if (isMine) await asked(store.delete(place.id));
    return undefined;
  }

  const writing = newWriting();
  const book = { text, writing, when: Date.now() };
  const id = await asked(isMine ? store.put(book, place.id) : store.add(book));
  return { id, writing };
}

// INFO: A page being left has no time for the shelf, so what is not yet written goes here, which is done at once.
const LEFT = 'sager-books-left';
const leftBooks = () => JSON.parse(localStorage.getItem(LEFT) ?? '[]');

async function putLeftOnShelf() {
  const left = leftBooks();
  if (!left.length) return;
  await onShelf('readwrite', async store => {
    for (const { place, text } of left) {
      const books = await asked(store.getAll());
      const cameThereAfterAll = books.some(book => book.text === text);
      if (!cameThereAfterAll) await putOnShelf(store, place, text);
    }
  });
  localStorage.removeItem(LEFT);
}

const READING = 'sager-reading';

export function keepReading([at, ...reading]) {
  const id = places.get(at)?.id;
  if (id === undefined) return;
  try {
    localStorage.setItem(READING, JSON.stringify({ id, reading }));
  } catch {
    // INFO: Full. The next visit starts at the last work instead.
  }
}

// INFO: bring takes a text and says its number, below 0 for a deck. Gives the book that was read last and where in it,
//  or else the one that was written last, or -1.
export async function keptBooks(bring) {
  await putLeftOnShelf();
  const readAll = store => Promise.all([asked(store.getAllKeys()), asked(store.getAll())]);
  const [ids, books] = await onShelf('readonly', readAll);

  let last = -1;
  let lastWhen = 0;
  books.forEach(({ text, writing, when }, each) => {
    const at = bring(text);
    places.set(at, { id: ids[each], writing });
    const isBook = at >= 0;
    if (isBook && when > lastWhen) [last, lastWhen] = [at, when];
  });
  const { id, reading } = JSON.parse(localStorage.getItem(READING) ?? '{}');
  const read = [...places].find(([, place]) => place.id === id);
  return read ? [read[0], ...reading] : [last];
}

// INFO: What could not be written stays here, and is tried again with the next change.
const waiting = new Map();
let isWriting = false;

export function leaveBooks(books) {
  for (const { at, text } of books) waiting.set(at, text);
  if (!waiting.size) return;
  try {
    const left = leftBooks();
    for (const [at, text] of waiting) left.push({ place: places.get(at), text });
    localStorage.setItem(LEFT, JSON.stringify(left));
  } catch {
    // NOTE: Too large for it, so the shelf may still be in time.
    keepBooks([], () => {});
  }
}

export async function keepBooks(books, tell) {
  for (const { at, text } of books) waiting.set(at, text);
  if (isWriting || !waiting.size) return;
  isWriting = true;
  try {
    while (waiting.size) {
      const now = [...waiting];
      const written = await onShelf('readwrite', async store => {
        const out = [];
        for (const [at, text] of now) out.push([at, await putOnShelf(store, places.get(at), text)]);
        return out;
      });
      for (const [at, place] of written) places.set(at, place);
      // INFO: What changed meanwhile goes in the next round.
      for (const [at, text] of now) if (waiting.get(at) === text) waiting.delete(at);
    }
    tell(true);
  } catch {
    tell(false);
  }
  isWriting = false;
}
