# PianoBooster NG
PianoBooster NG is a rewrite of
[PianoBooster](https://github.com/Martchus/PianoBooster) based on
[MuseScore](https://github.com/musescore/musescore). It helps you practice piano
scores with a MIDI instrument by tracking your playing, showing the expected
notes, rating your accuracy, and accompanying you with the other hand.

In the subsequent documentation and the program UI, the NG suffix is often
dropped. These places are nevertheless all about the rewritten version.

This rewrite of PianoBooster is still work-in-progress. Basic practice with the
features mentioned below already works. No builds are provided yet.

The built-in synth requires the sound font from MuseScore (`MS Basic.sf3`) to be
installed. This file is not included. It is located under standard locations and
next to the executable. Under GNU/Linux, the package of MuseScore should provide
it. Otherwise, you can
[download the file from GitHub](https://github.com/Martchus/MuseScore/raw/refs/heads/pianobooster/share/sound/MS%20Basic.sf3).

## Features
- Open MIDI, MuseScore, and MusicXML files.
- Select which instrument/part to practice in multi-instrument scores.
- Practice with **Listen**, **Play Along** or **Follow You** mode.
- Practice both hands, or only the left or right hand.
- Use page view or a centered single-line view.
- Transpose, change tempo, and seek within the score.
- Select MIDI input and output devices.
- Configure MIDI output gain for external instruments.
- Visual wrong note indicators (solid or dotted red lines) and audible
  Harpsichord MIDI feedback.

## Supported platforms
PianoBooster has been tested under:
- GNU/Linux in a KDE/Wayland session with Qt 6.12.1 and GCC 16.2.1

Further platforms that will be supported:
- Android 10 or later
- Windows 11

Other platforms are not supported. PianoBooster will very likely work on all
platforms [supported by Qt](https://doc.qt.io/qt-6/supported-platforms.html),
though.

## Practice Behaviour
The selected instrument and practice hand are meant to be played by you.
In multi-instrument pieces, you can select which instrument/part to play;
instruments not being played by you continue to have complementary playback via
MuseScore or MIDI-out. If a score contains multiple instances of the same
instrument (e.g. two Grand Pianos), each instance can be selected individually.

MuseScore only performs **complementary playback** for the other hand and
accompanying instruments. When practicing both hands of the selected instrument,
MuseScore plays no notes for that instrument automatically, and player input is
not echoed through MuseScore's synth or MIDI output.

When a MIDI output device is connected, playback is routed exclusively through
MIDI and the local synth output is silenced. Output automatically returns to the
local synth when switching to “No device” or when the MIDI device is
disconnected. The **MIDI Gain** slider controls the velocity sent to the
external MIDI instrument.

## Building
The project uses CMake and Qt 6. See `CMakeLists.txt` for configuration options.
Run the test suite with `ctest` after building.

For further instructions, check out build instructions of
[c++utilities](https://github.com/Martchus/cpp-utilities).

## Glossary
- **Complementary playback**: Score playback for the instrument and hand you are
  not practicing, played by MuseScore or sent to MIDI output to accompany you.
- **Complementary hand**: The hand played by MuseScore/MIDI output when only one
  practice hand is selected.
- **Practice hand**: The left or right hand you are playing and the app is
  evaluating; its score notes are muted in MuseScore playback.
- **Instrument / Part selection**: Option to choose which instrument/part in a
  multi-instrument score to practice, allowing other instruments to serve as
  accompaniment.
- **Listen**: Playback mode where all parts of the score are played continuously
  so the player can listen to the piece before practicing.
- **Play Along**: Continuous playback mode where the player follows the score
  without playback waiting for missed notes.
- **Follow You**: Playback mode that pauses when an expected practice note is
  missed and resumes when the player plays it.
- **MIDI Gain**: Multiplier for note velocities sent to an external MIDI output;
  does not affect local synth playback.
- **Wrong note indicator**: Visual horizontal line drawn on the score at the
  staff position of an incorrectly played note while its key is held down. It
  appears as a dotted red line if the played note is one semitone (half step)
  away from the target chord, or as a solid red line otherwise.
- **Harpsichord feedback**: Audible feedback sent to connected MIDI output
  hardware on a dedicated channel using a General MIDI Harpsichord sound when an
  incorrect note is played (can be toggled via the Options menu or the MIDI
  toolbar).

## Legal information
### Copyright notice and license
Copyright © 2026-2027 Marius Kittler

All code - unless stated otherwise in a comment on top of the file - is licensed
under [GPL-2-or-later](LICENSE). This does *not* apply to code contained in Git
repositories included as Git submodule (which contain their own README and
licensing information).

### Attribution for 3rd party content
* PianoBooster is using [Qt](https://www.qt.io) as UI framework.
* PianoBooster is using MuseScore and its underlying framework as backend. My
  additions to MuseScore can be found on my fork of
  [MuseScore](https://github.com/Martchus/MuseScore/tree/pianobooster) and
  [muse_framework](https://github.com/Martchus/muse_framework/tree/pianobooster).
* PianoBooster can be configured to use [RtMidi](https://github.com/thestk/rtmidi)
  for MIDI support on platforms not covered by MuseScore.
* Fallback icons used in release builds are taken from the
  [KDE/Breeze](https://invent.kde.org/frameworks/breeze-icons) project.
