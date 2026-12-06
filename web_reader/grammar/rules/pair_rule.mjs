function liveReadings(sentence, word, count) {
  const readings = [];
  for (let r = 0; r < count; ++r) {
    const cell = sentence.cell(word, r);
    if (!sentence.disabled(cell))
      readings.push({ cell, detail: sentence.detail(word, r), supported: false });
  }
  return readings;
}

export function applyPairRule(sentence, firstWord, secondWord, rule) {
  const firstCount = sentence.readingCount(firstWord);
  const secondCount = sentence.readingCount(secondWord);
  if (firstWord === secondWord || !firstCount || !secondCount) return false;

  const first = liveReadings(sentence, firstWord, firstCount);
  const second = liveReadings(sentence, secondWord, secondCount);
  for (const a of first) {
    for (const b of second) {
      if (rule(a.detail, b.detail)) {
        a.supported = true;
        b.supported = true;
      }
    }
  }

  let changed = false;
  for (const readings of [first, second]) {
    for (const reading of readings) {
      if (!reading.supported && sentence.disableReading(reading.cell) === 'ok')
        changed = true;
    }
  }
  return changed;
}

export function matchingPairs(sentence, firstWord, secondWord, rule, firstOnly) {
  if (firstWord === secondWord) return [];
  const first = liveReadings(sentence, firstWord, sentence.readingCount(firstWord));
  const second = liveReadings(sentence, secondWord, sentence.readingCount(secondWord));
  const pairs = [];
  for (const a of first) {
    for (const b of second) {
      if (rule(a.detail, b.detail)) {
        pairs.push([a.cell, b.cell]);
        if (firstOnly) return pairs;
      }
    }
  }
  return pairs;
}
