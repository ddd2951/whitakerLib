export const id = 'nominal_agreement';
export const label = 'Find what a modifier describes';
export const question = 'Which word does {} describe?';
export const anchor = 'second';
export const scope = 'phrase';
export const direction = 'both';
export const linkKind = 7;

export const hint = 'A noun and its adjective agree in gender, number and case. ' +
  'Demonstratives such as hic, ille and iste are pronouns in WORDS and need a rule of their own.';

function agreesOrUnset(first, second) {
  return first === 'any' || second === 'any' || first === second;
}

function genderAgrees(first, second) {
  if (first === 'common') return second !== 'neuter';
  if (second === 'common') return first !== 'neuter';
  return agreesOrUnset(first, second);
}

// TODO: A paired rule for a demonstrative with its noun (hic liber), so this one never overreaches to cover it.
export function rule(noun, modifier) {
  const first = noun.form.grammar;
  const second = modifier.form.grammar;
  const modifies = second.part === 'adjective' || second.part === 'participle' ||
    (second.part === 'numeral' && second.numeralSort !== 'adverbial');
  return first.part === 'noun' && modifies &&
    agreesOrUnset(first.caseOf, second.caseOf) && agreesOrUnset(first.number, second.number) &&
    genderAgrees(first.gender, second.gender);
}
