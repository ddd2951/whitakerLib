# Latin reader

<!-- contents -->

This is the Latin reader for whitakerLib, a reimplementation of William Whitaker's WORDS.
The biggest difference is speed: analyzing a Latin word takes a few hundred nanoseconds.
That makes it much easier to do things in a browser that used to be hard, and things that
once needed a loading bar can now be done in less than a frame.

## 1. What can I do with the reader?

You can read books and texts, rule out readings based on grammar, write in what a word means,
and compare it all against treebanks you add in the CoNLL-U format.

It's not really meant for learning Latin as a beginner. A lot of people have already made
tools for that, and much better ones than I think I could.

Expect the library to mostly get small refinements, so others can rely on it to make some awesome tools.
The reader is more for myself, and will change a bit depending on what I think works well.

I had Latin in school, but that is already a while ago, and I didn't always stay with it. So the reader
is tailored to my own needs, and tries to put everything I'd normally spread across several tabs on one
page, with a place to take notes.

The reader isn't explained in full here, and I don't plan to spend a lot of time on documentation
as it develops further, because it takes me a disproportionately long time to write. But I'll try to
update this every now and then, so that if the way I wanted to work is something you've been
looking for too, getting started isn't so bad.

| I want to… | How |
|---|---|
| Read my own text | In **Add text**, you can either paste a text and click **Open** or pick a UTF-8 `.txt` file or a saved `.book` file. |
| Search for a single word | Whitaker's WORDS can give you some very rare readings. In **Search single word**, open **Occurrences in your books** to see where the word or its other possible forms turn up. |
| Look up a word in the text | If you click a word in the book, its sentence opens with that word selected. Here you can pick its meaning or grammatical reading yourself. |
| Choose a meaning or reading | Under **Meanings** or **Readings**, you can either click × to rule out one row at a time or click the row you want to keep. |
| Write a meaning under a word | You can either pick a meaning or write your own if none of them feel quite right. It’ll show up under the word in the main text too. |
| Link two words | You can use **Cards** to link two words and draw an arc between them. The reader uses the card’s rule to exclude readings that are no longer possible. |
| Mark a clause | For now, you can only do this in **Terminal**. Type `clause` followed by the first and last words of the clause. |
| Reuse a grammar rule | Save it under **Decks → New card**. The **Cards** tab shows where you can use it. |
| Compare my reading with a treebank | Add a `.conllu` file under **Annotations** (**A**). The **Annotations** tab will then show you how the treebank analyses the word you’ve selected. |
| History | The **History** tab shows what you’ve done in the current sentence. You can click back to an earlier step, but making a new change overwrites everything after that step. |
| Save my work | The reader saves your work in your browser. To keep a backup, open **Books** and click **Download** beside the title. |
| Read offline | The first time you open the reader online, it uses a service worker to save a copy of itself in your browser. You can then use it offline. |

If you only see icons on the left, widen the strip to see the names.

### A text to try

