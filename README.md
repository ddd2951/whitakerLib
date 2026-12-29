# whitakerLib

[![CI](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml/badge.svg)](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml)
[![PyPI](https://img.shields.io/pypi/v/whitakerlib)](https://pypi.org/project/whitakerlib/)
[![npm](https://img.shields.io/npm/v/whitakerlib)](https://www.npmjs.com/package/whitakerlib)

whitakerLib is a Latin word lookup written in C++. It started as a training
project. I reimplemented William Whitaker's WORDS to see how fast I could
make it and how little space it would need.

- **Readings.** Give it a word, and it gives back its possible readings, each
  with the dictionary word, the meaning and the grammar of the form.
- **Speed.** On my desktop, looking up words and decoding every reading took
  under a microsecond per word on one thread in the 102-book test.
- **Small.** The library file (`libwhitaker.so`) is about 3.3 MB.
- **Offline and private.** The dictionary is built in. Nothing you look up
  leaves your device, and I can't see what you read.
- **Checked.** I compared the readings with WORDS across 102 books, down to
  the grammar and order of the answers. If the library doesn't know a word,
  it doesn't guess.

The documentation is currently incomplete, but links will be added below as the
pages are done.

| Read Latin | Use the library | About the project |
|---|---|---|
| **[Try the web reader](https://ddd2951.github.io/whitakerLib/)** | [Build and install](#build) | [Accuracy and the 102 books](#accuracy-and-the-102-books) |
| Solving a sentence | [API and examples](https://ddd2951.github.io/whitakerLib/documentation/whitakerlib_api/) | [Contributing](#contributing) |
| [Kindle and Firefox](#kindle-and-firefox) | [Benchmarks](https://ddd2951.github.io/whitakerLib/documentation/codegen/#lookup-benchmarks) | [Other projects](#other-cool-projects-in-the-whitaker-ecosystem) |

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

So is Virgil singing of arms and the man, or telling you to arm the man
for the wicker basket?

## The web reader

You can [try it here](https://ddd2951.github.io/whitakerLib/). It opens on Caesar's
*Gallic War*.

There isn't any documentation yet, but here are a few examples of what you
can do with it.

### Playing a card

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/playing-a-card.gif" width="720" alt="Playing the subject and agreement cards on Seneca">

### Making a card

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/making-a-card.gif" width="720" alt="Making an accusativeSubject card and playing it on Cicero">

### The Terminal

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/underneath-the-cards.gif" width="720" alt="Restricting lapidea to the nominative in the Terminal">

## Kindle and Firefox

- **Kindle and other e-readers.**
  [whitakerLib-kindle](https://github.com/ddd2951/whitakerLib-kindle) is a
  KOReader plugin. Tap a word in your book to see its readings, offline.
- **Firefox.** [Install the extension](https://addons.mozilla.org/firefox/addon/offline-latin-dictionary/)
  and double-click a Latin word on a page to see its readings.
  [Source on GitHub](https://github.com/ddd2951/whitakerLib-firefox).

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/built-with-whitakerlib.gif" width="720" alt="The same word,
virumque in the Aeneid, looked up three ways: clicked in the web reader,
double-clicked in Firefox and tapped on a Kindle, each showing its readings">

## Build

To use it from Python, `pip install whitakerlib`. From JavaScript, `npm install
whitakerlib`.

[`examples/`](examples) has a small program in C++ and one in C.

To build the library you need CMake 3.21 or newer and GCC 15 or Clang 20
for `#embed` with its offset parameter. Callers use C++23 and `whitaker.hpp`,
or C11 and `whitaker.h`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --install build --prefix /your/prefix
```

The install provides a CMake package and a relocatable `whitaker.pc`.

```cmake
find_package(Whitaker CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE Whitaker::whitaker)
```

The lookup image is checked in. How it's made and checked is in
[the code generator documentation](https://ddd2951.github.io/whitakerLib/documentation/codegen/).

## Accuracy and the 102 books

Why 102 books? First it was because I thought 100 books sounded like a lot, and
then later I added a few books as I read them.

I compared whitakerLib 0.4.1 with [my build of Ada WORDS](https://github.com/ddd2951/whitakers-words/tree/combined_fixes)
using the same data. The readings agreed exactly for 99.58% of 4,663,396
word occurrences in [102 Latin books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books).
All but three differences were guesses at unknown words, which whitakerLib
leaves out. You can [reproduce the comparison](https://github.com/ddd2951/whitakerLib-supplemental)
and [follow the changes to the data](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/words-data/WORDS_CHANGES.md).

## Contributing

**Words.** If a reading looks wrong or a reading is missing, open an issue or
a pull request. Tell me which word it is. A link to the passage or a photo of
the page is enough.

**Code.** Anything that makes it faster or smaller is welcome, as long as I
can understand it. I'm not strict on style either. If you know a cool trick,
show me. How you got there doesn't matter, AI included, as long as you
understand the change you're sending.

I'm actively looking for somebody really into Latin to work on this together. If
it sounds like something for you, you can reach me at the email on my [GitHub
profile](https://github.com/ddd2951).

## Other cool projects in the Whitaker ecosystem

At version 0.4.1, I reached my compatibility goal with WORDS and got it running
on my Kindle, but I didn't feel done with the project. There is still a lot I
want to try.

While working on whitakerLib, I've come across a few other projects in the
Whitaker ecosystem that I think are worth mentioning.

- [Salihbasic/whitaker-words-jsonisator](https://github.com/Salihbasic/whitaker-words-jsonisator)
  turns WORDS' dictionary and inflections into JSON, with every field
  documented. When I first experimented with this, I used it.
- [spr93/whitakers_latin_words](https://github.com/spr93/whitakers_latin_words)
  keeps WORDS in Ada. Its author ported WORDS to OS/2 in the 90s and has kept
  their own version since.
- [kigawas/whitakers-words](https://github.com/kigawas/whitakers-words) ports
  WORDS to TypeScript, following the same steps, for Node and the browser. It
  also has English-to-Latin lookup, which whitakerLib doesn't, and I have no
  plans to add it.

## Data and licence

The data comes from Colonel William Whitaker's WORDS,
[revision `1f2f0fb0867a`](https://github.com/mk270/whitakers-words/tree/1f2f0fb0867a),
with [whitakerLib's changes](https://github.com/ddd2951/whitakerLib-supplemental/tree/main/words-data).
The hashes of the files used to build the image are in
[`data/source/MANIFEST.sha256`](data/source/MANIFEST.sha256).

The library is under the European Union Public Licence v. 1.2 (`LICENSE`).
The WORDS data is a separate work under Whitaker's notice
(`data/source/LICENCE.txt`).

The *Gallic War* on the site comes from the
[Perseus Digital Library](https://github.com/PerseusDL/canonical-latinLit),
under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). I split
it into sentences.

A big thanks to William Whitaker for making his program available. Not all of
it has aged like fine wine, but I think the systems underneath it make sense
for Latin.

And an equally big thanks to [mk270](https://github.com/mk270) for keeping it
well maintained, and for making sure a program of that age still moves forward.
Writing a program is one thing. Understanding someone else's well enough to
carry it forward, with respect for what they built, is another, and it doesn't
get the credit it deserves.
