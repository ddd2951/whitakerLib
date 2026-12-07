# whitakerlib

JavaScript (WebAssembly) bindings for [whitakerLib](https://github.com/ddd2951/whitakerLib),
a Latin dictionary library. You give it a Latin word, and it gives back its
possible readings using Whitaker's WORDS data. The whole dictionary comes with
the package, so it works offline.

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

A `Result` lives in WebAssembly memory, so call `delete()` when you're done.

More is in the [main README](https://github.com/ddd2951/whitakerLib). The
bindings may still change before 0.5.0.

The [web reader](https://ddd2951.github.io/whitakerLib/) shows the library in
action. I made it together with the library, as its debug tool, and now it's a
reader too. So it still has what you need to see how the library works.

## Licence

The library is under the European Union Public Licence v. 1.2 (`LICENSE`). The
WORDS data is a separate work under Whitaker's notice (`LICENCE-WORDS.txt`).
Both come with the package.
