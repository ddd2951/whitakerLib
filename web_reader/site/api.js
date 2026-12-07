// INFO: The api window: one word through the library's API, as a programmer would call it in C++, C, Python or
//  JavaScript, with what each call returns (library.api, ../page.cpp). Which functions show and in which binding are
//  picked here and kept in this browser. The word is the one last opened in the text, or one typed in the box.
import { $, element } from './dom.js';

const BINDINGS = ['C++', 'C', 'Python', 'JavaScript'];
// NOTE: The lines before the calls, as the README's examples write them. A word with marks is read folded, as the
//  page reads it; C always says which, and takes the word's size in UTF-8 bytes.
const marked = w => /[^\x00-\x7F]/.test(w);
const SETUP = [
  (w, status) => [`whitaker::Result result;`,
    `whitaker::analyze(result, "${w}"${marked(w) ? ', whitaker::Marks::folded' : ''});  // whitaker::Status::${status}`,
    'const whitaker::WordId word{0};'],
  (w, status) => ['WhitakerResult* result = whitaker_result_new();',
    `whitaker_analyze(result, "${w}", ${new TextEncoder().encode(w).length}, WHITAKER_MARKS_${marked(w) ? 'FOLDED' : 'KEPT'
      });  // WHITAKER_STATUS_${status.replace(/[A-Z]/g, c => `_${c}`).toUpperCase()}`, 'const size_t word = 0;'],
  (w, status) => ['result = whitakerlib.Result()',
    `result.analyze('${w}'${marked(w) ? ', whitakerlib.Marks.folded' : ''})  # Status.${status}`, 'word = 0'],
  (w, status) => ['const result = new whitakerLib.Result();',
    `result.analyze('${w}'${marked(w) ? ", 'folded'" : ''});  // '${status}'`, 'const word = 0;'],
];
const FUNCTIONS = ['spelling', 'trimmed', 'readingCount', 'detail', 'stems', 'addonSpelling', 'addonMeaning'];

let library = null;
let picked = { binding: 0, functions: ['readingCount', 'detail'] };
try {
  picked = { ...picked, ...JSON.parse(localStorage.getItem('api')) };
} catch {
  // NOTE: No storage: the defaults
}

function keep() {
  try {
    localStorage.setItem('api', JSON.stringify(picked));
  } catch {
    // NOTE: Not kept: it holds until the page is closed
  }
}

function choices() {
  const out = $('api-choices');
  out.replaceChildren();
  const line = element('p');
  BINDINGS.forEach((name, b) => {
    const button = element('button', b === picked.binding ? 'on' : '', name);
    button.type = 'button';
    button.addEventListener('click', () => { picked.binding = b; keep(); choices(); show(); });
    line.append(button, ' ');
  });
  out.append(line);
  const functions = element('p');
  for (const f of FUNCTIONS) {
    const label = element('label');
    const box = element('input');
    box.type = 'checkbox';
    box.checked = picked.functions.includes(f);
    box.addEventListener('change', () => {
      picked.functions = FUNCTIONS.filter(g => (g === f ? box.checked : picked.functions.includes(g)));
      keep();
      show();
    });
    label.append(box, ` ${f} `);
    functions.append(label, ' ');
  }
  out.append(functions);
}

export function init(lib) {
  library = lib;
  choices();
  $('api-word').addEventListener('change', show);
}

export function setWord(written) {
  $('api-word').value = written;
}

export function show() {
  const view = $('api-view');
  const word = $('api-word').value.trim();
  if (!library) return;
  if (!word) {
    view.textContent = 'Open a word in the text or type one, then its calls show here.';
    return;
  }
  const { status, calls } = library.api(word, picked.binding);
  const comment = picked.binding === 2 ? '  # ' : '  // ';
  view.replaceChildren(element('pre', 'call-line', SETUP[picked.binding](word, status).join('\n')));
  let first = true;
  for (const c of calls.filter(c => picked.functions.includes(c.function))) {
    const block = element('details', 'api-call');
    block.open = c.function !== 'detail' || first;
    first &&= c.function !== 'detail';
    block.append(element('summary', 'call-line', c.call + (c.note ? comment + c.note : '')));
    const table = element('table', 'rows');
    for (const [field, value] of c.rows) {
      const row = element('tr');
      // NOTE: A call that returns one value (no field) gets one cell, "→ value", so it stays on one line.
      if (field) row.append(element('td', 'path', field), element('td', 'value', value));
      else row.append(element('td', 'value', `→ ${value}`));
      table.append(row);
    }
    block.append(table);
    view.append(block);
  }
}
