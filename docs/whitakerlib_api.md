# whitakerLib API

<!-- contents -->

## 1. Intro

whitakerLib looks up Latin words and returns their readings as typed data. The examples use one sentence from Caesar's
*Gallic War*, book 6:

> *Eadem est feminae marisque natura, eadem forma magnitudoque cornuum.*

> The male and female have the same nature, and their horns are the same shape and size.

## 2. The basics

- `analyze` looks up a word.
- `readingCount` returns the number of readings.
- `detail` returns one reading in full.

The example also uses `dictionaryForm`.

```cpp
#include <latin_generated.hpp>
#include <whitaker.hpp>

#include <print>

int main() {
  const whitaker::WordIndex word{0};
  whitaker::Result result;
  if (whitaker::analyze(result, "cornuum") != whitaker::Status::ok)
    return 1;
  for (std::size_t i = 0; i < whitaker::readingCount(result, word); ++i) {
    const auto reading = whitaker::detail(result, word, i);
    const auto grammar = reading.form.grammar;
    std::println("{}", whitaker::dictionaryForm(result, word, i).text);
    std::println("{}", reading.meaning);
    std::println("{}, {}, {}", label(grammar.caseOf), label(grammar.number), label(grammar.gender));
  }
}
```

```c
#include <whitaker.h>

#include <stdio.h>

int main(void) {
  WhitakerResult* result = whitaker_result_new();
  if (result == NULL || whitaker_analyze(result, "cornuum", 7, WHITAKER_MARKS_KEPT) != WHITAKER_STATUS_OK)
    return 1;
  for (size_t i = 0; i < whitaker_reading_count(result, 0); ++i) {
    const WhitakerReadingDetail reading = whitaker_detail(result, 0, i);
    const WhitakerAnalysis grammar = reading.form.grammar;
    printf("%s\n", whitaker_dictionary_form(result, 0, i).text);
    printf("%s\n", reading.meaning);
    printf("%s, %s, %s\n", whitaker_case_label(grammar.caseOf), whitaker_number_label(grammar.number),
           whitaker_gender_label(grammar.gender));
  }
  whitaker_result_free(result);
}
```

```python
import whitakerlib

result = whitakerlib.Result()
result.analyze('cornuum')
for i in range(result.readingCount()):
    reading = result.detail(i)
    grammar = reading.form.grammar
    print(result.dictionaryForm(i))
    print(reading.meaning)
    print(f'{grammar.caseOf.label}, {grammar.number.label}, {grammar.gender.label}')
```

```js
import loadWhitakerLib from 'whitakerlib';

const whitakerLib = await loadWhitakerLib();
const result = new whitakerLib.Result();
result.analyze('cornuum');
for (let i = 0; i < result.readingCount(); ++i) {
  const reading = result.detail(i);
  const grammar = reading.form.grammar;
  console.log(result.dictionaryForm(i));
  console.log(reading.meaning);
  console.log(`${grammar.caseOf}, ${grammar.number}, ${grammar.gender}`);
}
result.delete();
```

```text
cornus, cornus  N (4th) F
cornel-cherry-tree (Cornus mas); cornel wood; javelin (of cornel wood);
genitive, plural, feminine
cornu, cornus  N (4th) N
horn; hoof; beak/tusk/claw; bow; horn/trumpet; end, wing of army; mountain top;
genitive, plural, neuter
```

## 3. API

| Function | What it does |
|---|---|
| **Look up a word** | |
| `analyze` | Performs the lookup, replacing the contents of `Result` with the word and its readings. The return value indicates whether the operation succeeded, not whether the word was found. |
| `analyzeTrimmed` | Same as `analyze`, but stores only the rare readings that `analyze` leaves out. |
| **See what you got** | |
| `readingCount` | Returns the number of readings stored for the given word in `Result`. |
| `isTrimmed` | Returns whether rare readings were excluded during lookup. |
| **Expand it** | |
| `detail` | Returns a reading in full, with its meaning, stem and ending. |
| `dictionaryForm` | Returns the dictionary form of a reading, as WORDS would display it. |
| `pieces` | Returns the word taken apart, like *mar*, *is* and *que*. |
| **Independent of `Result`** | |
| `stems` | Returns the stems of a dictionary entry. |
| `addonSpelling` | Returns an add-on as it's written, like *que*. |
| `addonMeaning` | Returns what an add-on means. |
| `spellingRule` | Returns which letters were read as others. |
| `imageLicence` | Returns who made the dictionary, and its licence. |

