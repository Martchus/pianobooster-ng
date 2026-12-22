# PianoBooster NG

PianoBooster NG is a rewrite of PianoBooster based on MuseScore. It helps you practice piano scores with a MIDI instrument by tracking your playing, showing the expected notes, rating your accuracy, and accompanying you with the other hand.

## Features

- Open MIDI, MuseScore, and MusicXML files.
- Practice with **Play Along** or **Follow You** mode.
- Practice both hands, or only the left or right hand.
- Use page view or a centered single-line view.
- Transpose, change tempo, and seek within the score.
- Select MIDI input and output devices.
- Configure MIDI output gain for external instruments.

## Practice Behaviour

The selected practice hand is meant to be played by you. MuseScore only performs **complementary playback** for the other hand. When practicing both hands, MuseScore plays no score notes automatically, and player input is not echoed through MuseScore's synth or MIDI output.

When a MIDI output device is connected, playback is routed exclusively through MIDI and the local synth output is silenced. Output automatically returns to the local synth when switching to “No device” or when the MIDI device is disconnected. The **MIDI Gain** slider controls the velocity sent to the external MIDI instrument.

## Building

The project uses CMake and Qt 6. See `CMakeLists.txt` and `CMakePresets.json` for configuration options. Run the test suite with `ctest` after building.

## Glossary

- **Complementary playback**: Score playback for the hand you are not practicing, played by MuseScore or sent to MIDI output to accompany you.
- **Complementary hand**: The hand played by MuseScore/MIDI output when only one practice hand is selected.
- **Practice hand**: The left or right hand you are playing and the app is evaluating; its score notes are muted in MuseScore playback.
- **Play Along**: Continuous playback mode where the player follows the score without playback waiting for missed notes.
- **Follow You**: Playback mode that pauses when an expected practice note is missed and resumes when the player plays it.
- **MIDI Gain**: Multiplier for note velocities sent to an external MIDI output; does not affect local synth playback.
