// INFO: Draws the Page that C++ makes, and sends back what is pressed and written. It knows nothing of what the page is
//  about. Each element has the number of its event as siteEvent. When C++ says there is something new, show draws it.
import { keepScrolled, keepTreebanks, keptScrolled, keptTreebanks } from './keep_treebank.js';
import { keepBooks, keepReading, keptBooks, leaveBooks } from './keep_books.js';
import loadSite from './site_module.mjs';

const site = await loadSite();
const kinds = site.kinds();
const styles = site.styles();
const root = document.getElementById('page');

// NOTE: These follow the C++: how door.cpp lays out a Node, and LineLook, Scroll and Differs.
//  A Node is kind, text, event, children, then 2 numbers of style bits.
const NODE_NUMBERS = 6;
const STYLES_AT = 4;
const NONE = 0xffffffff;
const LineLook = { plain: 0, faded: 1, arc: 2, preview: 3, under: 4, underPreview: 5 };
const Scroll = { stay: 0, top: 1, sentence: 2 };
const Differs = { text: 1, styles: 2 };

let elements = [];

const isInput = element => element.tagName === 'INPUT' || element.tagName === 'TEXTAREA';

function fitToText(input) { input.size = Math.max(6, input.value.length + 1); }

function writeInput(input, text) {
  if (input.type === 'file') return;
  if (input.value !== text) input.value = text;
  if (input.tagName === 'INPUT') fitToText(input);
}

function writeLink(link, text) {
  const space = text.indexOf(' ');
  link.href = text.slice(0, space);
  // NOTE: In a tab of its own, as leaving the page empties the Terminal.
  link.target = '_blank';
  link.rel = 'noopener';
  writeWords(link, text.slice(space + 1));
}

function writeWords(element, words) {
  const first = element.firstChild?.nodeType === Node.TEXT_NODE ? element.firstChild : null;
  if (words === undefined) first?.remove();
  else if (first) first.data = words;
  else element.prepend(words);
}

function writeText(element, text) {
  if (isInput(element)) writeInput(element, text ?? '');
  else if (element.tagName === 'A' && text !== undefined) writeLink(element, text);
  else writeWords(element, text);
}

function writeStyles(element, node) {
  element.className = styles.filter((_, style) => node[STYLES_AT + (style >> 5)] >> (style & 31) & 1).join(' ');
}

const DRAG_STARTS_AFTER = 6;
const SINKS_OVER = 80;
let drag;
let justDropped = false;
let byFinger = false;

document.addEventListener('pointerdown', ({ pointerType, button, target, clientX, clientY }) => {
  byFinger = pointerType !== 'mouse';
  justDropped = false;
  // INFO: A finger presses the parts, as moving it scrolls them.
  const lifted = button === 0 && target.closest?.(byFinger ? '.site-drag' : '.site-drag, .site-lift');
  drag = lifted ? { lifted, isPart: lifted.matches('.site-lift'), x: clientX, y: clientY } : undefined;
});

function ghostOf(element) {
  const { left, top, width, height } = element.getBoundingClientRect();
  const ghost = element.cloneNode(true);
  ghost.classList.add('site-ghost');
  Object.assign(ghost.style, { left: `${left}px`, top: `${top}px`, width: `${width}px`, height: `${height}px` });
  document.body.append(ghost);
  return ghost;
}

function lift() {
  const { lifted, isPart, y } = drag;
  const { left, top, width, height } = lifted.getBoundingClientRect();
  drag.ghost = ghostOf(lifted);
  drag.middle = { x: left + width / 2, y: top + height / 2 };
  drag.sinks = y - top + 16;

  if (isPart) {
    site.lift(lifted.siteEvent);
    show();
  }
  lifted.classList.add('lifted');
  root.classList.add(isPart ? 'dragging-part' : 'dragging');
}

document.addEventListener('pointermove', ({ target, clientX, clientY }) => {
  if (!drag) return;
  const x = clientX - drag.x;
  const y = clientY - drag.y;
  const way = Math.hypot(x, y);

  if (!drag.ghost) {
    const isScrolling = byFinger && Math.abs(x) > Math.abs(y);
    if (way < DRAG_STARTS_AFTER || isScrolling) return;
    lift();
  }
  if (drag.isPart) drag.ghost.classList.toggle('out', !target.closest?.('.site-window'));
  const sunk = drag.sinks * Math.min(1, way / SINKS_OVER);
  drag.ghost.style.transform = `translate(${x}px, ${y + sunk}px)`;
});

