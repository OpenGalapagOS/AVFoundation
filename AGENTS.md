# AGENTS.md

Guidance for working in this repository.

## Rules

The rules are those of GalapagOS and of DSX. Read both first, all of them:

- [`AGENTS.md` on the `develop` branch of `OpenGalapagOS/GalapagOS`](https://github.com/OpenGalapagOS/GalapagOS/blob/develop/AGENTS.md)
- [`AGENTS.md` on the `develop` branch of `thisisthepy/desktop-subsystem-for-everything`](https://github.com/thisisthepy/desktop-subsystem-for-everything/blob/develop/AGENTS.md)

The requirements (`O-FR-*`, `O-NFR-*`), the decisions, the plan and its stages (`G*`) are in GalapagOS's
documents. This file has only what is different here.

## Branches

`main` and `develop`, and no others that stay. Work happens on `develop`, and `main` gets it through a
pull request.

## What to know before a change

- Stage G10, and G7 for the sounds AppKit plays. O-FR-16 is the requirement.
- **FFmpeg is built without its GPL and non-free parts**, is linked as a library that can be replaced, and
  its version is pinned in GalapagOS.
- **No call to a sound or camera interface of an operating system outside the guest.**
- **Versions are pinned in GalapagOS** (`systems/versions.toml`), those of the sources and that of this
  repository. Nothing is pinned here.
- **Fetched sources and build outputs stay out of git**, in `.scratch/` and `build/`.
- **What belongs here and what does not** is in the README, under "Where it ends". A change that moves
  that line is made in GalapagOS's documents first.
