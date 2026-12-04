# whitakerlib

Takes a Latin word and returns the readings William Whitaker's WORDS would give
it, including stems, meanings, parts of speech, inflections, add-ons and Roman
numerals. It's a small C++ library,
[whitakerLib](https://github.com/ddd2951/whitakerLib), with Python bindings.
The same generator that packs the dictionary into the library's embedded image
writes these bindings from its C++ API, so they can't drift apart. The whole
dictionary comes with the package, so nothing is fetched and nothing else needs
installing.

```sh
pip install whitakerlib
```

```python
import whitakerlib

result = whitakerlib.Result()
result.analyze('amo')  # Status.ok
for r in range(result.readingCount(0)):
    detail = result.detail(0, r)
    print(result.dictionaryForm(0, r).text, detail.meaning)
    # amo, amare, amavi, amatus  V (1st) love, like; fall in love with; …

grammar = result.detail(0, 0).form.grammar
grammar.tense, grammar.tense.label  # Tense.present, 'present'
```

The calls and fields are the C++ API's, by the same names, as in the C and
JavaScript bindings. Every grammar value a reader sees has a `.label`
(`Tense.futurePerfect.label` is `'future perfect'`).

The [web reader's](https://ddd2951.github.io/whitakerLib/) API window shows
every call and every field of a reading in Python, as well as C++, C and
JavaScript. Until 0.5.0 the bindings may still change.

The underlying C++ library takes around 0.45 µs per word for a lookup and
0.05 µs per reading for `detail()`. Through Python a lookup takes around 1 µs
per word, but `detail()` currently takes around 5 µs per reading, because of
how the bindings construct Python objects. This is a known performance defect
that I intend to fix before 0.5.0. All figures were measured on the *Aeneid* on
my machine.

## Licence

The library is under the European Union Public Licence v. 1.2. The WORDS data is
a separate work under Whitaker's notice. Both come with the package.