function dropCard(card, under) {
  const sentence = under?.closest('.site-sentence');
  if (!sentence) return false;
  if (!card.classList.contains('on') && site.press(card.siteEvent, false)) showWithChoices(card);
  return true;
}

function dropPart(under, isCancelled) {
  const slot = under?.closest('.site-slot.chosen');
  const isOutsideWindow = !isCancelled && !under?.closest('.site-window');
  const isTaken = slot ? site.press(slot.siteEvent, false) : site.letGo(isOutsideWindow);
  show();
  return Boolean(slot) || isTaken;
}

function removeGhost({ ghost, middle }, isTaken, { clientX, clientY }) {
  ghost.classList.add('settling');
  ghost.style.transform = isTaken ? `translate(${clientX - middle.x}px, ${clientY - middle.y}px) scale(0.2)` : 'none';
  if (isTaken) ghost.style.opacity = 0;
  setTimeout(() => ghost.remove(), 180);
}

function drop(up) {
  const dropped = drag;
  drag = undefined;
  if (!dropped?.ghost) return;
  // NOTE: The browser sends a click right after the drop, which is no press of its own.
  justDropped = true;
  setTimeout(() => { justDropped = false; }, 50);
  root.classList.remove('dragging', 'dragging-part');
  dropped.lifted.classList.remove('lifted');

  const isCancelled = up.type === 'pointercancel';
  const under = isCancelled ? null : document.elementFromPoint(up.clientX, up.clientY);
  const isTaken = dropped.isPart ? dropPart(under, isCancelled) : dropCard(dropped.lifted, under);
  removeGhost(dropped, isTaken, up);
}
document.addEventListener('pointerup', drop);
document.addEventListener('pointercancel', drop);

const HEAD_IN_SIGHT = { width: 100, height: 40 };
const furthestRight = () => innerWidth - HEAD_IN_SIGHT.width;
const furthestDown = () => innerHeight - HEAD_IN_SIGHT.height;
let moving;

document.addEventListener('pointerdown', ({ button, target, clientX, clientY }) => {
  const head = button === 0 && !target.closest?.('button') && target.closest?.('.site-window > .head');
  if (!head) return;
  const { left, top, width } = head.parentNode.getBoundingClientRect();
  moving = { x: clientX - left, y: clientY - top, width };
});

document.addEventListener('pointermove', ({ clientX, clientY }) => {
  if (!moving) return;
  const between = (least, most, at) => Math.max(least, Math.min(most, at));
  const left = between(HEAD_IN_SIGHT.width - moving.width, furthestRight(), clientX - moving.x);
  const top = between(0, furthestDown(), clientY - moving.y);
  root.style.setProperty('--window-x', `${left}px`);
  root.style.setProperty('--window-y', `${top}px`);
  root.classList.add('window-moved');
});

for (const ends of ['pointerup', 'pointercancel']) document.addEventListener(ends, () => { moving = undefined; });

addEventListener('resize', () => {
  const head = root.querySelector('.site-window > .head')?.getBoundingClientRect();
  const isInSight = head && head.left <= furthestRight() && head.top <= furthestDown();
  if (!isInSight) root.classList.remove('window-moved');
});

function download({ name, text }) {
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([text], { type: 'application/octet-stream' }));
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60_000);
}

const topOf = element => element.getBoundingClientRect().top;

const pickedNow = () => ({
  word: root.querySelector('.site-words > :has(> .on)'),
  choices: root.querySelector('.site-sentence > :last-child'),
});

const SPACE_UNDER_SEARCH = 16;

// INFO: How much of the text the search hovers over, with a little space under it.
function coveredOf(passage) {
  const searched = root.querySelector('.site-searched');
  return searched ? searched.getBoundingClientRect().bottom + SPACE_UNDER_SEARCH - topOf(passage) : 0;
}

