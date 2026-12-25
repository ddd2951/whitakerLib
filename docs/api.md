# API

You give the library a word, and it gives back its readings. The project is pre-1.0, so its ABI is not frozen, and the C,
Python and JavaScript bindings may still change before 0.5.0.

Jump to [Examples](#examples) · [What every call promises](#what-every-call-promises) · [Looking up](#looking-up) ·
[What a reading holds](#what-a-reading-holds) · [Several words together](#several-words-together) ·
[How a word is read](#how-a-word-is-read)

## Examples

The same word in four languages, *virumque* from the first line of the *Aeneid*. Each prints every reading of it: its
stem and ending, its part of speech and its meaning.

### C++

[Build and install](../README.md#build) the library first.

```cpp
#include <whitaker.hpp>

#include <iostream>

int main() {
  whitaker::Result result;
  if (whitaker::analyze(result, "virumque") != whitaker::Status::ok)
    return 1;
  const whitaker::WordId word{0};
  for (std::size_t r = 0; r < whitaker::readingCount(result, word); ++r) {
    const auto detail = whitaker::detail(result, word, r);
    std::cout << detail.form.stemSpelling << '.' << detail.form.ending << "  " << detail.partName << "  "
              << detail.meaning << '\n';
  }
}
```

### C

```c
#include <whitaker.h>

#include <stdio.h>
#include <string.h>

int main(void) {
  const char* latin = "virumque";
  WhitakerResult* result = whitaker_result_new();
  if (result == NULL)
    return 1;
  if (whitaker_analyze(result, latin, strlen(latin), WHITAKER_MARKS_KEPT) == WHITAKER_STATUS_OK)
    for (size_t r = 0; r < whitaker_reading_count(result, 0); ++r) {
      const WhitakerReadingDetail detail = whitaker_detail(result, 0, r);
      printf("%s.%s  %s  %s\n", detail.form.stemSpelling, detail.form.ending, detail.partName, detail.meaning);
    }
  whitaker_result_free(result);
  return 0;
}
```

### Python

`pip install whitakerlib`

```python
import whitakerlib

result = whitakerlib.Result()
result.analyze('virumque')
for r in range(result.readingCount(0)):
    detail = result.detail(0, r)
    print(f'{detail.form.stemSpelling}.{detail.form.ending}  {detail.partName}  {detail.meaning}')
```

### JavaScript

`npm install whitakerlib`

```js
import loadWhitakerLib from 'whitakerlib';

const whitakerLib = await loadWhitakerLib();
const result = new whitakerLib.Result();
result.analyze('virumque');
for (let r = 0; r < result.readingCount(0); ++r) {
  const detail = result.detail(0, r);
  console.log(`${detail.form.stemSpelling}.${detail.form.ending}  ${detail.partName}  ${detail.meaning}`);
}
// NOTE: It lives in WebAssembly's memory, so it has to be told when you're done.
result.delete();
```

## What every call promises

- The data is plain data and the functions are free functions. `Result` is the one owner, holding the words and their
  readings, and everything else reads it.
- A word is a `WordId`, its place in the result. In C, Python and JavaScript it's just a number, from 0.
- What a call lends you, like a spelling, lives in the `Result` until its next `analyze`, `append` or `clear`.
- Past the last word or reading, a call gives something empty. It never reads out of range.
- No call throws in C++. Only `analyze`, `analyzeTrimmed`, `append` and `clone` allocate for a `Result`, and they say so
  if memory runs out.
- Calls on different `Result`s can run in parallel. Many threads can read the same one, as long as none of them changes
  it.

## Looking up

These are the names in C++. Python and JavaScript have the same ones as methods of `Result`, or of the module when they
don't take a `Result`. In C, `readingCount` is `whitaker_reading_count`, and so on.

| Call | What it does |
|---|---|
| `analyze` | looks a word up, in place of what the result had. A word it doesn't know is `ok`, with no readings |
| `append` | looks a word up, and adds it after the others |
| `analyzeTrimmed` | gives only the rarer readings that `analyze` leaves out, as WORDS does |
| `trimmed` | whether any were left out |
| `clear` | takes all words away, and keeps the memory for the next |
| `wordCount` | how many words there are |
| `spelling` | a word as you gave it |
| `readingCount` | how many readings a word has |
| `detail` | one reading, with everything in it. It's decoded only when you ask |
| `dictionaryForm` | how a dictionary writes it, like *vir, viri  N (2nd) M* |
| `rows` | everything as one table, with a row for each reading. Not in C |
| `stems` | the stems of a dictionary word |
| `addonSpelling`, `addonMeaning` | an add-on, like *-que*, and what it means |
| `spellingRule` | the change of spelling that led to a reading |
| `label` | a grammar value as text, like `nominative`. In Python it's `.label` on the value, and in C there is one for each kind, like `whitaker_case_label` |
| `readings`, `clone` | the readings still packed, and a copy of a result. Only in C++ |
| `imageFormat`, `imageChecksum` | which dictionary image the library was built with. Only in C++ |

`analyze`, `append` and `analyzeTrimmed` give a `Status`: `ok`, `invalidArgument`, `inputTooLong` for a word of more
than 24 letters, or `outOfMemory`.

## What a reading holds

`detail` gives a `ReadingDetail`:

| Field | What it is |
|---|---|
| `meaning` | the meaning, as WORDS writes it |
| `partName` | the part of speech, as WORDS writes it, like `N` |
| `form.stemSpelling`, `form.ending` | the word in two pieces |
| `form.grammar` | case, number, gender, tense and the rest, named in the reader's words, like `Case::nominative` |
| `form.inflectionAge`, `form.inflectionFrequency` | when the ending was used, and how often |
| `form.derivation`, `form.spellingRuleId` | a syncope, an adverb made from an adjective, or a change of spelling |
| `dictionaryWord`, `dictionaryWordId` | the word in the dictionary, and its number for `stems` |
| `addons`, `addonCount` | what was taken off, like *-que* |
| `route` | how the library found it |
| `stemKey` | which of the word's stems it is, from 1 to 4 |

## Several words together

`Sentence` is a `Result` where you can turn readings off and link them to each other. The library never checks whether a
link is right. That's up to what you build on top.

| Call | What it does |
|---|---|
| `addWord` | looks a word up, and adds it |
| `disableReading`, `enableReading` | turns a reading off, or on again |
| `disabled` | whether it is off |
| `cell` | a reading's place among all of them, which the other calls ask for |
| `setLink`, `removeLink` | links two readings, with a kind that you choose yourself, or takes the link away |
| `links`, `linkCount`, `link` | the links there are. `links` is not in C |

`wordCount`, `spelling`, `readingCount`, `detail`, `dictionaryForm` and `clear` work on it too. In C these calls begin
with `whitaker_sentence_`. In C++ there is also `clone`, and `result`, which gives its words as a `Result`.

## How a word is read

- ASCII only, unless the call is told `Marks::folded`. Then long marks, breves,
  diaereses, accents and the ligatures æ and œ are read as plain letters first
  (*amō* as *amo*, *poëta* as *poeta*). By default a word is read as written.
- Case-insensitive, and `j` folds with `i` and `v` with `u`, except in Roman
  numerals and, as in WORDS, in the syncope pass. As in WORDS, spelling changes
  (*ymago* for *imago*) are only tried on a word that doesn't start with a
  capital.

Every call and type is in [`include/whitaker.hpp`](../include/whitaker.hpp).