Copy the two recipes under XVII and XVIII in Palladius, [*Opus agriculturae* II](https://la.wikisource.org/wiki/Opus_agriculturae/II),
without the headings. Paste them into **Add text** with a blank line between them and choose **Open**.
The first three sentences are about making myrtle oil, the next three about making myrtle wine.

The fourth sentence is this one.

> Item eisdem bacis uinum myrtite sic facies.
>
> *With the same berries you shall also make myrtle wine as follows.*

Click *bacis*, pick the ablative and write *berries* under the word. The reader lets you be wrong
just as easily, so it won't stop you from picking something else.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/reader-bacis.gif" width="720" alt="Choosing the ablative of bacis and writing berries under it">

## 2. How do I link two words?

In the oil recipe, open **Cards → agreement** and choose *mense* under the first *Hoc*.
The card keeps readings that agree in case, number and gender and draws an arc under the pair.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/reader-agreement.gif" width="720" alt="Playing the agreement card on Hoc and mense, which draws an arc under them">

## 3. How do I reuse a grammar rule?

A **card** is a saved grammar rule. A **deck** is a collection of cards.
You start with one deck for your own cards, **My cards**. You can add others by opening `.deck` files.

In **Decks → New card**, name the card `Ablative`. Drag `ablative` to `a`, choose **keep** and click **Save**.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/reader-make.gif" width="720" alt="Making a card named Ablative and finding it in My cards">

To make your own two-word card, put `case`, `number` and `gender` under **The same in both**
and set **Arch** to **under**. Give it a new name, such as `MyPair`, and choose **Save**.

### Play Ablative on the wine recipe

1. Click *bacis* in the sentence starting *Item eisdem*.
2. Open **Cards → Ablative**. The row for *bacis* says **Removes 2 readings**.
3. Choose *bacis* in the card. Only the ablative remains.

On a touchscreen, tap the answer once to preview it and again to play it.

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/reader-play.gif" width="720" alt="Playing the Ablative card on bacis, which leaves one reading">

## 4. How do I add a treebank?

A treebank gives the grammar of each word and shows how the words in a sentence relate to one another.
I’ve built the reader to work with Latin treebanks in **CoNLL-U** (`.conllu`), the format used
by Universal Dependencies.

**The reader doesn't come with any treebanks.** They have different licences, so you’ll need to
download the ones you want and add them yourself.

| What I want to do | How |
|---|---|
| Add annotations | Open the book, choose **A** on the left and add a `.conllu` file. |
| See which sentences are covered | In **Annotations**, each file has a track from the first sentence to the last. Filled sections show where it has annotations. |
| Check a difference | Under **Where they differ from your book**, click a number to open the sentence at that word. |
| Replace or remove a file | Add a file with the same name to replace it, or choose **Remove**. |

<img src="https://raw.githubusercontent.com/ddd2951/whitakerLib/main/docs/reader-annotations.png" width="720" alt="Three PROIEL files as tracks along the Gallic War, showing which sentences each one covers">

This is the *Gallic War* with three files.

For the recipes, add [la_proiel-ud-train.conllu](https://github.com/UniversalDependencies/UD_Latin-PROIEL/blob/master/la_proiel-ud-train.conllu)
from [UD Latin PROIEL](https://universaldependencies.org/treebanks/la_proiel/) ([CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/)).

| Sentence | What to look for |
|---|---|
| 2 | The treebank has notes for *styptici* even though the dictionary has no reading. |
| 5 | The file skips this sentence. |
| 6 | The reader picks up again here. |

With the *Gallic War* and all three UD Latin PROIEL files, 27,125 of the 27,336 words in the treebank
passages were paired with a word in the book (99.2%).

## 5. What gets saved?

I know how much it sucks to lose your work. I'll do my best to make sure updates don't break
your saved books, but as long as the site isn't so well tested yet, please make sure you
download your books regularly.

| What | Where |
|---|---|
| Books and decks | IndexedDB, `sager-books`. Use **Download** in **Books** or **Decks** to keep a copy. |
| Treebanks | IndexedDB, `sager-annotations`. Removing a book removes its treebanks. Keep your `.conllu` files separately. They aren’t in the `.book` download. |
| Reading position and colours | Local storage, `sager-reading` and `sager-day-or-night`. |
| Place in the list of differences | Local storage, `sager-annotations-scrolled`. |

On iPhone and iPad, Safari can clear your books, decks, treebanks and the offline copy of the reader after 7 days
of Safari use without using the reader. The limit doesn’t apply when you use the reader as a Home Screen app.

To work further on another device, transfer the `.book` file and open it through **Add text**.

One downside of saving the reader in your browser is that when a new version comes out,
you might have to refresh twice. The first time, the browser fetches the update in the
background. Wait a short moment, then refresh again to open the new version.

## 6. What are the limits?

A book needs at least one word to open. You can write a meaning even when a word has no readings.

| Item | Limit |
|---|---|
| File selected on the page | 32 MiB. This limit doesn’t apply to pasted text. |
| Sentence opened for analysis | 16,384 bytes and 1,024 words |
| Word for lookup | 24 bytes after removing marks such as macrons where possible. Longer words keep their place with no readings. |
| Written meaning | 256 bytes |
| Card | One or two words. A card name takes 1 to 32 letters from `A` to `Z` or `a` to `z`. |

## 7. If you have any suggestions to improve the reader, don't be shy to reach out

This reader is mostly built for myself, but if it turns out to help your workflow too, you can reach me
by [email](mailto:ddd2951.github@gmail.com) or through a [GitHub issue](https://github.com/ddd2951/whitakerLib/issues/new).