let room = 0;
function makeRoom(passage, pixels) {
  room = pixels;
  passage.style.setProperty('--room', `${room}px`);
}

function uncover(passage, element) {
  const covered = coveredOf(passage);
  const hidden = covered - (topOf(element) - topOf(passage));
  if (!covered || hidden <= 1) return;
  const before = passage.scrollTop;
  passage.scrollTop -= hidden;
  const missing = hidden - (before - passage.scrollTop);
  if (missing > 1) makeRoom(passage, room + missing);
  // INFO: The words of a sentence can stick to the top, and then they only move after the text has.
  if (passage.scrollTop < before) uncover(passage, element);
}

// INFO: The room goes when the search is closed, and is only as large as it has to be at the start of the book.
function fitRoom(passage) {
  if (!room) return;
  const before = passage.scrollTop;
  const isSearching = root.querySelector('.site-searched');
  if (isSearching && before > 0) return;
  const roomBefore = room;
  makeRoom(passage, 0);
  passage.scrollTop = before - roomBefore;
  const sentence = root.querySelector('.site-sentence');
  if (sentence) uncover(passage, sentence);
}

function isInSight(word) {
  const passage = root.querySelector('.site-passage');
  const seen = passage.getBoundingClientRect();
  const { top, bottom } = word.getBoundingClientRect();
  return bottom > seen.top + coveredOf(passage) && top < seen.bottom;
}

function scrollToChoices(passage, words, choices, isAnotherList) {
  const seen = passage.getBoundingClientRect();
  const over = words.getBoundingClientRect();
  const list = choices.getBoundingClientRect();

  const topInSight = seen.top + coveredOf(passage);
  const hiddenByWords = Math.max(over.top, topInSight) + over.height - list.top;
  if (hiddenByWords > 1) {
    if (isAnotherList) passage.scrollTop -= hiddenByWords;
    return;
  }
  const belowSight = list.bottom - seen.bottom;
  const roomOverWords = over.top - topInSight;
  passage.scrollTop += Math.max(0, Math.min(belowSight, roomOverWords));
}

function showWithChoices(pressed, pressedAt = topOf(pressed)) {
  const before = pickedNow();
  const isInText = pressed.matches('.site-text, .site-paragraph > .site-column > .w');
  const isAway = before.word && !isInSight(before.word);
  const aroundText = '.site-top, .site-strip, .site-window, .site-tracks';
  const isAroundText = pressed.closest(aroundText) && !pressed.closest('.site-found');
  const isElsewhere = isAroundText || (isAway && pressed.closest('.site-tabs'));
  const beforeStrip = pressed.closest('.site-strip') && placeNow(root.querySelector('.site-passage'));
  show();
  if (beforeStrip) putBack(root.querySelector('.site-passage'), beforeStrip);
  if (isElsewhere) return;

  const { word, choices } = pickedNow();
  const passage = root.querySelector('.site-passage');
  // INFO: A sentence above can fold up as this one opens, and the word would go up with the text.
  if (isInText && word) passage.scrollTop += topOf(word.querySelector('.on')) - pressedAt;
  word?.scrollIntoView({ block: 'nearest' });

  const words = root.querySelector('.site-words');
  if (choices && choices !== words) {
    // INFO: Another list starts at its top. The one the reader is in stays where it is, also when a word in it unfolds.
    const isAnotherWord = word !== before.word && choices.matches('.site-links');
    const isAnotherList = isInText || choices !== before.choices || isAnotherWord;
    scrollToChoices(passage, words, choices, isAnotherList);
  }
  const isWord = isInText || pressed.closest('.site-words');
  if (isWord && word) uncover(passage, word.querySelector('.on'));
}

const hasEvent = element => (element?.siteEvent ?? NONE) !== NONE;

function pressableAround(element) {
  while (element !== root && !isInput(element) && !hasEvent(element)) element = element.parentNode;
  return element === root || isInput(element) ? null : element;
}

function pressText(element, { clientX, clientY }) {
  const isSelecting = !getSelection().isCollapsed;
  const spot = pieceSpotAt(clientX, clientY);
  if (isSelecting || !spot) return;
  const place = site.readingAt(element.siteEvent, spot.bytes).slice(1, 3);
  const pressedAt = topOfWord(place);
  if (site.pressText(element.siteEvent, spot.bytes)) showWithChoices(element, pressedAt);
}

