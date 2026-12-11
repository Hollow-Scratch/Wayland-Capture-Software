# AI Policy

## Rationale

AI is a useful tool for programming. It can help with debugging, research, understanding unfamiliar code, prototyping, and writing implementations. There is nothing wrong with using it.

The problem starts when people submit code they don't understand.

Just because something compiles and passes a few tests doesn't mean it's correct. This is especially important in systems programming, where mistakes in memory management, synchronization, and resource handling can be difficult to find.

Using AI to generate tests does not remove the responsibility of verifying the implementation yourself. You should understand what is being tested, what isn't, and why.

We care about the quality of a contribution, not how much of it was written by AI.

## Rules

The following rules apply to all contributions made to Wayland Capture Software (WCS).

- You must fully understand the code and documentation you submit.
- Test your changes yourself. Do not rely entirely on AI-generated tests.
- Consider edge cases, error handling, and resource ownership.
- Do not submit generated code without reviewing it.
- Keep implementations simple. Avoid unnecessary abstractions and dependencies.
- Commit messages must accurately describe the changes.
- Documentation should be written for humans, not to fill pages.
- Issues and pull requests must reflect your own understanding of the problem.
- Do not act as a proxy for AI during code reviews or technical discussions. If you suggest a change, you should be able to explain and defend it yourself. See [Don't be a meat proxy](https://gruhn.me/blog/2026-08-03/).
- Do not make performance claims without actual measurements.
- Respect copyright and third-party licenses.

Contributions that repeatedly fail to meet these standards may be rejected, and contributors may lose the privilege of contributing to the project.

You are encouraged to use AI for research, debugging, implementation, and reviewing your own work before submitting it.

Ultimately, you are responsible for everything you submit, regardless of how it was written.

**AI assistance is welcome. Careless contributions are not.**
