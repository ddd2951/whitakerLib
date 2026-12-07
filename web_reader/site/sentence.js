import { $, element } from './dom.js';
import * as popup from './popup.js';
import { enrolledRules } from './grammar/rules/enrolled_rules.mjs';
import { applyPairRule, matchingPairs } from './grammar/rules/pair_rule.mjs';
import * as text from './text.js';
import { loadWasm } from './wasm.js';

let loading;
let library;
let rules = [];
let sentence;
let shown;
let request = 0;
let activeHint;
let moves = [];
let picked = null;
let passageSource;
const sessions = new Map();
const wordOwners = new Map();
let hints = [];
let lookup = null;

export function setLookup(word) { lookup = word; }

const toolsOn = () => document.documentElement.hasAttribute('data-sentence-build');

export function setPassage(source) {
  if (source === passageSource) return;
  ++request;
  for (const session of sessions.values()) session.sentence.delete();
  sessions.clear();
  wordOwners.clear();
  passageSource = source;
  shown = null;
  sentence = null;
}

text.setSentenceReadings(index => {
  const owner = wordOwners.get(index);
  if (!owner) return null;
  const { sentence: live, word } = owner;
  const all = live.readingCount(word);
  let off;
  for (let r = 0; r < all; ++r)
    if (live.disabled(live.cell(word, r))) (off ??= []).push(r);
  return off ? { all, off } : null;
});

const title = id => id[0].toUpperCase() + id.slice(1).replaceAll('_', ' ');
const status = message => { $('sentence-status').textContent = message; };
const feedback = message => { $('sentence-rule-result').textContent = message; };
const autoRun = () => $('sentence-auto').checked;
const ruleFor = id => rules.find(rule => rule.id === id);
const pairName = words => words.map(word => shown.written[word][0]).join(' and ');
const ensureLoaded = () => (loading ??= load().catch(error => {
  loading = null;
  throw error;
}));
if (toolsOn()) ensureLoaded().catch(() => {});

const jsHasPair = (id, first, second) => matchingPairs(sentence, first, second, ruleFor(id).rule, true).length > 0;

function prompt(rule, { anchor, answers, inScope, question, outside }) {
  const words = answer => rule.anchor === 'second' ? [answer, anchor] : [anchor, answer];
  const restriction = (first, second) => inScope.includes(rule.anchor === 'second' ? first : second) ? '' : outside;
  const match = (answer, firstOnly = false) =>
    answer === anchor || restriction(...words(answer)) ? [] : rule.pairs(...words(answer), firstOnly);
  return { id: rule.id, kind: rule.linkKind, anchor, answers, question, words, restriction, match };
}

const ruleHint = rule => ({
  id: rule.id, label: rule.label,
  suggest: center => library.sentenceSuggestions(sentence, rule, shown.gaps, center, moves, jsHasPair)
    .map(suggestion => prompt(rule, suggestion)),
});

const guideMe = {
  id: 'guide_me', label: 'Guide me',
  suggest(center) {
    const guided = library.sentenceGuide(sentence, rules, shown.gaps, center, moves, jsHasPair);
    if (!guided) return [];
    const recommended = guided.answers.length === 1 ? guided.answers[0] : null;
    return [{ ...prompt(ruleFor(guided.rule), guided), recommended }];
  },
};

async function load() {
  const { default: createModule } = await import('./sentence.mjs');
  library = await loadWasm(createModule, 'sentence.wasm', bytes =>
    status(`Loading Sentence (${(bytes / 1e6).toFixed(1)} MB) …`));
  const cppRules = library.sentenceRules().map(entry => ({
    ...entry, language: 'C++',
    pairs: (first, second, firstOnly) => library.sentenceRulePairs(sentence, entry.id, first, second, firstOnly),
    run: (first, second) => library.runSentenceRule(sentence, entry.id, first, second),
  }));
  const jsRules = enrolledRules.map(entry => ({
    ...entry, language: 'JS',
    pairs: (first, second, firstOnly) => matchingPairs(sentence, first, second, entry.rule, firstOnly),
    run: (first, second) => applyPairRule(sentence, first, second, entry.rule),
  }));
  rules = [...cppRules, ...jsRules].map(rule => ({ ...rule, name: title(rule.id), enabled: true }));
  hints = [...rules.map(ruleHint), guideMe];
  addHintButtons();
  for (const rule of rules) {
    const row = element('label', 'sentence-rule');
    const toggle = element('input');
    toggle.type = 'checkbox';
    toggle.checked = rule.enabled;
    toggle.addEventListener('change', () => toggleRule(rule, toggle.checked));
    row.append(toggle, ` ${rule.name} · ${rule.language}`, element('small', 'dim', rule.hint));
    $('sentence-rules').append(row);
  }
}