function leaveAtTop(passage) {
  const { place, wasAt } = placeNow(passage) ?? {};
  if (!place) return;
  const words = elements[site.spotOf(...place)[0]].closest('.site-words');
  site.leaveAt(...place, wasAt - topOf(passage) + (words?.scrollTop ?? 0));
}

root.addEventListener('click', pressed => {
  if (justDropped || pressed.target.closest('a[href]')) return;
  leaveAtTop(root.querySelector('.site-passage'));
  const element = pressableAround(pressed.target);
  if (!element) return;
  pressed.preventDefault();

  if (element.matches('.site-text')) return pressText(element, pressed);

  const isByKeyboard = pressed.detail === 0;
  if (!site.press(element.siteEvent, byFinger && !isByKeyboard)) return;
  const file = site.toDownload();
  if (file) download(file);
  showWithChoices(element);
});

const PROMPT = '.site-terminal textarea';
const PROMPT_KEYS = ['Enter', 'Tab', 'ArrowUp', 'ArrowDown'];

root.addEventListener('keydown', pressed => {
  const { target, key } = pressed;
  const isCombined = pressed.shiftKey || pressed.ctrlKey || pressed.altKey || pressed.metaKey || pressed.isComposing;
  if (!target.matches(PROMPT) || !PROMPT_KEYS.includes(key) || isCombined) return;

  const isLineAbove = target.value.slice(0, target.selectionStart).includes('\n');
  const isLineBelow = target.value.slice(target.selectionEnd).includes('\n');
  if ((key === 'ArrowUp' && isLineAbove) || (key === 'ArrowDown' && isLineBelow)) return;

  pressed.preventDefault();
  if (site.pressKey(key)) show();
});

root.addEventListener('keydown', pressed => {
  const { target, key, isComposing } = pressed;
  if (!target.matches('.site-search > input') || key !== 'Enter' || isComposing) return;
  pressed.preventDefault();
  if (site.press(target.siteEvent, false)) show();
});

root.addEventListener('click', ({ target }) => {
  if (target.closest('.site-terminal') && getSelection().isCollapsed)
    root.querySelector(PROMPT)?.focus({ preventScroll: true });
});

function fitPrompt() {
  const prompt = root.querySelector(PROMPT);
  if (!prompt) return;
  prompt.style.height = 'auto';
  prompt.style.height = `${prompt.scrollHeight}px`;
  const terminal = prompt.closest('.site-terminal').parentNode;
  terminal.scrollTop = terminal.scrollHeight;
}

let over = null;
document.addEventListener('pointerover', ({ target, pointerType }) => {
  if (pointerType !== 'mouse') return;
  const next = target.closest?.('.site-ask, .site-land') ?? null;
  if (next === over) return;
  over = next;
  if (site.look(over?.siteEvent ?? NONE)) show();
});

async function takeFile(input) {
  const [file] = input.files;
  if (!file) return;
  const bytes = await file.arrayBuffer();
  // INFO: Empty again, so the same file can be picked twice.
  input.value = '';
  site.take(input.siteEvent, file.name, bytes);
  show();
}

root.addEventListener('input', ({ target }) => {
  if (target.type === 'file') return takeFile(target);
  if (target.tagName === 'INPUT') fitToText(target);
  if (target.matches(PROMPT)) fitPrompt();
  site.type(target.siteEvent, target.value);
});

const ROOM_FOR_COUNT = 15;
const ARC_HEIGHT = 14;
const svgElement = tag => document.createElementNS('http://www.w3.org/2000/svg', tag);
const middleOf = ({ left, right }) => (left + right) / 2;

const arc = (x1, y1, x2, y2, height) => `M${x1} ${y1} C${x1} ${height} ${x2} ${height} ${x2} ${y2}`;

function arcOver(from, to) {
  const y1 = from.top - ROOM_FOR_COUNT;
  const y2 = to.top - ROOM_FOR_COUNT;
  return arc(middleOf(from), y1, middleOf(to), y2, Math.min(y1, y2) - ARC_HEIGHT);
}

