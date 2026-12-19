# Inside whitakerLib's code generator: C++26 reflection for Latin morphology

Latin is such a wonderful problem to play around with. Nothing critical
depends on the library, but at the same time I can't really afford to give
wrong answers. How would somebody learning Latin even know that the reading
they were given was wrong? So there is a lot of room to play around with how
I arrive at an answer, but very little room to play around with the answer
itself.

Where the main README is written for somebody using the library, this one is
closer to a blog, about the things I have found fun in gen, mostly newer
additions and whatever I am currently playing around with.

With static reflection coming to C++26, I wanted to see how much of gen I
could get reflection to do for me. It started with something as simple as
replacing `magic_enum`, and the first public version, 0.1, was already built
this way. Since then I found some places where I think reflection earns its
added complexity, even some where it really shines, but not all of them. Some
could be solved much more simply without it, but gen should be seen as a
sandbox.

One thing I have been quite strict about is keeping reflection out of the
library itself. If somebody out there finds a use for the library, they
should not have to deal with whatever cursed ideas I have been playing
around with in gen. None of what gen writes requires reflection. Only gen
needs GCC 16 with `-freflection`, and I'm the only one who builds gen
anyway, with a slotted GCC.

## Lookup benchmarks

I started this because I wanted to tap a Latin word on my Kindle and get an
answer without waiting. I wanted a small dictionary and as little work as
possible for the Kindle once it had the word.

The library looks for the stem from the front and the ending from the back.
When they meet, the stem's class and the ending tell it which list of rules to
read. Gen worked those lists out when it built the image. The library still has
to handle syncope and add-ons. The meanings stay packed until I ask for the
details of a reading.

