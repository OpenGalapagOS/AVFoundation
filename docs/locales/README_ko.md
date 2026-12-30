# AVFoundation

**GalapagOS의 소리와 영상입니다.**

[English](../../README.md) · **한국어**

> AVFoundation은 독립 구현인 GalapagOS의 한 부분입니다. Apple Inc.와 제휴하거나 Apple의 승인이나 후원을
> 받지 않았습니다. [상표](#상표)를 보십시오.

## 무엇인가

소리를 내고 녹음하는 일, 영상을 보이고 만드는 일입니다. 이 레포는 앱이 그때 부르는 프레임워크를, 소리의
날 자료부터 버튼 하나짜리 재생기까지 맡습니다.

[GalapagOS](https://github.com/OpenGalapagOS/GalapagOS)는 부분들을 합치고 저마다의 판을 고정하는
레포입니다.

## 상태

아직 쓴 것이 없습니다. 앱이 요구하는 것부터 하나씩 씁니다. AppKit이 소리에 쓰므로 CoreAudio와 AudioToolbox가 먼저입니다.

## 담는 것

| 부분 | 하는 일 |
|---|---|
| CoreAudio, AudioToolbox | 소리의 재생, 녹음, 변환입니다 |
| CoreMedia, CoreVideo | 나머지가 함께 쓰는 자료와 그림과 시계입니다 |
| VideoToolbox | 영상을 풀고 만듭니다 |
| AVFoundation | 재생기, 녹음기, 카메라입니다 |

## 시작하는 곳

| 부분 | 소스 |
|---|---|
| API | 여기서 새로 씁니다. [WinObjC](https://github.com/microsoft/WinObjC)(MIT)에 대부분의 일부가 있어 먼저 봅니다 |
| 코덱 | [FFmpeg](https://github.com/FFmpeg/FFmpeg)를 LGPL인 부분만으로 지어, 따로 있는 라이브러리로 둡니다 |

## 경계

- **여섯을 한 레포에 둡니다.** 같은 자료와 그림을 서로 주고받기 때문입니다.
- **장치는 컴퓨터의 것입니다.** 스피커, 마이크, 카메라에는 DSX를 거쳐 닿고, 그 운영체제를 직접 부르지 않습니다.
- **그림이 담긴 메모리는 IOSurface입니다.** WindowServer 레포에 있습니다.

## 기여

일은 `develop` 브랜치에서 하고, `main` 은 PR로 받습니다. PR은 `develop` 에 열어 주십시오. commit 하나에
변경 하나를 담고, 동작이 바뀌면 시험을 함께 넣습니다.

## 라이선스

여기서 쓴 것은 [Apache-2.0](../../LICENSE)입니다. FFmpeg는 자기 라이선스인 LGPL을 지킵니다.

## 상표

Apple과 macOS는 미국과 그 밖의 나라에 등록된 Apple Inc.의 상표입니다.
여기서는 AVFoundation이 무엇과 호환되는지 말하는 데만 씁니다.