function arcUnder(from, to) {
  const y1 = from.bottom + 2;
  const y2 = to.bottom + 2;
  return arc(middleOf(from), y1, middleOf(to), y2, Math.max(y1, y2) + ARC_HEIGHT);
}

function sideways(from, to) {
  const y1 = (from.top + from.bottom) / 2;
  const y2 = (to.top + to.bottom) / 2;
  const middle = (from.right + to.left) / 2;
  return `M${from.right} ${y1} C${middle} ${y1} ${middle} ${y2} ${to.left} ${y2}`;
}

function placeIn(box, { left, right, top, bottom }) {
  const edge = box.getBoundingClientRect();
  const x = edge.left + box.clientLeft;
  const y = edge.top + box.clientTop - box.scrollTop;
  return { left: left - x, right: right - x, top: top - y, bottom: bottom - y };
}

function wordWithGloss(word) {
  const { left, right, top } = word.getBoundingClientRect();
  const parts = [...word.parentNode.querySelectorAll('.w, .site-gloss')];
  return { left, right, top, bottom: Math.max(...parts.map(part => part.getBoundingClientRect().bottom)) };
}

function pathOf(box, [from, to, , look]) {
  const isOver = look === LineLook.arc || look === LineLook.preview;
  const isUnder = look === LineLook.under || look === LineLook.underPreview;
  const shape = isOver ? arcOver : isUnder ? arcUnder : sideways;
  const [first, second] = [elements[from], elements[to]]
    .map(element => placeIn(box, isUnder ? wordWithGloss(element) : element.getBoundingClientRect()));

  const path = svgElement('path');
  path.setAttribute('d', shape(first, second));
  path.classList.toggle('faded', look === LineLook.faded);
  path.classList.toggle('preview', look === LineLook.preview || look === LineLook.underPreview);
  return path;
}

function drawLinesIn(box, lines) {
  const svg = svgElement('svg');
  svg.classList.add('site-lines');
  svg.append(...lines.map(line => pathOf(box, line)));
  box.querySelector(':scope > .site-lines')?.remove();
  box.append(svg);
}

let watched;
function drawLines(lines) {
  watched?.disconnect();
  const boxOf = ([, , within]) => elements[within];
  const boxes = new Set(lines.map(boxOf));
  const drawAll = () => boxes.forEach(box => drawLinesIn(box, lines.filter(line => boxOf(line) === box)));
  drawAll();
  watched = new ResizeObserver(drawAll);
  for (const box of boxes) watched.observe(box);
}

function drawBars(bars) {
  const drawn = new Map();
  for (const [within, from, to, width] of bars) {
    if (!drawn.has(within)) {
      const svg = svgElement('svg');
      svg.classList.add('site-bars');
      svg.setAttribute('viewBox', `0 0 ${width} 1`);
      svg.setAttribute('preserveAspectRatio', 'none');
      elements[within].append(svg);
      drawn.set(within, svg);
    }
    const bar = svgElement('rect');
    bar.setAttribute('x', from);
    bar.setAttribute('width', to - from);
    bar.setAttribute('height', 1);
    drawn.get(within).append(bar);
  }
}

// INFO: The text is mostly in long pieces, so a word in it is a spot: the element, and how far into its text in bytes,
//  as C++ counts.
const bytesIn = text => new TextEncoder().encode(text).length;
const lettersIn = (text, bytes) => new TextDecoder().decode(new TextEncoder().encode(text).subarray(0, bytes)).length;

function caretAt(x, y) {
  const found = document.caretPositionFromPoint?.(x, y);
  if (found) return { node: found.offsetNode, offset: found.offset };
  const range = document.caretRangeFromPoint?.(x, y);
  return range && { node: range.startContainer, offset: range.startOffset };
}

function rectIn(text, from, to) {
  const range = document.createRange();
  range.setStart(text, Math.max(0, from));
  range.setEnd(text, Math.min(text.length, to));
  return range.getClientRects();
}