I timed 0.4.3 on a Ryzen 5 5600X over the same
[102 Latin books](../README.md#accuracy-and-the-102-books). That's 4,663,396
words and 17,497,160 readings. I ran each test five times and took the median.

| Work | Native, one thread | Native, 12 threads | WebAssembly in Node, one thread |
|---|---|---|---|
| Find readings with `analyze()` | 0.42 µs a word | | 0.60 µs a word |
| Find, decode and describe every reading | 4.04 s (0.87 µs a word) | 0.57 s | |

The first row times the whole `analyze()` call, including writing the
readings to the buffer. The second uses the [C++ example](../examples/cpp) to
decode each reading and describe its grammar. I start the clock after reading
and splitting the text.

I built the native code with GCC 16.2.1 in Release with POPCNT enabled. There
`libwhitaker.so` is 3,265,288 bytes. The Wasm build is Emscripten 6.0.13
Release under Node.js 24.19.0.

I pass a `Result` to `analyze()` for each word. The next word takes the
previous one's place in the buffer. If I want to keep a whole passage, I use
`append()` and the words are numbered from `WordId{0}`. Either way, I call
`detail()` when I want the form, grammar or meaning.

I also wanted to know what it costs to keep the answers. On the same books,
keeping them in one `Result` with `append()` added about 30 ns a word. Keeping
a separate `Result` per word in a pre-reserved vector added about 300 ns a word.
I took the median of three runs of each and compared them with the median for
the one-word buffer.

The web reader keeps the readings for a spelling the first time it sees it.
In Caesar's *Gallic War*, it made 10,944 lookups for 51,314 words. It decodes
the details when I open a word.

## Letting the types describe the files

Could the structs I read WORDS' files into also describe how those files are
laid out?

Whitaker's data comes in four files. DICTLINE and INFLECTS have one entry
per line, while UNIQUES and ADDONS have three lines per entry. Then there
are differences in line endings, comments and blank lines.

Turns out much of what the loader needs to know can live in the types
themselves. For UNIQUES, each member is annotated with which line it is read
from.

```cpp
struct UniquesEntry {
  [[= OnLine{0}]] std::string_view form{};
  [[= OnLine{1}]] latin::Inflection inflection{};
  [[= OnLine{1}]] latin::Entry grammar{};
  [[= OnLine{1}]] Labels labels{};
  [[= OnLine{2}]] std::string_view senses{};
};
```

And for DICTLINE, which is a fixed-width format, I can do much the same
with columns.

```cpp
struct DictlineEntry {
  [[= Column{0, 19}]] Stem stem1{};
  // ...
  [[= Column{110, 0}]] std::string_view senses{};
};
```

All four files can now go through the same loader. Even the number of
lines that make up an entry can be figured out from looking at its type.
The loader handles the line endings, skips blank lines and comments, and
checks that what is left makes up whole entries.

Of course, there are a few fun little details in WORDS' data that make
it not quite that simple. A `--` can mark the start of a comment, even
after some of the data on a line.

```text
SUFFIX anti         --  Conflicts with another -anti-
```

But it can also just be part of a meaning.

```text
-ic; -en; --ery; -al; made of; belonging to; has property of; is like;
```

So the loader only skips lines starting with `--`, and leaves the rest
to the parser, where we actually know what we are reading.

## From a line to a struct

Each line then has to become a struct. A noun ending in INFLECTS looks like
this.

```text
N     1 1 NOM S C  1 1 a         X A
```

The `N` says it is a noun, and the next five are its declension,
variant, case, number and gender. So I wanted the noun in gen to look
just like that, a plain struct with its members in the same order, and
its part of speech as an annotation on the struct.

```cpp
struct [[= Part::noun]] Noun {
  Declension declension{};
  Variant declensionVariant{};
  Case caseOf{};
  Number number{};
  Gender gender{};
};
```

There is no parser for a noun at all. The grammar an entry holds is a
`std::variant`, with one alternative for each part of speech. A
`template for` over the alternatives picks the one whose annotation matches
the `N`, and a second `template for` walks its members and reads one field
into each.

```cpp
template for (constexpr auto member : util::kMembers<T>) {
  using M = [:std::meta::type_of(member):];
  out.[:member:] = field<M>(f, i++, where);
}
```

The same few lines read the grammar in all four files, for every part
of speech. Adding a member to a struct is just one more field read, as
long as it is an enum or a number and sits where WORDS puts it.

The enums got the same treatment. They are named in the reader's words,
`nominative` and not `NOM`, and each one carries the token WORDS uses as an
annotation. Reading `NOM` and printing it back are just two loops over the
enumerators, so there are no name tables to keep in sync. WORDS' own rule
names don't need one, since their name already is the token.

```cpp
enum class Case : unsigned char {
  any LATIN_WORDS("X") = 0,
  nominative LATIN_WORDS("NOM") = 1,
  // ...
};
```

## Steps that schedule themselves

Gen is a bunch of plain functions, each declared with what it reads and what
it writes.

```cpp
[[
  = tag::Reads{^^storage::lines<word::DictlineEntry>},
  = tag::Reads{^^storage::records<word::DictlineEntry>},
  = tag::Writes{^^storage::entries<word::DictlineEntry>}
]] void parseDictlineRecords();
```

Nothing lists which steps can run together. A step waits for any earlier
step that touches the same value, as long as one of them writes it. Steps
that only read can run at the same time. For the few places where the reads
and writes are not enough, a `Gate` acts as a hard wall. The step waits for
the step it names, whatever they read and write.

All of this is worked out at compile time. The steps are found by
reflection and put in order, and the build stops if a gate names a step
that doesn't exist or the waits end up going in a circle. Which leaves
`main()` as one line.

```cpp
runner::runParallel<^^execution_steps>();
```

Some of it might look a bit cursed, annotations used as a dependency ledger
and a scheduler worked out at compile time. I would probably not have gone
for this outside of gen. But for a code gen phase for Latin, honestly it's
been pretty fun to work around.

The weak point is that the reads and writes are written by hand. The build
checks that each one names a real value, not if any are missing. It's
delicate, and right now there are for sure steps that don't declare all their
reads and writes. But for my long-term plans for the library, forcing all
dependencies to be visible is pretty healthy.

The build steps will change though. Gen is not something I am aiming to
finish, and if I find a way that is more fun, that part gets rewritten
again. In a sense, gen is my place to play around with, learn and test
things on code that still has to give the right answers.

Getting gen to find the reads and writes for me, instead of writing them all
by hand, is something I want to keep playing with. A few things I have
tried, and why they didn't work out for me:

- **Just following the includes.** Turned out 29 of 69 steps only reach
  storage through functions in other files, so the includes miss it. That
  says more about gen than about the idea. A lot of helpers still reach
  into storage themselves instead of being handed what they need, and
  cleaning that up is part of what I keep doing in gen anyway. This one
  I'm planning to revisit.
- **A read side and a write side for each storage file.** A step with
  only the read side can't call `set`, but a `const_cast` or an
  `extern` declaration still gets a write through, and reflection can't
  see either.
- **Generating the step imports from a listing of the folder.** The
  dependency scan only sees imports from a file once it exists, so on
  the first build it finds none.
- **A `#pragma message` for every access**, for the scan to pick up. It
  works, but every compile prints a note for every single access.

## Reflection that writes code without reflection

An issue I found before is that writing bindings by hand leads to a lot of
stuff to keep up to date. Every call and every field, once for C, once for
Python, once for JavaScript. So a simple question came up. Why can't I just
reflect over the API and make the bindings?

With reflection and a macro, there are a few tricks one can do here. The
public header just marks what should be bound.

```cpp
WHITAKER_TAG(bind) [[nodiscard]] inline Status analyze(Result& result, std::string_view word,
                                                       Marks marks = Marks::kept) noexcept {
  // ...
}
```

When the compiler has reflection, `WHITAKER_TAG(bind)` becomes an
annotation, and when it doesn't, it's nothing. So the same header gets read
two ways. Gen sees the annotations, finds everything marked for binding, and
writes the C header, the Python module and the JavaScript bindings as plain
text.

The generated files are checked in, and the `gen` target fails if any of
them differ from what the header would give. So I can't forget to update a
binding without the build telling me.

The same trick also writes the grammar's bit packing. Gen counts how many
bits each grammar field needs, makes sure they all fit, and writes the
packing functions in plain C++23.

```cpp
const unsigned bits = static_cast<unsigned>(std::bit_width(maximum(type_of(f), f)));
```

What it writes for a noun looks like this. The declension and its
variant share the first byte, and case, number and gender share the
second. I never had to lay out those bits by hand.

```cpp
case Part::noun:
  a.which = latin::Which{static_cast<unsigned char>((r.g[0] >> 4) & 15)};
  a.variant = latin::Variant{static_cast<unsigned char>((r.g[0] >> 0) & 15)};
  a.caseOf = latin::Case{static_cast<unsigned char>((r.g[1] >> 5) & 7)};
  a.number = latin::Number{static_cast<unsigned char>((r.g[1] >> 3) & 3)};
  a.gender = latin::Gender{static_cast<unsigned char>((r.g[1] >> 0) & 7)};
  break;
```

## The answer worked out twice

I wanted to be able to change how the library arrives at an answer without
worrying too much about whether I had changed the answer itself.

So in gen I arrive at the answer in two different ways. One, which I call
expansion, builds up the finished readings for each spelling, while the
other builds the tables the library will use to arrive at those readings
at runtime.

Once the image has been built, gen can use the library itself to look
up every spelling and compare the readings, including their order,
with what expansion came up with.

The rules from WORDS that both need are shared, so this is not two
independent implementations of WORDS. What it does give me is quite
a bit of freedom to play around with how the library stores and
retrieves its readings.

## When precomputing goes too far

How much to pack into the image and how much to leave to runtime has
been one of the most fun parts of this project.

It is quite tempting when working on gen to move just one more thing
out of runtime. But some of those things turn out to take up a rather
silly amount of space.

| Experiment | Image size |
|---|---|
| Today's lookup image | 2.93 MB |
| Every finished spelling, enclitics included | about 93 MB |
| Prefixes and suffixes added too | over 1 GB, before a tenth was done |

The last one didn't quite get to finish.

So there is also quite a bit of fun to be had in figuring out what
not to generate. Prefixes and suffixes are still dealt with at runtime.

## Building it

You need a POSIX system, CMake 3.28 or newer and GCC 16 with
`-freflection`. I have only tested it on Linux, so I would love to hear
if anyone gets it to build on macOS or a BSD. Reflection also costs a
`-Wno-shadow`, since every `template for` trips `-Wshadow`.

Gen reads WORDS' four files from `data/source/`. They are not shipped
here, only their hashes in `data/source/MANIFEST.sha256`. You can get
them from whitakerLib-supplemental, at commit `1f7bd7e`. They are WORDS'
files with whitakerLib's changes, each one listed in
`words-data/WORDS_CHANGES.md` there.

```sh
git clone https://github.com/ddd2951/whitakerLib-supplemental /tmp/whitakerLib-supplemental
git -C /tmp/whitakerLib-supplemental checkout 1f7bd7e
cp /tmp/whitakerLib-supplemental/words-data/{DICTLINE.GEN,INFLECTS.LAT,UNIQUES.LAT,ADDONS.LAT} data/source/
(cd data/source && sha256sum -c MANIFEST.sha256)
```

Then, from the repository root:

```sh
cmake -S codegen -B build-codegen
cmake --build build-codegen --target gen     # check that everything is current
cmake --build build-codegen --target image   # rebuild data/whitaker.dat
```

`gen` only builds and checks, and never writes anything. `image` runs
the generator, and the new image only replaces `data/whitaker.dat` if it
passes every check. The first failure stops it, the old image is left
alone, and the failed one stays next to it so you can look at it.

After a change to the header or the Latin declarations, regenerate what
gen writes, in this order.

```sh
cmake --build build-codegen --target write_reading_format    # include/latin_generated.hpp
cmake --build build-codegen --target write_bindings          # the C, Python and JavaScript bindings, the API view
cmake --build build-codegen --target write_two_ended         # the two-ended tables' bounds
cmake --build build-codegen --target write_reading_capacity  # the change list's bounds
cmake --build build-codegen --target image                   # data/whitaker.dat
```

To try a newer WORDS, put the new files in `data/source/`, update their
hashes and the revision in `data/source/SOURCE.txt`, and build `image`.
Gen counts the files itself.

The checks prove the image holds exactly what expansion built. They
don't prove that a change to the data is right as Latin, or that every
bit of WORDS' own front end is reproduced.