| C++ |
|---|
| **Look up a word** |
| `Status analyze(Result& result, std::string_view word, Marks marks = Marks::kept)` |
| `Status analyzeTrimmed(Result& result, std::string_view word, Marks marks = Marks::kept)` |
| **See what you got** |
| `std::size_t readingCount(const Result& result, WordIndex word)` |
| `bool isTrimmed(const Result& result, WordIndex word)` |
| **Expand it** |
| `ReadingDetail detail(const Result& result, WordIndex word, std::size_t readingIndex)` |
| `DictionaryForm dictionaryForm(const Result& result, WordIndex word, std::size_t readingIndex)` |
| `WordPieces pieces(const Result& result, WordIndex word, std::size_t readingIndex)` |
| **Independent of `Result`** |
| `DictionaryWordStems stems(DictionaryWordId id)` |
| `const char* addonSpelling(std::uint16_t id)` |
| `const char* addonMeaning(std::uint16_t id)` |
| `SpellingRule spellingRule(std::uint8_t rule)` |
| `const char* imageLicence()` |

| C |
|---|
| **Look up a word** |
| `WhitakerStatus whitaker_analyze(WhitakerResult* result, const char* word, size_t wordSize, WhitakerMarks marks)` |
| `WhitakerStatus whitaker_analyze_trimmed(WhitakerResult* result, const char* word, size_t wordSize, WhitakerMarks marks)` |
| **See what you got** |
| `size_t whitaker_reading_count(const WhitakerResult* result, size_t word)` |
| `bool whitaker_is_trimmed(const WhitakerResult* result, size_t word)` |
| **Expand it** |
| `WhitakerReadingDetail whitaker_detail(const WhitakerResult* result, size_t word, size_t readingIndex)` |
| `WhitakerDictionaryForm whitaker_dictionary_form(const WhitakerResult* result, size_t word, size_t readingIndex)` |
| `WhitakerWordPieces whitaker_pieces(const WhitakerResult* result, size_t word, size_t readingIndex)` |
| **Independent of `Result`** |
| `WhitakerDictionaryWordStems whitaker_stems(uint16_t id)` |
| `const char* whitaker_addon_spelling(uint16_t id)` |
| `const char* whitaker_addon_meaning(uint16_t id)` |
| `WhitakerSpellingRule whitaker_spelling_rule(uint8_t rule)` |
| `const char* whitaker_image_licence(void)` |

| Python |
|---|
| **Look up a word** |
| `result.analyze(word: str, marks: Marks = Marks.kept) -> Status` |
| `result.analyzeTrimmed(word: str, marks: Marks = Marks.kept) -> Status` |
| **See what you got** |
| `result.readingCount() -> int` |
| `result.isTrimmed() -> bool` |
| **Expand it** |
| `result.detail(readingIndex: int) -> ReadingDetail` |
| `result.dictionaryForm(readingIndex: int) -> str` |
| `result.pieces(readingIndex: int) -> SimpleNamespace` |
| **Independent of `Result`** |
| `whitakerlib.stems(id: int) -> SimpleNamespace` |
| `whitakerlib.addonSpelling(id: int) -> str \| None` |
| `whitakerlib.addonMeaning(id: int) -> str \| None` |
| `whitakerlib.spellingRule(rule: int) -> SimpleNamespace` |
| `whitakerlib.imageLicence() -> str` |

