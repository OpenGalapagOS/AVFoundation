# AVFoundation

**Sound and video for GalapagOS.**

[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**English** · [한국어](docs/locales/README_ko.md)

> AVFoundation is part of GalapagOS, an independent implementation. It is not affiliated with, endorsed
> by or sponsored by Apple Inc. See [Trademarks](#trademarks).

## What it is

Playing and recording sound, and showing and making video. This repository is for the frameworks an app
calls for these, from the raw samples of a sound up to a player with one button.

[GalapagOS](https://github.com/OpenGalapagOS/GalapagOS) is where the parts are put together and the
version of each is pinned.

## Status

Nothing is written yet. It is written part by part, as apps call for it. CoreAudio and AudioToolbox come first, because AppKit uses them for its sounds.

## What it holds

| Part | What it does |
|---|---|
| CoreAudio, AudioToolbox | playing, recording and converting sound |
| CoreMedia, CoreVideo | the samples, the pictures and the clock that the others share |
| VideoToolbox | decoding and encoding video |
| AVFoundation | the player, the recorder and the camera |

## What it starts from

| Part | Source |
|---|---|
| The interfaces | written here. [WinObjC](https://github.com/microsoft/WinObjC) (MIT) has parts of most of them and is looked at first |
| The codecs | [FFmpeg](https://github.com/FFmpeg/FFmpeg), built with only its LGPL parts, as a library of its own |

## Where it ends

- **The six are in one repository** because they hand the same samples and pictures to each other.
- **The devices are the computer's.** Speakers, microphones and cameras are reached through DSX and not by a call to its operating system.
- **A picture's memory is an IOSurface**, which is in WindowServer's repository.

## Contributing

Work happens on the `develop` branch, and `main` gets it through a pull request. Open a pull request
against `develop`, with one logical change per commit and a test for every behaviour change.

## License

[Apache-2.0](LICENSE) for what is written here. FFmpeg keeps its own, the LGPL.

## Trademarks

Apple and macOS are trademarks of Apple Inc., registered in the U.S. and other countries.
They are used here only to say what AVFoundation is compatible with.