function sentenceAround(word) {
  let first = 0;
  for (const match of text.source.matchAll(/[^.!?…]+(?:[.!?…]+|$)/gu)) {
    const written = [...match[0].matchAll(text.WORD)];
    const gaps = written.map((at, i) =>
      match[0].slice(i ? written[i - 1].index + written[i - 1][0].length : 0, at.index));
    if (word < first + written.length) return { source: text.source, first, line: match[0], written, gaps };
    first += written.length;
  }
  return null;
}

function counts(word) {
  const all = sentence.readingCount(word);
  let on = 0;
  for (let r = 0; r < all; ++r)
    if (!sentence.disabled(sentence.cell(word, r))) ++on;
  return { on, all };
}

function hintMessage(message) {
  $('sentence-hint-question').textContent = message;
  $('sentence-hint-line').hidden = !message;
  $('sentence-cancel-hint').hidden = !activeHint;
  for (const button of $('sentence-hints').querySelectorAll('[data-hint]'))
    button.setAttribute('aria-pressed', String(button.dataset.hint === activeHint?.button));
}

function openHint(hint,
                  center = activeHint?.anchor ?? picked ?? Math.max(0, (text.last ?? shown.first) - shown.first)) {
  const [suggestion] = hint.suggest(center);
  picked = null;
  activeHint = suggestion && { ...suggestion, button: hint.id };
  if (!activeHint && hint === guideMe) {
    const open = rules.some(rule => rule.enabled && ruleHint(rule).suggest(center).length);
    hintMessage(open ? 'No sure move left. The hints below still offer choices.' : 'No further moves to suggest.');
  }
  else if (!activeHint) hintMessage('No nearby words fit this hint.');
  update();
  if (activeHint) $('sentence-words').querySelector(`[data-word="${activeHint.anchor}"]`)?.focus();
  else $('sentence-hints').querySelector(`[data-hint="${hint.id}"]`)?.focus();
}

function startHint(hint) {
  if (activeHint?.button === hint.id) return cancelHint();
  feedback('');
  openHint(hint);
}

function addLinks(pairs, kind) {
  const previous = sentence.links();
  const added = [];
  for (const [first, second] of pairs) {
    if (previous.some(link => link.first === first && link.second === second && link.kind === kind)) continue;
    const result = sentence.setLink(first, second, kind, true);
    if (result !== 'ok') {
      for (const [from, to] of added) sentence.removeLink(from, to, kind);
      hintMessage(`Could not link the readings. ${result}`);
      return null;
    }
    added.push([first, second]);
  }
  return added;
}

function answerHint(word) {
  const pairs = activeHint.match(word);
  if (!pairs.length) {
    const rule = ruleFor(activeHint.id);
    let reason = 'Choose a word other than the marked word.';
    if (word !== activeHint.anchor)
      reason = activeHint.restriction(...activeHint.words(word)) ||
        `${rule.name} found no compatible readings for ${pairName(activeHint.words(word))}. ${rule.hint}`;
    hintMessage(`${activeHint.question} ${reason}`);
    return;
  }
  const { id, kind } = activeHint;
  const words = activeHint.words(word);
  const rule = ruleFor(id);
  const pair = pairName(words);
  const advice = !rule.enabled ? 'Enable the rule to check their readings.'
    : autoRun() ? '' : 'Turn on auto-run to check their readings.';
  acceptHint({ id, kind, words, pairs, message: `You · linked ${pair} · ${rule.name}` }, words[0],
             `You linked ${pair}. ${advice}`.trim());
}

function acceptHint({ id, kind, words, pairs, message }, center, notice = message) {
  const { button } = activeHint;
  const added = addLinks(pairs, kind);
  if (!added) return;
  const newMove = !moves.some(move => move.id === id && move.words[0] === words[0] && move.words[1] === words[1]);
  if (newMove) moves.push({ id, words });
  activeHint = null;
  hintMessage(notice);
  finishMove(added.length || newMove ? [message] : [], () => {
    if (button === guideMe.id) return openHint(guideMe, center);
    update();
    $('sentence-hints').querySelector(`[data-hint="${button}"]`)?.focus();
  });
}

function pick(word) {
  if (toolsOn() && lookup) return openPopup(word);
  if (activeHint) return answerHint(word);
  picked = word;
}

function keepOnly(word, kept) {
  for (let r = 0; r < sentence.readingCount(word); ++r) {
    const cell = sentence.cell(word, r);
    if (cell !== kept) sentence.disableReading(cell);
  }
}

