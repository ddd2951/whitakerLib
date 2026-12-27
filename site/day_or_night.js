// INFO: Runs before the page is seen, so it never flashes in the other colours. The system says which, until the reader
//  has chosen, and the documentation follows.
const CHOSEN = 'sager-day-or-night';
const dayColours = document.querySelector('link[href$="day.css"]');
const systemIsDay = matchMedia('(prefers-color-scheme: light)');
let chosen;

function isDay() { return chosen ? chosen === 'day' : systemIsDay.matches; }

function showColours() {
  dayColours.media = isDay() ? 'all' : 'not all';
  dispatchEvent(new Event('dayornight'));
}

function readChosen() {
  try { chosen = localStorage.getItem(CHOSEN); } catch { /* INFO: This browser keeps nothing. */ }
  showColours();
}

function chooseDay(isDay) {
  chosen = isDay ? 'day' : 'night';
  try { localStorage.setItem(CHOSEN, chosen); } catch { /* INFO: It is still chosen until the page is left. */ }
  showColours();
}

readChosen();
systemIsDay.addEventListener('change', showColours);
addEventListener('storage', readChosen);
