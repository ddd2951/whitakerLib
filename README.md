# whitakerLib

[![CI](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml/badge.svg)](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml)
[![PyPI](https://img.shields.io/pypi/v/whitakerlib)](https://pypi.org/project/whitakerlib/)
[![npm](https://img.shields.io/npm/v/whitakerlib)](https://www.npmjs.com/package/whitakerlib)

A small C++23 library built on William Whitaker's WORDS. It takes a Latin word
and returns its readings, with stems, meanings, parts of speech and inflections,
add-ons and Roman numerals included. Includes C, Python and JavaScript bindings,
all generated from the C++ API.

- **Matched WORDS at 0.4.1, within what it implements.** I compared 4.66 million lookups
  across [102 Latin books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books) against [my patched build](https://github.com/ddd2951/whitakers-words/tree/combined_fixes)
  of William Whitaker's Ada WORDS, down to the grammar of each reading and the
  order it came back in. Every difference was either a guess I've intentionally
  left out of the core library or one of three occurrences where WORDS dropped
  its answer and whitakerLib returned readings.
  [See the comparison](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/oracle/README.md#where-it-is-now).
- **Under a microsecond per word**, on average over the same books.
- **1,205,496 spellings, 2,374,470 readings** in a 3.8 MB image embedded in
  the library, with no external data file at runtime, no database and no
  dictionary to load.
- **[Try it in your browser](https://ddd2951.github.io/whitakerLib/)**, in the
  [web reader](#built-with-whitakerlib).
- **[Install the Firefox extension](https://addons.mozilla.org/firefox/addon/offline-latin-dictionary/)**,
  an offline Latin dictionary.

I started by trying to read Latin the way Whitaker did. Now I want to find the
places where the readings can be better, [one word at a
time](#changes-to-words-words).

## Why?

whitakerLib started as my own training project. I made it public because I
couldn't find anything that worked like this, with fast lookups, no
dependencies, low memory usage and a compact API.

It isn't meant as an easy tool for translating Latin, but as the backend for
other things, such as running it on a Kindle or another low-resource device.

I'm no Latin expert. I come at this mostly from the programming side, and I
don't think I've figured out anything new. What I have found is that Whitaker
built something that really works. The more I've worked with WORDS, the more
I've come to appreciate how he approached Latin, and his data is genuinely nice
to work with.

While building whitakerLib, I found and fixed 19 bugs in Ada WORDS. I sent some
of those fixes upstream, and they've been merged. My comparison used
[my own build with all 19 fixes](https://github.com/ddd2951/whitakers-words/tree/combined_fixes). They change edge cases: readings WORDS
lost, repeated or got wrong, and two crashes, on *unietvicensimae* in Tacitus
and *decimestres* in Ammianus, that stopped it before the end of those books.
[See the fixes](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/README.md#words-as-compared-against).

Most Latin tools won't need lookups this quick and the generator could have been
written without reflection, but both were fun to build. The reasons why are
given in "Why reflection?" in `codegen/README.md`.

## Built with whitakerLib

The [web reader](https://ddd2951.github.io/whitakerLib/) has the whole library
built for the browser. It's meant for reading whole books, not just looking up
single words. You can paste your own text or fetch any of the
[102 books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books) I compared against. It works
offline and remembers your book and your place in it.

The API window shows how a word is looked up in C++, C, Python or JavaScript,
and what comes back. Turn on the trace build in Settings, and Trace follows one
word through every step of the lookup, while Statistics looks at a whole text.

Every word of a 30,000-word book can be looked up in less time than one frame.
So the reader is where I try out what to do with the rest of the time, like
Sentence.

I've also built it into:

- **Kindle and other e-readers**: [whitakerLib-kindle](https://github.com/ddd2951/whitakerLib-kindle), a KOReader plugin: tap a word in your book to see its readings, offline.
- **Firefox**: [whitakerLib-firefox](https://github.com/ddd2951/whitakerLib-firefox), an extension [on addons.mozilla.org](https://addons.mozilla.org/firefox/addon/offline-latin-dictionary/): double-click a Latin word on a page to see its readings, offline.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/built-with-whitakerlib.gif" width="720" alt="The same word,
virumque in the Aeneid, looked up three ways: clicked in the web reader,
double-clicked in Firefox and tapped on a Kindle, each showing its readings">

## Arma virumque cano

The first three words of the *Aeneid*. This is how the library reads them.

- **arma** is "arms, weapons", as nominative, vocative or accusative plural,
  or the imperative of *armo*, "arm!"
- **virumque** loses the tackon *-que*, "and", leaving *virum*, read as *vir*,
  "man, hero", alongside *virus* and the old genitive plural of
  *vis*, "strength".
- **cano** is "I sing", but also the dative or ablative of *canus*, "gray hair,
  old age", of *canum*, "wicker basket", and of the adjective *canus*,
  "white, hoary".

So as far as single words go, Virgil might be singing of arms and the man, or
telling you to arm the man for the wicker basket. Or for old age. Or for the
white one. *cano* won't say which, so the library gives you all of them.

Choosing between readings is left to what is on top. [Sentences](#sentences) is
my exploration of how that is done through exclusions.

## Inside

From WORDS' files to a reading, in five steps.

1. `codegen` reads WORDS' four files: DICTLINE, INFLECTS, UNIQUES and ADDONS.
2. It expands every stem with every ending it takes, into the readings WORDS
   would give.
3. It packs them into the image, and checks the image's lookup against the
   expansion on every spelling.
4. At run time, `analyze()` looks each word up in the image, and runs WORDS'
   passes (add-ons, syncope, respellings) for what the image alone can't answer.
5. `detail()` decodes a reading only when you ask for it.

The web reader shows step 4 at work. Turn on the trace build in Settings, and
Trace shows the lookup passes in order and what each found. Below,
*simplicissimus*, "the simplest", looks for where he belongs. Five passes don't
know him, until the prefixes and suffixes pass finds him as the superlative of
*simplex*.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/simplicissimus.gif" width="720" alt="The lookup trace of
simplicissimus: five passes find nothing, then the prefixes and suffixes pass
finds the superlative of simplex">

`codegen/README.md` describes steps 1 to 3, and why some of the work stays at
run time. `src/whitaker.cpp` is where step 4 starts, with WORDS' passes in
WORDS' order.

## API

The project is pre-1.0 and its ABI is not frozen. Until 0.5.0, existing C++
calls and fields won't be removed or changed, but new ones may be added.
`include/whitaker.hpp` is C++23, and it opens with what every call promises.

```cpp
whitaker::Result result;
if (whitaker::analyze(result, "amoque") != whitaker::Status::ok)
  return 1;
const whitaker::WordId word{0};
for (std::size_t r = 0; r < whitaker::readingCount(result, word); ++r) {
  const whitaker::ReadingDetail detail = whitaker::detail(result, word, r);
  // detail.dictionaryWord, detail.meaning, detail.form.grammar, detail.form.stemSpelling, ...
}
```

The data is plain data and the functions are free functions. `Result` is the one
owner, holding a batch's words and readings, and everything else reads it. A word
is a `WordId`, its place in the result. `detail()` decodes a reading only when
you ask, into its dictionary word, its form (stem, ending and grammar), its
meaning and add-ons. `stems()`, `dictionaryForm()` and `rows()` give the rest.
Grammar values are named in the reader's words (`Case::nominative`), and
`label()` gives one as text.

### C, Python and JavaScript

Codegen generates all three from the C++ API, with the same calls and fields by
the same names, and gen fails if any of them is out of date with it. The web
reader's API window shows each. Python is `pip install whitakerlib`, and
JavaScript is `npm install whitakerlib`.

Unlike the C++ API, the bindings may still change before 0.5.0.

## Limitations of the word lookup

- One word per call, with no tokenizing, parsing, ranking or translation.
- ASCII only. Case-insensitive, and `j` folds with `i` and `v` with `u`, except
  in Roman numerals and, as in WORDS, in the syncope pass. Long marks and
  ligatures are left to the caller.
- WORDS' word-split and bad Roman numeral guesses are not implemented.

## Speed and accuracy

Both were measured over the same [102 Latin books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books),
4,663,396 word occurrences.

**Speed.** On one thread, the C++ example (`examples/cpp`) analyzes the
4,663,396 words, then decodes and describes every one of their 17,459,618
readings, in 3.65 s, or 0.78 µs a word. On the CPU's 12 threads it takes 0.50 s.
Reading the files and splitting them into words is not timed. Finding a word's
readings alone, without decoding them, takes 424 ns a word natively and 535 ns
in WebAssembly under Node. Ryzen 5 5600X, GCC 16, a Release build.

**On a Kindle.** The library runs on a Kindle Paperwhite 3 from 2015 (Cortex-A9,
about 1 GHz), cross-compiled with Clang as a Release build targeted at its CPU
(`-O3 -mcpu=cortex-a9 -mfpu=neon`), with no other tuning. On 200,000 words
evenly spaced through the books, it looks up each word and decodes every reading
in 2.55 s on one thread, 12.7 µs a word. The lookup alone takes 9.0 µs. It
returns the same 750,124 readings as the PC. The KOReader plugin runs on it
there (see [Built with whitakerLib](#built-with-whitakerlib)).

**Accuracy.** 0.4.1 is the last version compared with the Ada WORDS program,
built using the same data. The raw comparison gives **99.58% exact agreement**
across all 4,663,396 word occurrences. The differences are 19,665 guesses that
whitakerLib leaves out of the core library and three occurrences of *pilula* and
*seconda*, where WORDS drops its answer when its parse arrays fill and
whitakerLib returns readings. The comparison and how to reproduce it are in
[whitakerLib-supplemental](https://github.com/ddd2951/whitakerLib-supplemental).

## Sentences

WORDS has been the guide for words. Every reading whitakerLib gives was checked
against it. But WORDS doesn't understand sentences. It gives every reading a
word can have. It doesn't say which ones fit the words around it. Still, a lot
of what's needed is already in its data. The readings carry information about
case, number, gender and person. Much of the work is connecting the dots.

The library was built against Whitaker. The sentence side is built against
Johannes Sager's [*Tabulae in grammaticam Thomae
Linacri*](https://doi.org/10.3931/e-rara-2100) (Basel, 1560). It's a small
schoolbook. Its tables show how Latin words go together, and what has to agree.

The Sentence asks one question. Which readings exclude each other? It doesn't
try to give you the right reading. It tells you which ones aren't right. Link
two words, and the readings that can't go together drop out. That can narrow
other words in turn. What's left is yours to read. To try it, turn on Sentence in
the web reader's Settings.

Rules are small. Each one is a single file with a single check. To add one,
write the file, add it to the enrolment header and rebuild. Sager gives around
thirty. Adding them will take a long time, a little at a time.

For now, think of the Sentence as a fun experiment. Hopefully it turns out
useful. It isn't only in the reader. It's a stateless interface in the
library, so npm and Python can get it too. Rules can be written in more than one
language and still work together.

## Changes to WORDS' words

Words are fixed one at a time, as they turn up. They're found by testing real
sentences. In Sager's *Homerus est dictus fons poëtarum*, *Homerus* wasn't
picked up as the subject. WORDS has no Homer. That's how words get found, and
that's how it will go on.

Each fix starts by asking WORDS itself. Is it WORDS' data, or the library? Then
the smallest change is made. The new library is compared with the old one over
102 books, word by word. Every word that changed is read in its place. Any
regression found there is addressed in the same fix. If it can't be, the fix
isn't ready yet. Adding Homer made Pliny's *Homeritae* read as "Homer-ness".
They're a people in Arabia, so they went in too.

There won't be any mass fixes. A word only changes when a real passage needs it.
If you find a word that reads wrong, I'm happy to hear about it.

Every change is in
[WORDS_CHANGES.md](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/words-data/WORDS_CHANGES.md),
with when, why and how it was found.

A new version can carry word fixes, and they can move a word's reading numbers.
If you need readings to remain consistent, pin a version.

## Build

Tested on Linux only. It needs CMake 3.21, GCC 15 or Clang 20 (for `#embed`
in C++, with its offset parameter). Callers use C++23 and `whitaker.hpp`, or C11
and `whitaker.h`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --install build --prefix /your/prefix
```

The options are `WHITAKER_SANITIZE` (ASan and UBSan), `WHITAKER_BUILD_PYTHON` (needs
pybind11), and `WHITAKER_INSTALL` and `WHITAKER_WERROR`, which are on when
whitakerLib is the top-level project and off under `add_subdirectory()`.

The install provides a CMake package and a relocatable `whitaker.pc`.

```cmake
find_package(Whitaker CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE Whitaker::whitaker)
```

`bindings/c`, `bindings/python` and `bindings/js` are generated from the header,
and `web_reader/` and `bindings/js` are built with Emscripten (`emcmake cmake`).
`examples/cpp` reads on several threads and compares them with one thread, and
`examples/c` prints every reading of the words given.

## Contributing

**Words.** If a reading looks wrong or a reading is missing, open an issue or
a pull request. Tell me which word it is. A link to the passage or a photo of
the page is enough.

**Code.** Anything that makes it faster or smaller is welcome, as long as I
can understand it. I'm not strict on style either. If you know a cool trick,
show me. How you got there doesn't matter, AI included, as long as you
understand the change you're sending.

## Data and licence

The data is from Colonel William Whitaker's WORDS, revision `1f2f0fb0867a`
(2026-08-26) of
[`mk270/whitakers-words`](https://github.com/mk270/whitakers-words), the files
`DICTLINE.GEN`, `INFLECTS.LAT`, `UNIQUES.LAT` and `ADDONS.LAT`, with
whitakerLib's changes to them. That version is in `words-data/` of
[whitakerLib-supplemental](https://github.com/ddd2951/whitakerLib-supplemental/tree/main/words-data),
still under Whitaker's notice. The files are not shipped here.
`data/source/MANIFEST.sha256` holds their hashes and `codegen/README.md` says
how to fetch them, which only regenerating the image needs.

`data/whitaker.dat`, the image, is checked in, so a build cannot change it
silently. `codegen/README.md` says how it is made and checked.

The library is under the European Union Public Licence v. 1.2 (`LICENSE`).
The WORDS data is a separate work under Whitaker's notice
(`data/source/LICENCE.txt`).

A big thanks to William Whitaker for making his program available. Not all of
it has aged like fine wine, but I think the systems underneath it make sense
for Latin.

And an equally big thanks to [mk270](https://github.com/mk270) for keeping it
well maintained, and for making sure a program of that age still moves forward.
Writing a program is one thing. Understanding someone else's well enough to
carry it forward, with respect for what they built, is another, and it doesn't
get the credit it deserves.