function describe(word, r) {
  const { caseOf, number, gender, tense, voice, mood, person } = sentence.detail(word, r).form.grammar;
  const said = [caseOf, number, gender, tense, voice, mood].filter(value => value && value !== 'any');
  if (person) said.push(`person ${person}`);
  return `${sentence.dictionaryForm(word, r).text.split(',')[0]} · ${said.join(' ')}`;
}

function choose(word, r) {
  const cell = sentence.cell(word, r);
  moves.push({ id: 'choose', words: [word, word], cell });
  keepOnly(word, cell);
  finishMove([`You · chose ${shown.written[word][0]} as ${describe(word, r)}`], update, true);
}

function exclude(word, r) {
  const cell = sentence.cell(word, r);
  moves.push({ id: 'exclude', words: [word, word], cell });
  const said = describe(word, r);
  sentence.disableReading(cell);
  finishMove([`You · excluded ${shown.written[word][0]} as ${said}`], update, true);
}

function link(rule, words) {
  const answer = rule.anchor === 'second' ? words[0] : words[1];
  if (activeHint?.id === rule.id && activeHint.words(answer).join() === words.join()) return answerHint(answer);
  const pairs = rule.pairs(...words, false);
  if (!pairs.length || !addLinks(pairs, rule.linkKind)) return;
  moves.push({ id: rule.id, words });
  finishMove([`You · linked ${pairName(words)} · ${rule.name}`], update, true);
}

function tools(word, reopen) {
  const box = element('div', 'wlib-sentence');
  const act = action => () => { popup.close(); action(); reopen(); };
  const live = [];
  for (let r = 0; r < sentence.readingCount(word); ++r)
    if (!sentence.disabled(sentence.cell(word, r))) live.push(r);
  for (const r of live) {
    const row = element('div', 'wlib-sentence-row');
    row.append(element('span', '', describe(word, r)));
    row.title = sentence.detail(word, r).meaning ?? '';
    for (const [label, action] of [['Keep only', choose], ['Exclude', exclude]]) {
      if (label === 'Keep only' && live.length === 1) continue;
      const button = element('button', '', label);
      button.type = 'button';
      button.addEventListener('click', act(() => action(word, r)));
      row.append(button);
    }
    box.append(row);
  }
  for (const rule of rules.filter(rule => rule.enabled)) {
    const partners = [];
    for (const suggestion of library.sentenceSuggestions(sentence, rule, shown.gaps, 0, moves, jsHasPair)) {
      const { words } = prompt(rule, suggestion);
      if (suggestion.anchor === word) partners.push(...suggestion.answers.map(answer => words(answer)));
      else if (suggestion.answers.includes(word)) partners.push(words(word));
    }
    if (!partners.length) continue;
    const row = element('div', 'wlib-sentence-row', `${rule.name}:`);
    for (const words of partners) {
      const other = words[0] === word ? words[1] : words[0];
      const button = element('button', '', shown.written[other][0]);
      button.type = 'button';
      button.title = `Link ${pairName(words)}`;
      button.addEventListener('click', act(() => link(rule, words)));
      row.append(button);
    }
    box.append(row);
  }
  return box.childElementCount ? box : null;
}

function openPopup(word) {
  const button = $('sentence-words').querySelector(`[data-word="${word}"]`);
  const at = shown.first + word;
  popup.show(shown.written[word][0], text.answerAt(at, lookup), button.getBoundingClientRect(),
             tools(word, () => openPopup(word)));
  if (!activeHint?.answers.includes(word) || !activeHint.match(word, true).length) return;
  const pick = element('button', 'wlib-hint-pick', 'Pick for the hint');
  pick.type = 'button';
  pick.title = activeHint.question;
  pick.addEventListener('click', () => {
    popup.close();
    answerHint(word);
  });
  $('wlib-popup').querySelector('.wlib-word').firstChild.after(' ', pick);
}

text.setPopupTools((i, reopen) => {
  if (!toolsOn()) return null;
  if (!library) {
    ensureLoaded().catch(() => {});
    return null;
  }
  try {
    enter(sentenceAround(i));
  } catch {
    return null;
  }
  return tools(i - shown.first, reopen);
});

document.addEventListener('mousedown', e => {
  if (document.documentElement.dataset.window === 'sentence' && !e.target.closest?.('#wlib-popup, .sentence-word'))
    popup.close();
});

