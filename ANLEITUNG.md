# AYZEE Tune – Anleitung

Echtzeit-Autotune für Vocals. VST3 + AU (Mac) und VST3 (Windows), dazu eine Standalone-App.

## 1. Plugin bauen lassen (einmalig, kostenlos über GitHub)

1. Melde dich auf **github.com** an (kostenloser Account reicht).
2. Oben rechts **+ → New repository** → Name z. B. `ayzee-tune` → **Create repository**.
3. Auf der neuen Seite: **uploading an existing file** klicken und **den kompletten Inhalt** des entpackten Ordners `AyzeeTune` hineinziehen (inkl. des Ordners `.github`) → **Commit changes**.
   - Tipp: Auf dem Mac sind Ordner mit Punkt versteckt. Im Finder **Cmd + Shift + .** drücken, dann siehst du `.github`.
4. Oben auf **Actions** klicken. Der Build startet von selbst (ca. 10–15 Minuten).
5. Wenn er grün ist: auf den Lauf klicken → unten bei **Artifacts** lädst du
   - `AYZEE-Tune-Mac` oder
   - `AYZEE-Tune-Windows` herunter.

## 2. Installieren

**Mac:** ZIP entpacken → Doppelklick auf `Installieren-Mac.command`
(Falls macOS meckert: Rechtsklick → Öffnen → Öffnen.)
Die Plugins landen in `~/Library/Audio/Plug-Ins/VST3` und `…/Components`.

**Windows:** ZIP entpacken → Rechtsklick auf `Installieren-Windows.bat` → **Als Administrator ausführen**.
Das Plugin landet in `C:\Program Files\Common Files\VST3`.

Danach die DAW neu starten und nach neuen Plugins scannen lassen. Das Plugin heißt **AYZEE Tune** (Hersteller: AYZEE).

## 3. Benutzen – in 10 Sekunden

1. **AYZEE Tune** als Insert auf die Vocal-Spur.
2. **Tonart** und **Skala** deines Beats wählen (z. B. A + Moll). Keine Ahnung? → **Chromatisch** lassen.
3. Preset drücken:
   - **HARD TUNE** – der harte Roboter-/T-Pain-Sound (Retune 0 ms)
   - **POP** – modern und tight, aber noch menschlich
   - **NATÜRLICH** – unauffällige Korrektur

Fertig.

## Regler

| Regler | Was er macht |
|---|---|
| **Retune Speed** | Wie schnell auf den richtigen Ton gezogen wird. **0 ms = maximaler Autotune-Effekt.** |
| **Stärke** | Wie viel korrigiert wird (100 % = voll). |
| **Humanize** | Lässt lange, gehaltene Töne natürlicher klingen. Für Hard-Tune auf 0. |
| **Formant** | Stimmfarbe: nach links dunkler/tiefer, nach rechts heller/jünger – ohne die Tonhöhe zu ändern. |
| **Transpose** | Ganze Stimme in Halbtönen hoch/runter (z. B. +12 = Oktave höher). |
| **Mix** | Mischung aus Original und korrigierter Stimme. |
| **Klaviatur** | Noten anklicken = an/aus. So baust du deine eigene Skala (springt auf „Eigene Noten“). |
| **MIDI-Steuerung** | An: Die Noten, die du auf einer MIDI-Spur/Keyboard hältst, bestimmen die Zieltöne. |

**Anzeige:** Orange = deine echte Stimme, Türkis = korrigierte Stimme. Der Balken oben zeigt, wie viele Cent du daneben liegst.

## Tipps für den T-Pain-Sound

- Retune 0 ms, Stärke 100 %, Humanize 0 %.
- Die **richtige Tonart** ist das Wichtigste – bei falscher Skala springt die Stimme auf falsche Töne.
- Sauberes, trockenes Signal rein (Hall/Delay **nach** AYZEE Tune).
- Latenz ca. 29 ms – wird von der DAW automatisch ausgeglichen. Beim Live-Einsingen ggf. „Low Latency Mode“ der DAW nutzen oder ohne Plugin monitoren.

## Lizenz-Hinweis

Gebaut mit dem JUCE-Framework (AGPLv3 / JUCE-Lizenz). Für den privaten Gebrauch problemlos – falls du es verkaufen willst, vorher die JUCE-Lizenz prüfen.