function pieceSpotAt(x, y) {
  const { node, offset } = caretAt(x, y) ?? {};
  const element = node?.parentElement;
  if (node?.nodeType !== Node.TEXT_NODE || !element.matches('.site-text')) return;
  const isOnIt = ({ left, right, top, bottom }) => x >= left - 1 && x <= right + 1 && y >= top - 4 && y <= bottom + 4;
  const letter = [...rectIn(node, offset - 1, offset + 1)].find(isOnIt);
  const isPastWord = !/[\p{L}\p{M}]/u.test(node.data[offset - 1] ?? '');
  return letter && { element, bytes: bytesIn(node.data.slice(0, offset)), top: letter.top, isPastWord };
}

function spotAt(x, y) {
  const element = document.elementFromPoint(x, y);
  const inSentence = element?.closest('.site-sentence');
  if (inSentence) return { element: inSentence, bytes: 0, top: Infinity };
  if (element?.matches('.site-passage .w')) return { element, bytes: 0, top: topOf(element) };
  return pieceSpotAt(x, y);
}

function topOfWord([sentence, word]) {
  const [node, bytes] = site.spotOf(sentence, word) ?? [];
  const element = elements[node];
  if (!element?.matches('.site-text')) return element && topOf(element);
  const text = element.firstChild;
  const at = lettersIn(text.data, bytes);
  return rectIn(text, at, at + 1)[0]?.top;
}

const FINE = 8;
function wordAlong(passage, from, step) {
  const { left, top, height } = passage.getBoundingClientRect();
  const x = left + parseFloat(getComputedStyle(passage).paddingLeft) + 2;
  for (let y = from; y > top && y < top + height; y += step) {
    const spot = spotAt(x, y);
    // INFO: A line that is cut at the top is not where the reader is.
    if (spot && spot.top >= top - 1) return spot;
  }
}
const firstInSight = passage => wordAlong(passage, topOf(passage) + FINE, FINE);

function lastInSight(passage) {
  const { left, right, bottom } = passage.getBoundingClientRect();
  const first = wordAlong(passage, bottom - FINE, -FINE);
  if (!first || first.top === Infinity) return first;
  for (let x = right - parseFloat(getComputedStyle(passage).paddingRight); x > left; x -= FINE) {
    const spot = spotAt(x, first.top + FINE);
    if (spot && !spot.isPastWord) return spot;
  }
  return first;
}

function placeNow(passage) {
  const spot = firstInSight(passage);
  if (!spot) return;
  const place = site.readingAt(spot.element.siteEvent, spot.bytes).slice(1, 3);
  return { place, wasAt: topOfWord(place) };
}

function putBack(passage, kept) {
  const top = kept && topOfWord(kept.place);
  if (top !== undefined) passage.scrollTop += top - kept.wasAt;
}

let isNested = false;
function tellPlace(passage) {
  const spot = lastInSight(passage);
  if (!spot || !site.readTo(spot.element.siteEvent, spot.bytes)) return;
  isNested = true;
  show();
  isNested = false;
}

// INFO: Another width wraps every line anew, so the word at the top is put back there.
let wordAtTop;
let widthBefore;
new ResizeObserver(() => {
  const passage = root.querySelector('.site-passage');
  if (!passage || passage.clientWidth === widthBefore) return;
  widthBefore = passage.clientWidth;
  putBack(passage, wordAtTop);
}).observe(root);

const STILL_AFTER = 300;
let stillTimer;
root.addEventListener('scroll', ({ target }) => {
  if (target.matches('.site-tracks')) keepScrolled(site.openedBook(), target.scrollTop);
  if (!target.matches('.site-passage')) return;
  tellPlace(target);
  clearTimeout(stillTimer);
  stillTimer = setTimeout(keepWhereReading, STILL_AFTER);
}, { capture: true, passive: true });

function keep() {
  const books = site.toKeep();
  // INFO: A removed book has no text, and takes its treebanks with it.
  for (const { at, text } of books) if (!text) keepTreebanks(at, []).catch(() => {});
  keepBooks(books, isKept => { if (site.setKept(isKept)) show(); });
}

async function keepChangedTreebanks() {
  const changed = site.treebanksToKeep();
  if (!changed) return;
  const areKept = await keepTreebanks(changed.book, changed.files).catch(() => false);
  if (site.setTreebanksKept(changed.book, areKept)) show();
}