function showHintAnswers() {
  const hint = activeHint;
  const answers = new Set(hint.answers.filter(answer => hint.match(answer, true).length));
  let prompt = 'Choose an outlined word.';
  if (!answers.size) prompt = 'No compatible answers remain for this hint.';
  else if (answers.size === 1) {
    const [answer] = answers;
    prompt = `Only ${shown.written[answer][0]} fits this hint. Click it to link the words.`;
  }
  hintMessage(`${hint.question} ${prompt}`);
  return answers;
}

function update() {
  const answers = activeHint ? showHintAnswers() : null;
  const words = $('sentence-words');
  const focus = words.contains(document.activeElement) ? document.activeElement.dataset.word : null;
  let offset = 0;
  let on = 0;
  let all = 0;
  words.replaceChildren();
  for (const [word, match] of shown.written.entries()) {
    const { on: live, all: total } = counts(word);
    const state = live === 0 ? 'conflict'
      : live === 1 && live < total ? 'settled'
      : live < total ? 'narrowing' : 'open';
    const button = element('button', `sentence-word ${state}`, match[0]);
    button.type = 'button';
    button.dataset.word = word;
    if (activeHint?.anchor === word) {
      button.classList.add('sentence-anchor');
      button.setAttribute('aria-label', `${match[0]}, hint word`);
    } else if (answers?.has(word)) {
      button.classList.add('sentence-answer');
      const recommended = activeHint.recommended === word;
      button.classList.toggle('sentence-recommended', recommended);
      button.setAttribute('aria-label', `${match[0]}, ${recommended ? 'suggested first' : 'compatible answer'}`);
    }
    button.title = `${live} of ${total} readings on`;
    button.addEventListener('click', () => pick(word));
    words.append(shown.line.slice(offset, match.index), button);
    if (focus === String(word)) button.focus({ preventScroll: true });
    offset = match.index + match[0].length;
    on += live;
    all += total;
  }
  words.append(shown.line.slice(offset));
  $('sentence-count').textContent = `${on} of ${all} readings on`;
}

function clearSelection() {
  activeHint = null;
  hintMessage('');
  feedback('');
}

function cancelHint() {
  clearSelection();
  update();
}

function runOnPair(rule, words) {
  const [first, second] = words;
  if (!rule.pairs(first, second, true).length) return null;
  const before = counts(first).on + counts(second).on;
  rule.run(first, second);
  const changed = before - counts(first).on - counts(second).on;
  return changed;
}

function snapshot(live, moves, messages) {
  const off = [];
  for (let word = 0; word < live.wordCount(); ++word) {
    for (let r = 0; r < live.readingCount(word); ++r) {
      const cell = live.cell(word, r);
      if (live.disabled(cell)) off.push(cell);
    }
  }
  return { off, links: live.links(), moves: [...moves], messages };
}

function recordStep(messages) {
  const session = sessions.get(shown.first);
  session.history.splice(session.step + 1, Infinity, snapshot(sentence, moves, messages));
  ++session.step;
  showHistory();
}

function goToStep(index) {
  const session = sessions.get(shown.first);
  const step = session.history[index];
  if (!step || index === session.step) return;
  const off = new Set(step.off);
  for (const link of sentence.links()) sentence.removeLink(link.first, link.second, link.kind);
  for (const link of step.links) sentence.setLink(link.first, link.second, link.kind, link.possible);
  for (let word = 0; word < sentence.wordCount(); ++word) {
    for (let r = 0; r < sentence.readingCount(word); ++r) {
      const cell = sentence.cell(word, r);
      if (off.has(cell)) sentence.disableReading(cell);
      else sentence.enableReading(cell);
    }
  }
  moves = [...step.moves];
  session.step = index;
  picked = null;
  clearSelection();
  update();
  showHistory();
}

function showHistory() {
  const { step, history } = sessions.get(shown.first);
  $('sentence-history').hidden = history.length === 1;
  $('sentence-undo').disabled = step === 0;
  $('sentence-redo').disabled = step === history.length - 1;
  const log = $('sentence-log');
  log.replaceChildren();
  for (let i = history.length - 1; i >= 0; --i) {
    const [label, ...details] = history[i].messages;
    const entry = element('li');
    const button = element('button', '', label);
    button.type = 'button';
    if (i === step) button.setAttribute('aria-current', 'step');
    button.addEventListener('click', () => {
      goToStep(i);
      log.querySelector('[aria-current="step"]')?.focus();
    });
    entry.append(button);
    if (details.length) {
      const changes = element('ul');
      for (const detail of details) changes.append(element('li', '', detail));
      entry.append(changes);
    }
    log.append(entry);
  }
}

