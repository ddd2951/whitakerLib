# whitakerLib

Takes a Latin word and returns the readings William Whitaker's WORDS gives it,
with its stem, meaning, part of speech and inflection, add-ons and Roman
numerals included. It is the C++ library
[whitakerLib](https://github.com/ddd2951/whitakerLib) built to WebAssembly, for
Node and the browser, with the dictionary inside. Nothing is fetched.

```js
import loadWhitakerLib from 'whitakerlib';

const whitakerLib = await loadWhitakerLib();
const result = new whitakerLib.Result();
result.analyze('amo');  // 'ok'
for (let r = 0; r < result.readingCount(0); ++r) {
  const detail = result.detail(0, r);
  console.log(result.dictionaryForm(0, r).text, detail.meaning, detail.form.grammar);
}
result.delete();
```

The calls and fields are the C++ API's, by the same names, generated from its
header like the C and Python bindings. A struct comes back as a plain object of
copies, and an enum as its name (`'accusative'`); `whitakerLib.label('Tense',
'futurePerfect')` gives its label (`'future perfect'`). A `Result` lives in the
WebAssembly memory, so call `delete()` when you are done with it.

The [web reader's](https://ddd2951.github.io/whitakerLib/) api window shows
every call and every field of a reading in JavaScript, as well as C++, C and
Python. Until 0.5.0 the bindings may still change.

## Licence

The library is under the European Union Public Licence v. 1.2 (`LICENSE`). The
WORDS data is a separate work under Whitaker's notice (`LICENCE-WORDS.txt`).