function scrollAnnotationsBack() {
  const annotations = root.querySelector('.site-tracks');
  if (annotations) annotations.scrollTop = keptScrolled(site.openedBook());
}

let bookOfTreebanks;
async function bringKeptTreebanks() {
  const book = site.openedBook();
  if (book === bookOfTreebanks) return;
  bookOfTreebanks = book;
  const kept = await keptTreebanks(book).catch(() => undefined);
  if (!kept || !site.bringTreebanks(book, kept)) return;
  show();
  scrollAnnotationsBack();
}

function keepWhereReading() {
  const passage = root.querySelector('.site-passage');
  const spot = passage && firstInSight(passage);
  if (!spot) return;
  wordAtTop = placeNow(passage);
  keepReading(site.readingAt(spot.element.siteEvent, spot.bytes));
}

addEventListener('pagehide', () => {
  site.leave();
  keepWhereReading();
  leaveBooks(site.toKeep());
});
// INFO: A page the browser brings back as it was has left its books already.
addEventListener('pageshow', ({ persisted }) => { if (persisted) location.reload(); });

function makeElement(kind) {
  const isFile = kind === 'file';
  const element = document.createElement(isFile ? 'input' : kind);
  if (isFile) element.type = 'file';
  if (kind === 'button') element.type = 'button';
  if (kind === 'textarea') {
    element.spellcheck = false;
    element.rows = 1;
    element.autocapitalize = 'off';
    element.setAttribute('autocorrect', 'off');
  }
  return element;
}

function placeElement(drawing, parent, next) {
  const { nodes, changes, before, textsLeft } = drawing;
  const at = elements.length;
  const node = nodes.subarray(at * NODE_NUMBERS, (at + 1) * NODE_NUMBERS);
  const [kind, text, event, children] = node;
  const [from, differs] = changes.subarray(at * 2, at * 2 + 2);

  const isNew = from === NONE;
  const element = isNew ? makeElement(kinds[kind]) : before[from];
  elements.push(element);
  element.siteEvent = event;
  if (differs & Differs.styles) writeStyles(element, node);
  if (differs & Differs.text) writeText(element, text === NONE ? undefined : textsLeft.next().value);

  const hasWords = text !== NONE && !isInput(element);
  let inside = hasWords ? element.firstChild.nextSibling : element.firstChild;
  for (let child = 0; child < children; ++child) inside = placeElement(drawing, element, inside);

  if (!isNew) return element.nextSibling;
  parent.insertBefore(element, next);
  return next;
}

function drawElements({ nodes, changes, texts }) {
  const before = elements;
  const stays = new Set();
  for (let at = 0; at < changes.length; at += 2) stays.add(changes[at]);
  before.forEach((element, at) => {
    if (!stays.has(at) && element.isConnected) element.remove();
  });
  if (!before.length) root.textContent = nodes.length ? '' : 'draw() gave an empty Page.';

  elements = [];
  const drawing = { nodes, changes, before, textsLeft: texts.values() };
  let next = root.firstChild;
  while (elements.length * NODE_NUMBERS < nodes.length) next = placeElement(drawing, root, next);
}

// INFO: A long sentence scrolls in itself, and its buttons stay at the bottom of it, over the words.
function showPickedInSentence() {
  const words = root.querySelector('.site-words');
  const picked = words?.querySelector('.on');
  if (!picked) return;
  words.scrollTop = 0;
  const buttons = words.querySelector(':scope > .site-buttons')?.offsetHeight ?? 0;
  const hidden = picked.getBoundingClientRect().bottom + buttons - words.getBoundingClientRect().bottom;
  words.scrollTop = Math.max(0, hidden);
}