const ruleMessage = (rule, message) => `${rule.name} · ${rule.language} · ${message}`;

const changedMessage = count => `turned off ${count} reading${count === 1 ? '' : 's'}`;
const mismatch = (rule, words) => `${rule.name} has no compatible readings for ${pairName(words)} in that order.`;

function finishMove(messages = [], render = update, run = autoRun()) {
  if (run) messages = runAcceptedRules(messages);
  if (messages.length) recordStep(messages);
  render();
}

function refreshAfterRulesChange() {
  const hint = hints.find(hint => hint.id === activeHint?.button);
  finishMove([], hint ? () => openHint(hint) : update);
}

function toggleRule(rule, enabled) {
  rule.enabled = enabled;
  if (!sentence) return;
  for (let word = 0; word < sentence.wordCount(); ++word) {
    for (let r = 0; r < sentence.readingCount(word); ++r) sentence.enableReading(sentence.cell(word, r));
  }
  for (const move of moves) {
    if (move.id === 'choose') keepOnly(move.words[0], move.cell);
    if (move.id === 'exclude') sentence.disableReading(move.cell);
  }
  const hint = hints.find(hint => hint.id === activeHint?.button);
  finishMove([`${rule.name} turned ${enabled ? 'on' : 'off'}`], hint ? () => openHint(hint) : update);
}

function runAcceptedRules(messages) {
  const enabled = moves.filter(move => ruleFor(move.id)?.enabled);
  if (!enabled.length) {
    feedback('Auto-run needs a link with an enabled rule. Try a hint.');
    return messages;
  }
  const skipped = new Set();
  const deductions = [];
  let firstMismatch = '';
  let total = 0;
  let changed;
  do {
    changed = false;
    for (const move of enabled) {
      if (skipped.has(move)) continue;
      const rule = ruleFor(move.id);
      const count = runOnPair(rule, move.words);
      if (count === null) {
        skipped.add(move);
        const message = mismatch(rule, move.words);
        firstMismatch ||= message;
        deductions.push(ruleMessage(rule, message));
      } else if (count) {
        total += count;
        changed = true;
        deductions.push(ruleMessage(rule, changedMessage(count)));
      }
    }
  } while (changed);
  const result = total ? `Auto-run ${changedMessage(total)}.` : 'Auto-run made no changes.';
  feedback(firstMismatch ? `${result} ${firstMismatch}` : result);
  if (messages.length) return [...messages, ...deductions];
  return total ? [result, ...deductions] : [];
}

function addHintButtons() {
  for (const hint of hints) {
    const button = element('button', '', hint.label);
    button.type = 'button';
    button.dataset.hint = hint.id;
    button.setAttribute('aria-pressed', 'false');
    button.addEventListener('click', () => startHint(hint));
    $(hint === guideMe ? 'sentence-lazy' : 'sentence-individual-hints').append(button);
  }
}
$('sentence-cancel-hint').addEventListener('click', cancelHint);
$('sentence-auto').addEventListener('change', () => {
  if (autoRun()) refreshAfterRulesChange();
  else feedback('');
});
$('sentence-undo').addEventListener('click', () => goToStep(sessions.get(shown.first).step - 1));
$('sentence-redo').addEventListener('click', () => goToStep(sessions.get(shown.first).step + 1));

function enter(next) {
  if (shown?.source === next.source && shown.first === next.first) return;
  let session = sessions.get(next.first);
  if (!session) {
    const fresh = new library.Sentence();
    for (let i = 0; i < next.written.length; ++i) {
      const word = text.words[next.first + i];
      const result = fresh.addWord(word, 'folded');
      if (result !== 'ok') {
        fresh.delete();
        throw new Error(`${word}: ${result}`);
      }
    }
    session = { sentence: fresh, step: 0, history: [snapshot(fresh, [], ['Start of sentence'])] };
    sessions.set(next.first, session);
    for (let i = 0; i < next.written.length; ++i)
      wordOwners.set(next.first + i, { sentence: fresh, word: i });
  }
  sentence = session.sentence;
  moves = [...session.history[session.step].moves];
  shown = next;
  clearSelection();
  showHistory();
}

export async function show() {
  const next = sentenceAround(text.last ?? 0);
  if (!next) return;
  const opening = ++request;
  try {
    await ensureLoaded();
    if (opening !== request) return;
    enter(next);
    picked = text.last === null ? null : text.last - next.first;
    status('');
    $('sentence-controls').hidden = false;
    update();
  } catch (error) {
    if (opening !== request) return;
    $('sentence-controls').hidden = true;
    status(`Could not open Sentence. ${error.message}`);
  }
}
