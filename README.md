# BassMorph (VST3) – Sound rein, Bass raus

Ein Effekt-Plugin: Du legst es auf einen Mixer-Kanal (z. B. Drums, Gesang, Beatbox) und es macht daraus Bass.
Es folgt der Lautstärke deines Eingangssignals (Envelope Follower) und steuert damit einen Wavetable-Oszillator, einen Sub und ein Filter.

## Bauen (ohne Visual Studio) – GitHub Actions
1. Neues privates Repository auf github.com anlegen.
2. ALLE Dateien dieses Ordners hochladen, **auch den versteckten Ordner `.github`** (am besten per Drag & Drop in den Browser).
3. Reiter **Actions** -> der Build startet automatisch (ca. 10 Minuten).
4. Fertigen Lauf öffnen -> unten bei **Artifacts** `BassMorph-VST3-Windows` herunterladen und entpacken.
5. Den Ordner `BassMorph.vst3` nach `C:\Program Files\Common Files\VST3` kopieren.
6. FL Studio: Optionen -> Manage plugins -> **Find plugins**. Plugin auf einem Mixer-Slot laden.

## Bedienung
- **Classic**: ein großer AMOUNT-Regler, Mix, Input/Output, Preset, Note und Wavetable.
- **Advanced**:
  - ENVELOPE: ENV (folgt dem Eingang) oder LFO, Amount, Denoise (Rauschfilter), Follow-Attack/-Release.
  - WAVETABLE: 11 eingebaute Tables oder **LOAD** für eigene .wav-Wavetables (Serum/Vital-Stil, 2048 Samples/Frame). POS LOW/HIGH = Bereich, den die Lautstärke durchfährt.
  - FILTER: LP/BP/HP, 12/24 dB, Cutoff Low/High (Lautstärke öffnet den Filter), Resonanz, Drive, Mix.
  - INPUT/ OSCILLATOR: Gain, Attack/Release der Bass-Hüllkurve, Note (Standard E1), Oktave, Pitch, MIDI-Follow.
  - SUB: Sinus/Dreieck/Saw/Rechteck, Level, Drive. FX: 3-Band-EQ, Noise, Width, Reverb (ducked).
  - FINISH: Kompressor + Sättigung, Time, Mix, Output.
- 9 Presets (Classic Growl DnB, Dubstep Yoi, Neuro Formant, Reese Rumble, Digital Bite, Sub Weight, Horn Stab, Wobble Saw, Init).
- Alle Regler sind automatisierbar (FL: Rechtsklick auf Regler -> "Create automation clip", oder Plugin-Wrapper-Parameterliste).
- Tipp: Am besten klappt es mit Material mit Rhythmus (Drum-Loops, Vocals, Beatbox).
- MIDI: In FL den Kanal-MIDI-Port setzen und "MIDI" im Plugin einschalten, dann bestimmen Noten die Tonhöhe.
