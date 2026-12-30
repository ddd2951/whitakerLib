// INFO: The treebank files of each book, kept in this browser but apart from the books. They are paired anew at
//  each visit.
import { asked, onShelf } from './browser_shelf.js';
import { shelfIdOf } from './keep_books.js';

const TREEBANKS = { database: 'sager-annotations', store: 'files' };

// INFO: How far down the annotations of each book the reader was.
const SCROLLED = 'sager-annotations-scrolled';
const scrolledInAll = () => JSON.parse(localStorage.getItem(SCROLLED) ?? '{}');

export function keepScrolled(book, pixels) {
  const id = shelfIdOf(book);
  if (id === undefined) return;
  try {
    localStorage.setItem(SCROLLED, JSON.stringify({ ...scrolledInAll(), [id]: pixels }));
  } catch {
    // INFO: Full. The next visit starts at the top.
  }
}

export const keptScrolled = book => scrolledInAll()[shelfIdOf(book)] ?? 0;

export async function keepTreebanks(book, files) {
  const id = shelfIdOf(book);
  if (id === undefined) return false;
  await onShelf(TREEBANKS, 'readwrite', store =>
    asked(files.length === 0 ? store.delete(id) : store.put(files, id)));
  return true;
}

export async function keptTreebanks(book) {
  const id = shelfIdOf(book);
  if (id === undefined) return undefined;
  return onShelf(TREEBANKS, 'readonly', store => asked(store.get(id)));
}
