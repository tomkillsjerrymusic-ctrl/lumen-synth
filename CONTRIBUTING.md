# Contributing

Thanks for your interest! Please read this before opening a pull request.

## Licensing of contributions

Lumen is released under the GPLv3. The project owner intends to also offer the
software under a commercial licence in the future (dual licensing).

To make that possible, **every contribution must come with a Contributor License
Agreement (CLA)** that lets the project owner license your contribution under the
GPLv3 *and* under other terms, including commercial ones. You keep the copyright
to your work.

Until a CLA process (e.g. CLA Assistant) is set up, **pull requests containing code
cannot be merged**. Bug reports, ideas and sound design feedback are very welcome.

> Note for the owner: have a lawyer review the CLA text before accepting the first
> outside contribution.

## Code style

- C++20, JUCE conventions, 4-space indents.
- No allocations, locks or file I/O on the audio thread.
- Never rename a released parameter ID (see `source/Parameters.h`).