| JavaScript |
|---|
| **Look up a word** |
| `result.analyze(word: string, marks = 'kept'): string` |
| `result.analyzeTrimmed(word: string, marks = 'kept'): string` |
| **See what you got** |
| `result.readingCount(): number` |
| `result.isTrimmed(): boolean` |
| **Expand it** |
| `result.detail(readingIndex: number): object` |
| `result.dictionaryForm(readingIndex: number): string` |
| `result.pieces(readingIndex: number): object` |
| **Independent of `Result`** |
| `whitakerLib.stems(id: number): object` |
| `whitakerLib.addonSpelling(id: number): string \| null` |
| `whitakerLib.addonMeaning(id: number): string \| null` |
| `whitakerLib.spellingRule(rule: number): object` |
| `whitakerLib.imageLicence(): string` |

| Cost | C++ | C | Python | JavaScript |
|---|---|---|---|---|
| **Look up a word** | | | | |
| `analyze` | 350 ns | 350 ns | 550 ns | 640 ns |
| `analyzeTrimmed` | 400 ns | 400 ns | 570 ns | 700 ns |
| **See what you got** | | | | |
| `readingCount` | 1 ns | 3 ns | 90 ns | 25 ns |
| `isTrimmed` | 1 ns | 2 ns | 90 ns | 35 ns |
| **Expand it** | | | | |
| `detail` | 65 ns | 70 ns | 330 ns | 1,450 ns |
| `dictionaryForm` | 230 ns | 240 ns | 410 ns | 710 ns |
| `pieces` | 15 ns | 20 ns | 1,250 ns | 1,900 ns |
| **Independent of `Result`** | | | | |
| `stems` | 135 ns | 135 ns | 1,550 ns | 2,450 ns |
| `addonSpelling` | 2 ns | 3 ns | 75 ns | 105 ns |
| `addonMeaning` | 2 ns | 3 ns | 75 ns | 270 ns |
| `spellingRule` | 10 ns | 10 ns | 600 ns | 950 ns |
| `imageLicence` | 2 ns | 3 ns | 135 ns | 400 ns |

