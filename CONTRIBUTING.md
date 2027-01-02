# Contributing to Morphglass

[Leer en español](CONTRIBUTING.es.md)

Thank you for helping. One person maintains Morphglass and reads every issue and pull request, so this page asks for what makes them quick to review. You can write in **English or Spanish**.

Nothing here is stable until version 1.0.0: a part that you build on may still change.

## Before you start

- **A bug:** open an issue with the version, the platform and device, the steps, and a picture or a short video if it can be seen.
- **A small fix:** send the pull request directly.
- **A new component, a change to the public API, or a new dependency:** open an issue first and wait for an answer, so that nobody works on something that will not go in.

A pull request may be declined even when it is well made, if it does not fit where the project is going.

## What a change needs

- **It looks and moves as Apple's.** Say what you compared it with (the system, its version and the device) and attach both pictures, or both recordings if it moves. If Apple has nothing like it, say so.
- **It works beyond your computer.** Shared code is C++20 without anything of one system. What a platform cannot do needs a fallback. Say which platforms you ran it on; GitHub builds all six for a pull request.
- **It uses what is already there.** Look for an existing view, animation or helper before writing one.
- **It has a test** when it changes behavior. A new component also has a page in KitGallery and its line in the [Roadmap](Documentation/Roadmap.md).
- **It is about one thing.** Leave other fixes and refactors for another pull request.

Format C++ with the repository's `.clang-format`. On Linux, this builds everything and runs the tests; the [README](README.md#platform-hosts-and-kitgallery) has the packages and the other platforms:

```sh
cmake -G Ninja -S . -B .build/linux -DCMAKE_BUILD_TYPE=Release -DMORPHGLASS_BUILD_SDL=ON
cmake --build .build/linux
ctest --test-dir .build/linux --output-on-failure
```

Drawing itself belongs to the engine, [Lightmorph](https://github.com/Niiihuel/Lightmorph), which has its own repository.

## What cannot go in

- **Anything of Apple's:** SF Symbols, fonts, pictures, sounds, or code taken out of its systems. Measure what is on the screen, and write and draw your own.
- **Code that you may not share,** or whose license does not fit with [MIT](LICENSE). What you contribute is published under that license.
- **Pictures, icons, video or audio made by an AI.**

## Using AI

AI tools are welcome, and Morphglass itself is written with a lot of help from them. What matters is that a person understands the work and answers for it.

1. **A person sends it.** Agents may not open issues or pull requests, or comment, by themselves.
2. **You understand it.** Read, run and review all of it before you ask someone else to. If you cannot explain why a change works, and what else it touches, without asking the tool, it is not ready.
3. **You say so.** Name the tool in the pull request, and what it did: "Claude Code wrote the tests", for example. Completing a line or fixing a typo does not count.
4. **You write to people yourself.** Issues, descriptions and replies are in your own words. If a piece of a tool's answer helps, quote it, say where it comes from, and add what you take from it. Translating is fine: if you write neither English nor Spanish, put your original text under the translation.
5. **You claim only what you checked.** "Tested on Android" means that you ran it there. Results, numbers and pictures come from real runs.

A pull request that ignores this, or that takes longer to review than it is worth, may be closed with a link to this page. You are welcome to come back with a smaller one. Someone who keeps sending them will be blocked.

These rules are for the work that others send. The maintainer uses AI tools too, and answers for the result.

They are adapted from the policies of [Ghostty](https://github.com/ghostty-org/ghostty/blob/main/AI_POLICY.md), [LLVM](https://llvm.org/docs/AIToolPolicy.html) and [Zed](https://github.com/zed-industries/zed/blob/main/CONTRIBUTING.md#ai-policy).
