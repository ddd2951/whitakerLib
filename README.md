# whitakerLib

[![CI](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml/badge.svg)](https://github.com/ddd2951/whitakerLib/actions/workflows/ci.yml)
[![PyPI](https://img.shields.io/pypi/v/whitakerlib)](https://pypi.org/project/whitakerlib/)
[![npm](https://img.shields.io/npm/v/whitakerlib)](https://www.npmjs.com/package/whitakerlib)

A Latin word lookup written in C++, built as a reimplementation of William
Whitaker's WORDS. Give it a word, and it gives back its readings, with the
dictionary word, the meaning and the grammar of the form. I don't want the
computer to translate Latin. I want it to understand its structure.

- **Fast.** All [102 books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books)
  I compared against, 4.66 million words, are looked up and every reading
  decoded in 3.65 seconds on one thread (0.50 s on 12).
- **Small.** Its dictionary is currently 3.8 MB. That will grow as more is
  added, but it's what lets it run on almost anything.
- **Fully offline.** Everything it knows is inside it. No server, no account,
  no download after the first.
- **Private.** Nothing you look up leaves your device, and I can't see what you
  read.
- **Checked.** Verified against WORDS across all 102 books, down to the grammar
  and order of its answers. WORDS' guesses at unknown words are left out. The
  library doesn't guess, and guessing is left to what's built on top, where it
  can be marked as a guess.
- **[Try it in your browser](https://ddd2951.github.io/whitakerLib/)**, in the
  [web reader](#the-web-reader).
- **[Install the Firefox extension](https://addons.mozilla.org/firefox/addon/offline-latin-dictionary/)**,
  an offline Latin dictionary.

How it's built is in [`codegen/README.md`](codegen/README.md), the technical
side. The rest of this page is about what it's useful for when reading Latin.

Jump to [Web reader](#the-web-reader) · [Build](#build) ·
[Speed & accuracy](#speed-and-accuracy) · [Limitations](#limitations) ·
[Sentence](#sentence) · [API](#api) ·
[Other projects](#other-cool-projects-in-the-whitaker-ecosystem)

I started by trying to read Latin the way Whitaker did. Now I want to find the
places where the readings can be better, [one word at a
time](#changes-to-words-words).

## The web reader

The [web reader](https://ddd2951.github.io/whitakerLib/) is for reading whole
books, not just single words. Click or tap a word to see what it means, its
dictionary form and its grammar. You can also move through the text with the
keyboard.

Paste your own Latin, or pick one of the [102
books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books)
from Perseus. Once you've opened a book, you can read it offline. The reader
remembers where you left off.

A lot of what I want when reading Latin doesn't belong in the library itself.
The library gives me the readings of a word, and does it fast enough to look up
a 30,000-word book in less than a frame, in WebAssembly on my PC. The reader
shows me which words are unknown and when readings were left out.

When I read Latin, I don't just want to know what a word could mean. I also want
to know why it can't mean something else. In Sentence, I can link words together
and have the rules remove readings that no longer fit. The choice of which words
to link is still mine.

I also use the reader when working on the library. The API window gives me the
C++, C, Python and JavaScript calls for a word. With the trace build enabled in
Settings, I can see what the library did to find its readings, or look at the
statistics for a whole book.

## Built with whitakerLib

Besides the web reader, it's in two other places.

- **Kindle and other e-readers.**
  [whitakerLib-kindle](https://github.com/ddd2951/whitakerLib-kindle) is a
  KOReader plugin. Tap a word in your book to see its readings, offline.
- **Firefox.**
  [whitakerLib-firefox](https://github.com/ddd2951/whitakerLib-firefox) is an
  extension, [on
  addons.mozilla.org](https://addons.mozilla.org/firefox/addon/offline-latin-dictionary/).
  Double-click a Latin word on a page to see its readings, offline.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/built-with-whitakerlib.gif" width="720" alt="The same word,
virumque in the Aeneid, looked up three ways: clicked in the web reader,
double-clicked in Firefox and tapped on a Kindle, each showing its readings">

## Build

To use it from Python, `pip install whitakerlib`. From JavaScript, `npm install
whitakerlib`.

If you want it in your own tool, this is all it takes.

Tested on Linux only. It needs CMake 3.21, GCC 15 or Clang 20 (for `#embed`
in C++, with its offset parameter). Callers use C++23 and `whitaker.hpp`, or C11
and `whitaker.h`.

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

Choosing between readings is left to what is on top. [Sentence](#sentence) is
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

[`codegen/README.md`](codegen/README.md) describes steps 1 to 3, and why some of
the work stays at run time. `src/whitaker.cpp` is where step 4 starts, with
WORDS' passes in WORDS' order.

## Speed and accuracy

Both were measured on 0.4.1, over the same [102 Latin books](https://github.com/ddd2951/whitakerLib/blob/main/data/booklist.md#books),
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

## Why 102 books?

First it was because I thought 100 books sounded like a lot, and then later I
added a few books as I read them.

WORDS' own test is Book IV of the *Aeneid*. Early on, whitakerLib agreed on
nearly all of that book, but when I ran it over the other books, I got somewhat
of a reality check. It only agreed on about two thirds.

Book IV has 2,726 different words. Across the 102 books there are 256,122.

I still think 102 books is too few. When I added *Homerus*, it also changed the
readings of *Homeritae*, a people in Arabia. The word appears twice in the 102
books, both times in Pliny. Without Pliny, I wouldn't have seen that change.

## Limitations

- **One word at a time.** It reads words, not sentences, and doesn't translate.
  The library gives you the possible readings of a word. If you want to rule
  some of them out based on the sentence, you can write your own rules in C++,
  C, Python or JavaScript.
- **It knows the words WORDS knows**, with the changes listed in [Changes to
  WORDS' words](#changes-to-words-words). A word it doesn't know gets no
  reading, not a guess.
- **It reads Latin as WORDS does.** I've tried to keep the way WORDS handles
  spelling, *j* and *v*, macrons and capitals. The differences are listed under
  [How a word is read](#how-a-word-is-read).

## Sentence

Sentence is something I've been experimenting with lately. It's still early, but
I've had a lot of fun building it. I wanted to see how many readings I could
rule out just by looking at how the words in a sentence relate to each other.
Take Caesar's opening line.

*Gallia est omnis divisa in partes tres*

*Gallia* could be nominative, vocative or ablative. If I link *Gallia* as the
subject of *est*, I know it has to be nominative. I don't need to keep the other
readings around, so I let the rule remove them.

Hints are me trying to do it the other way round. Given a verb, can I find the
words that could be its subject?

Then there's Guide me, which suggests the best hint to start from. Rules, hints
and Guide me are all still at a very early stage.

My long-term plan is to make something like a soft version of sudoku with it.
The goal is not to have it translate for you, but to apply the rules and do
the bookkeeping. To put it plainly, if something can be worked out from a set
rule, I don't want to do the bookkeeping. I want to make the decision.

The rules come from Johannes Sager's [*Tabulae in grammaticam Thomae
Linacri*](https://doi.org/10.3931/e-rara-2100) (Basel, 1560). It's a small
schoolbook with around thirty rules for how Latin words go together. I've only
got through a few of them so far.

You can try Sentence under Settings in the web reader. I don't plan to put the
rules or hints in the library itself. The library gives you the readings and a
way to link them. I'd like someone writing Python to be able to use a rule
written in C++, or the other way round.

Ideally, a rule should be something you can sit down and write in 20–30 lines of
code.

## Changes to WORDS' words

My plan is to slowly keep fixing issues I see in the WORDS data. There won't
be any mass or bulk fixes. First, it's not that fun, and second, it takes me a
lot of time to fix a word.

Take the first word I changed, *Homerus*, from *Homerus est dictus fons
poëtarum*. Sager uses this sentence to test one of his rules, so it's one of
the sentences in my offline regression tests. I try to use the sentences he
gives as examples.

*Homerus* wasn't recognized at all, and written in lowercase it was read as an
upper arm, which is a rather strange fountain of poets.

To fix it, I first look at what the library returns. Then I look for an entry
in the data files, or whether a reading was dropped. Here there simply was no
entry for *Homerus*. The next question is how other people's names are
handled. I took Cicero as my model:

```
Noun · 3rd declension
Cicero, Ciceronis
Cicero; (gens Tullia cognomen; M. Tullius Cicero, Roman orator and statesman);
masculine, singular: nominative, vocative
```

and matched it with the help of Lewis & Short:

```
Noun · 2nd declension
Homerus, Homeri
Homer; (Greek epic poet, author of the Iliad and the Odyssey);
masculine, singular: nominative
```

Then come the regression tests. Over all 102 books, I check which words the
change affects, which can take a while. Luckily gen prints the words that
changed and where. For *Homerus*, Pliny's *Homeritae*, unknown before in both
the library and WORDS, now read as Homer, which it isn't. They're a people in
Arabia. So they got an entry too, checked the same way, and then *Homerus*
could be the subject.

If a change introduces an incorrect reading elsewhere, the fix isn't mature
enough. A fix has to take care of the regressions it makes. So my plan is
mostly to fix the words that make my sentences fail, as I explore.

Every change is in
[WORDS_CHANGES.md](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/words-data/WORDS_CHANGES.md),
with when, why and how it was found. The WORDS data will be corrected in small
commits, so if you need the exact same output each time, pin a version.

## Why?

whitakerLib started as a training project. I wanted to see how fast I could make
a Latin word lookup and how little space it would need.

I'm no Latin expert, so a lot of my time went into trying to understand why
Whitaker did things the way he did. The further I got, the more I liked the way
he'd approached Latin.

Along the way I found and fixed 19 bugs in Ada WORDS. I sent some of them
upstream, and they've been merged. Two of them were crashes I ran into while
testing the books, on *unietvicensimae* in Tacitus and *decimestres* in
Ammianus. The others were mostly readings that WORDS lost, repeated or got
wrong.

I used [my own build with all 19
fixes](https://github.com/ddd2951/whitakers-words/tree/combined_fixes) for the
comparison. I've written up [the fixes
here](https://github.com/ddd2951/whitakerLib-supplemental/blob/main/README.md#words-as-compared-against).

What I find fun about the project now is that I can spend an evening reading a
Latin grammar book from 1560 and the next evening trying to make some of it work
in C++.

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

### How a word is read

- ASCII only, unless the call is told `Marks::folded`. Then long marks, breves,
  diaereses, accents and the ligatures æ and œ are read as plain letters first
  (*amō* as *amo*, *poëta* as *poeta*). By default a word is read as written.
- Case-insensitive, and `j` folds with `i` and `v` with `u`, except in Roman
  numerals and, as in WORDS, in the syncope pass. As in WORDS, spelling changes
  (*ymago* for *imago*) are only tried on a word that doesn't start with a
  capital.

### C, Python and JavaScript

Codegen generates all three from the C++ API, with the same calls and fields by
the same names, and gen fails if any of them is out of date with it. The web
reader's API window shows each. Python is `pip install whitakerlib`, and
JavaScript is `npm install whitakerlib`.

Unlike the C++ API, the bindings may still change before 0.5.0.

### Build options

The options are `WHITAKER_SANITIZE` (ASan and UBSan), `WHITAKER_BUILD_PYTHON` (needs
pybind11), and `WHITAKER_INSTALL` and `WHITAKER_WERROR`, which are on when
whitakerLib is the top-level project and off under `add_subdirectory()`.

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

## Are you good at Latin?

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
- [kigawas/whitakers-words](https://github.com/kigawas/whitakers-words) is the
  closest port of WORDS I've seen, running the same steps in TypeScript for Node
  and the browser. It also has English-to-Latin lookup, which whitakerLib
  doesn't, and I have no plans to add it.

## Data and licence

The data is from Colonel William Whitaker's WORDS, revision `1f2f0fb0867a`
(2026-08-26) of
[`mk270/whitakers-words`](https://github.com/mk270/whitakers-words), the files
`DICTLINE.GEN`, `INFLECTS.LAT`, `UNIQUES.LAT` and `ADDONS.LAT`, with
whitakerLib's changes to them. That version is in `words-data/` of
[whitakerLib-supplemental](https://github.com/ddd2951/whitakerLib-supplemental/tree/main/words-data),
still under Whitaker's notice. The files are not shipped here.
`data/source/MANIFEST.sha256` holds their hashes and
[`codegen/README.md`](codegen/README.md) says how to fetch them, which only
regenerating the image needs.

`data/whitaker.dat`, the image, is checked in, so a build cannot change it
silently. [`codegen/README.md`](codegen/README.md) says how it is made and
checked.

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