How the costs were measured is in [section 9](#9-about-the-numbers). Calls for many words are in
[section 6](#6-bulk-processing).

### Limitations and promises

- **Unknown words** are not an error. `analyze` returns `ok`, and the word has 0 readings.
- **Long marks** are only read with `Marks::folded`, *fēminae* as *feminae* and *cæsar* as *caesar*. With the default,
  `Marks::kept`, *fēminae* has 0 readings.
- **Word length** is at most 24 letters. A longer word returns `inputTooLong` and leaves the `Result` unchanged.
- **An index past the end** returns an empty value, such as `""` or 0. It never crashes.
- **Views into a `Result`,** such as `readings` and `spelling` in C++ and C, are valid until the next `analyze`,
  `analyzeTrimmed`, `append` or `clear`.
- **Threads** can look up words at the same time, each with its own `Result`. Several threads can read the same `Result`
  while none of them changes it.
- **Exceptions** are never thrown in C++. When memory runs out, `analyze` and `append` return `outOfMemory`, and `clone`
  returns an empty `std::optional`.

## 4. What you get back from `Result`

A `Result` holds the word and all its possible readings.

| `analyze` with *cornuum* | Which word it is | Meaning |
|---|---|---|
| reading 0 | *cornus, cornus* | cherry tree |
| reading 1 | *cornu, cornus* | horn |

Readings are stored packed. C++ and C can read them directly, and every language can expand them with `detail`.

| | Packed | Expanded |
|---|---|---|
| How you get it | `readings` | `detail` |
| What's in it | The grammar and the dictionary entry | All of it, with the meaning, the stem and the ending |
| Size | 8 bytes | 256 bytes in C++ and C, about 400 in Python, about 730 in JS |
| After the next `analyze` | Gone | Yours to keep |

Reading 1 of *cornuum*, expanded:

```cpp
const whitaker::ReadingDetail reading = whitaker::detail(result, word, 1);

reading.meaning              // "horn; hoof; beak/tusk/claw; ..."
reading.form.stemSpelling    // "corn"
reading.form.ending          // "uum"
reading.form.grammar.part    // latin::Part::noun
reading.form.grammar.caseOf  // latin::Case::genitive
reading.form.grammar.number  // latin::Number::plural
reading.form.grammar.gender  // latin::Gender::neuter
```

```c
const WhitakerReadingDetail reading = whitaker_detail(result, 0, 1);

reading.meaning              // "horn; hoof; beak/tusk/claw; ..."
reading.form.stemSpelling    // "corn"
reading.form.ending          // "uum"
reading.form.grammar.part    // 1, WHITAKER_PART_NOUN
reading.form.grammar.caseOf  // 3, WHITAKER_CASE_GENITIVE
reading.form.grammar.number  // 2, WHITAKER_NUMBER_PLURAL
reading.form.grammar.gender  // 3, WHITAKER_GENDER_NEUTER
```

```python
reading = result.detail(1)

reading.meaning              # 'horn; hoof; beak/tusk/claw; ...'
reading.form.stemSpelling    # 'corn'
reading.form.ending          # 'uum'
reading.form.grammar.part    # Part.noun
reading.form.grammar.caseOf  # Case.genitive
reading.form.grammar.number  # Number.plural
reading.form.grammar.gender  # Gender.neuter
```

```js
const reading = result.detail(1);

reading.meaning              // 'horn; hoof; beak/tusk/claw; ...'
reading.form.stemSpelling    // 'corn'
reading.form.ending          // 'uum'
reading.form.grammar.part    // 'noun'
reading.form.grammar.caseOf  // 'genitive'
reading.form.grammar.number  // 'plural'
reading.form.grammar.gender  // 'neuter'
```

## 5. Rare trimmed readings

Like WORDS, `analyze` leaves out rare readings. *marisque* gives 5:

| *marisque* | Case | Number | Meaning |
|---|---|---|---|
| *mare, maris*, noun | genitive | singular | sea |
| *mas, maris*, noun | genitive | singular | male |
| *mas, maris*, noun | accusative | plural | male |
| *mas, (gen.), maris*, adjective | genitive | singular | male, masculine |
| *mas, (gen.), maris*, adjective | accusative | plural | male, masculine |

`isTrimmed` reports whether any were left out, and `analyzeTrimmed` returns them:

| Left out of *marisque* | Case | Number | Meaning |
|---|---|---|---|
| *mas, maris*, noun | nominative | plural | male |

## 6. Bulk processing

The packed readings can be checked without expanding them. This finds every word that can be genitive:

```cpp
whitaker::Result result;
for (const auto& word : words)
  if (whitaker::append(result, word) != whitaker::Status::ok)
    return 1;

const auto isGenitive = [](const auto& reading) { return is(reading, latin::Case::genitive); };
for (std::size_t i = 0; i < whitaker::wordCount(result); ++i) {
  const whitaker::WordIndex word{i};
  if (std::ranges::any_of(whitaker::readings(result, word), isGenitive))
    std::println("{}", whitaker::spelling(result, word));
}
```

```python
result = whitakerlib.Result()

def canBeGenitive(word):
    result.analyze(word)
    readings = [result.detail(i) for i in range(result.readingCount())]
    return any(reading.form.grammar.caseOf == whitakerlib.Case.genitive for reading in readings)

for word in words:
    if canBeGenitive(word):
        print(word)
```

```text
feminae
marisque
cornuum
```

| The same for the whole *Gallic War*, 51,316 words | C++ | Python |
|---|---|---|
| Look up every word and ask | 24 ms | 320 ms |
| Ask the next question | 0.6 ms | 320 ms |

Python looks up the words twice, once for each question.

| Function | What it does |
|---|---|
| **C++ and C** | |
| `append` | Same as `analyze`, but adds the word and its readings to the end of `Result` instead of replacing its contents. Use a `WordIndex` to index the individual words. |
| `wordCount` | Returns the number of words stored in `Result`, including unknown words. Valid `WordIndex` values start at zero and end just before this count. |
| `spelling` | Retrieves the spelling used for the lookup from `Result`, after any mark folding. |
| `clear` | Empties the `Result`, but keeps its memory |
| `readings(result, word)` | Returns the packed 8-byte readings of a word, allowing fast inspection of their grammar without unpacking them. |
| `imageFormat` | The version of the dictionary's format |
| `imageChecksum` | Which dictionary is built in, as a SHA-256 |
| **C++** | |
| `readings(result)` | The same as `readings(result, word)`, except this time you get all readings in `Result` in a span instead of only those of the requested word. |
| `clone` | A copy of the whole `Result` |

| C++ |
|---|
| **C++ and C** |
| `Status append(Result& result, std::string_view word, Marks marks = Marks::kept)` |
| `std::size_t wordCount(const Result& result)` |
| `std::string_view spelling(const Result& result, WordIndex word)` |
| `void clear(Result& result)` |
| `std::span<const Reading> readings(const Result& result, WordIndex word)` |
| `unsigned imageFormat()` |
| `const char* imageChecksum()` |
| **C++** |
| `std::span<const Reading> readings(const Result& result)` |
| `std::optional<Result> clone(const Result& result)` |

| C |
|---|
| `WhitakerStatus whitaker_append(WhitakerResult* result, const char* word, size_t wordSize, WhitakerMarks marks)` |
| `size_t whitaker_word_count(const WhitakerResult* result)` |
| `WhitakerText whitaker_spelling(const WhitakerResult* result, size_t word)` |
| `void whitaker_clear(WhitakerResult* result)` |
| `const WhitakerReading* whitaker_readings(const WhitakerResult* result, size_t word)` |
| `uint32_t whitaker_image_format(void)` |
| `const char* whitaker_image_checksum(void)` |

### Helpers for packed readings

| Helper | Language | What it does |
|---|---|---|
| `is(reading, value)` | C++ | Whether the reading has that value, such as `Case::genitive` or `Tense::present` |
| `caseOf`, `number`, `tense` and others | C++ | The value itself, or `any` when the word has none |
| `rows` | C++ | The whole result as one table |
| `whitaker_grammar` | C | All the grammar of a reading |

## 7. Example: a reader

Open a sentence, check its readings, and expand only the selected word.

```cpp
constexpr std::array sentence{"Eadem", "est",   "feminae",      "marisque", "natura",
                              "eadem", "forma", "magnitudoque", "cornuum"};

// Open the sentence: look up each word once, and unpack nothing.
whitaker::Result result;
for (const auto word : sentence)
  if (whitaker::append(result, word, whitaker::Marks::folded) != whitaker::Status::ok)
    return 1;

// Check all its readings for one thing.
int accusatives = 0;
for (const auto& reading : whitaker::readings(result))
  if (is(reading, latin::Case::accusative))
    ++accusatives;

// The reader opens marisque: only now ask for the rest.
const whitaker::WordIndex opened{3};
for (std::size_t i = 0; i < whitaker::readingCount(result, opened); ++i) {
  const auto form = whitaker::dictionaryForm(result, opened, i);
  std::println("{}: {}", form.text, whitaker::detail(result, opened, i).meaning);
}
```

| A sentence of the *Gallic War*, about 25 words and 100 readings | Time |
|---|---|
| Open it | 14 µs |
| Check all its readings for one thing, like which are accusative | 0.2 µs |
| Open one word, with all its readings in full | 1.4 µs |

## 8. Stability of the API

- **Versions** track what a caller can depend on. The commit that changes the version says what changed.
- **Ids** of dictionary words can change when a word is added. Store the word and look it up again.

## 9. About the numbers

All measurements were taken at version 0.4.4 on a Ryzen 5 5600X, with other processes running. The numbers are not to
be understood as benchmarks, but rather as a rough indication, *Pi mal Daumen*, of what each call costs.
