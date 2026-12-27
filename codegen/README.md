# Inside whitakerLib's code generator

I think of gen and [the library](../README.md) as two different things.
Gen is my sandbox for playing around with C++26, mostly static reflection.
I'm quite happy to try something in gen just to see if I can get it to work.

With the same data and rules, the library has to give back byte-for-byte
identical readings, in the same order. If I fix a word or a rule, I have to
account for every reading that changes, including the ones I didn't mean
to touch.

Whatever I try in gen, it can't raise the [build requirements of the
library](../README.md#build). Everything gen writes has to work without
reflection.

## How it works

Gen reads WORDS' four files and works out the answer twice. It expands the
stems and endings into readings for each spelling. It also builds the tables
the library uses to look them up. Before replacing `data/whitaker.dat`, gen
looks up every spelling in the new image and compares the readings, in order,
with the expansion. Both share rules, so they can agree and still be wrong
about the Latin.

The library reads the stem from the front and the ending from the back.
Where they meet, gen has already worked out which rules apply. The image
takes 2.93 MB. Storing every finished spelling with enclitics took about
93 MB. With prefixes and suffixes too, I passed 1 GB before I was a tenth
of the way through. The library handles add-ons and syncope at lookup time.

Below, *simplicissimus*, "the simplest", looks for where he belongs. Five
passes don't know him, until the prefixes and suffixes pass finds him as the
superlative of *simplex*.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/simplicissimus.gif" width="720" alt="The lookup trace of
simplicissimus: five passes find nothing, then the prefixes and suffixes pass
finds the superlative of simplex">

## Lookup benchmarks

I timed 0.4.3 on a Ryzen 5 5600X over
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

## Building gen

The library comes with the image already built. To build gen you need a
POSIX system, CMake 3.28 or newer and GCC 16. I've only tested it on Linux.
CMake enables `-freflection`.

From the repository root, copy WORDS' four files from the
[supplemental repository](https://github.com/ddd2951/whitakerLib-supplemental)
and check them against the hashes for this version of whitakerLib.

```sh
git clone https://github.com/ddd2951/whitakerLib-supplemental ../whitakerLib-supplemental
cp ../whitakerLib-supplemental/words-data/{DICTLINE.GEN,INFLECTS.LAT,UNIQUES.LAT,ADDONS.LAT} data/source/
(cd data/source && sha256sum -c MANIFEST.sha256)
```

If a hash differs, use `git log -- words-data` in the supplemental repository
to find the revision for this version, then copy and check the files again.
Each change to WORDS is listed in `words-data/WORDS_CHANGES.md` there.

```sh
cmake -S codegen -B build-codegen -DCMAKE_CXX_COMPILER=g++-16
cmake --build build-codegen --target gen
cmake --build build-codegen --target image
```

`gen` builds the generator and checks the generated files, but never changes
them. Only `image` rebuilds the lookup image. If a check fails, the old image stays in place.

After changing the public header or the Latin declarations, regenerate the
affected files in this order. After changing WORDS' files, start with
`write_source_index`, which updates the source counts in
`include/word_source_config.hpp`.

```sh
cmake --build build-codegen --target write_source_index
cmake --build build-codegen --target write_reading_format
cmake --build build-codegen --target write_bindings
cmake --build build-codegen --target write_two_ended
cmake --build build-codegen --target write_reading_capacity
cmake --build build-codegen --target image
```

For changes to Sager's commands, use `cmake --build build-codegen --target write_sager`.
