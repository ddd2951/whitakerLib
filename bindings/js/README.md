# whitakerLib

Takes a Latin word and returns the readings William Whitaker's WORDS would give
it, including stems, meanings, parts of speech, inflections, add-ons and Roman
numerals. It's a small C++ library,
[whitakerLib](https://github.com/ddd2951/whitakerLib), built to WebAssembly for
Node and the browser. The same generator that packs the dictionary into the
library's embedded image writes these bindings from its C++ API, so they can't
drift apart. The whole dictionary comes with the package, so nothing is fetched
and nothing else needs installing.

```sh
npm install whitakerlib
```

```js
import loadWhitakerLib from 'whitakerlib';

const whitakerLib = await loadWhitakerLib();
const result = new whitakerLib.Result();
result.analyze('amo');  // 'ok'
for (let r = 0; r < result.readingCount(0); ++r) {
  const detail = result.detail(0, r);
  console.log(result.dictionaryForm(0, r).text, detail.meaning);
  // amo, amare, amavi, amatus  V (1st) love, like; fall in love with; …
}

const grammar = result.detail(0, 0).form.grammar;
grammar.tense;                              // 'present'
whitakerLib.label('Tense', grammar.tense);  // 'present'
result.delete();
```

The calls and fields are the C++ API's, by the same names, as in the C and
Python bindings. A struct comes back as a plain object of copies, and an enum as
its name (`'accusative'`). `whitakerLib.label('Tense', 'futurePerfect')` gives
its label (`'future perfect'`). A `Result` lives in the WebAssembly memory, so
call `delete()` when you are done with it.

The [web reader's](https://ddd2951.github.io/whitakerLib/) API window shows
every call and every field of a reading in JavaScript, as well as C++, C and
Python. Until 0.5.0 the bindings may still change.

The underlying C++ library takes around 0.45 µs per word for a lookup and
0.05 µs per reading for `detail()`. Through JavaScript a lookup takes around
1 µs per word, but `detail()` currently takes around 8 µs per reading, because
of how the bindings construct JavaScript objects. This is a known performance
defect that I intend to fix before 0.5.0. All figures were measured on the
*Aeneid* on my machine, the JavaScript ones in Node.

## Licence

The library is under the European Union Public Licence v. 1.2 (`LICENSE`). The
WORDS data is a separate work under Whitaker's notice (`LICENCE-WORDS.txt`).
Both come with the package.