function scrollAsAsked({ scroll, readFrom, pixelsAboveTop }, before) {
  const passage = root.querySelector('.site-passage');
  const sentence = root.querySelector('.site-sentence');
  if (scroll === Scroll.stay && before && !sentence) putBack(passage, before);
  if (scroll === Scroll.sentence) sentence?.scrollIntoView({ block: 'nearest' });
  if (scroll === Scroll.top) {
    makeRoom(passage, 0);
    passage.scrollTop = 0;
    const isAtStart = readFrom.every(number => number === 0);
    if (!isAtStart) putBack(passage, { place: readFrom, wasAt: topOf(passage) + coveredOf(passage) + pixelsAboveTop });
    if (sentence) uncover(passage, sentence);
    showPickedInSentence();
    wordAtTop = placeNow(passage);
  }
}

function focusInput() {
  const toFocus = [PROMPT, 'input:not([type=file], .site-search > input)', 'textarea'];
  const input = toFocus.map(which => root.querySelector(which)).find(Boolean);
  const isWriting = isInput(document.activeElement);
  // NOTE: On a touch screen it would bring up the keyboard for every word.
  const hasMouse = matchMedia('(pointer: fine)').matches;
  if (!input || isWriting || !hasMouse) return;
  input.focus({ preventScroll: true });
  input.setSelectionRange(input.value.length, input.value.length);
}

const searchedWord = () => root.querySelector('.site-searched > :first-child > .name')?.textContent;

function inFours(numbers) {
  const out = [];
  for (let at = 0; at < numbers.length; at += 4) out.push([...numbers.subarray(at, at + 4)]);
  return out;
}

function show() {
  const searchedBefore = searchedWord();
  const wereAnnotationsOpen = root.querySelector('.site-tracks');
  const isSentenceOpen = root.querySelector('.site-sentence');
  const before = isSentenceOpen && placeNow(root.querySelector('.site-passage'));

  const page = site.draw();
  if (page.isDay !== isDay()) chooseDay(page.isDay);
  const lines = inFours(page.lines);
  const bars = inFours(page.bars);
  // NOTE: What is drawn is not in the Page, so it has to be gone when its elements are placed.
  root.querySelectorAll('.site-lines, .site-bars').forEach(svg => svg.remove());
  drawElements(page);
  fitRoom(root.querySelector('.site-passage'));
  if (searchedWord() && searchedWord() !== searchedBefore) root.querySelector('.site-searched').scrollTop = 0;
  fitPrompt();
  drawLines(lines);
  drawBars(bars);
  scrollAsAsked(page, before);
  if (!wereAnnotationsOpen) scrollAnnotationsBack();

  // NOTE: Another percentage can wrap the top line and move the text, so telling it must not lead to telling it again.
  if (!isNested) tellPlace(root.querySelector('.site-passage'));
  keep();
  keepChangedTreebanks();
  bringKeptTreebanks();
  focusInput();
}

async function keepOffline() {
  const kept = await navigator.serviceWorker.register('offline.js');
  const takeOver = () => kept.waiting?.postMessage('take over');
  const watchNewVersion = () => kept.installing?.addEventListener('statechange', takeOver);
  kept.addEventListener('updatefound', watchNewVersion);
  watchNewVersion();
  takeOver();
}

// INFO: The greeting is still there then, and drawing the page takes both away.
const SLOW_AFTER = 5000;
const slowTimer = setTimeout(() => {
  const message = document.createElement('p');
  message.role = 'status';
  message.textContent = 'Your books are not opening. Close other tabs with this page, or reload it.';
  root.append(message);
}, SLOW_AFTER);

// NOTE: Safari, and every browser on an iPhone or iPad, deletes what a page stored after seven days of use without a
//  visit to it. A page on the home screen is spared, but has a store of its own.
const isSafari = 'GestureEvent' in window;
const isOnHomeScreen = navigator.standalone === true || matchMedia('(display-mode: standalone)').matches;
site.setForgetful(isSafari && !isOnHomeScreen);
site.setDay(isDay());

try {
  const [last, top = NONE, topWord = 0, open = NONE, word = 0] = await keptBooks(text => site.bring(text));
  site.start(last < 0 ? NONE : last, top, topWord, open, word);
} catch {
  site.setKept(false);
}
clearTimeout(slowTimer);
show();
addEventListener('dayornight', () => { if (site.setDay(isDay())) show(); });
// NOTE: Browsers only have it over https or on the computer itself. Without it the page works, but only online.
if ('serviceWorker' in navigator) keepOffline().catch(() => {});
