# Arpeggiator – MIDI-Arpeggio mit Schritt-Editor

Aktuell: **1.2** · [Änderungen und Hinweise](docs/releases/1.2.md)

<img src="Assets/logo.png" alt="Stromschlag Audio" height="64">

VST3-Instrument für Windows, das gehaltene Tasten als Folge einzelner Noten im Takt des Projekts spielt. Es
erzeugt selbst keinen Klang, sondern MIDI: Das Arpeggio geht an eine andere Instrumentenspur und wird dort von
einem beliebigen Klangerzeuger gespielt. Jeder der bis zu 32 Schritte hat eine eigene Tonhöhe und eine eigene
Velocity.

**⬇ Download (Windows · VST3):** https://github.com/StromschlagProductions/Arpeggiator-vst/releases/latest

## Warum es dieses Plugin gibt

Viele Klangerzeuger haben keinen eigenen Arpeggiator, und nicht jede DAW bringt einen mit, der sich so genau
einstellen lässt. Dieses Plugin legt einen vollwertigen Arpeggiator vor jeden beliebigen Synthesizer, ohne dass
dieser etwas davon wissen muss.

## Oberfläche

![Arpeggiator – dunkle Oberfläche](docs/oberflaeche-dunkel.png)

Die Oberfläche gibt es in Dunkel und Hell und lässt sich in der Größe ziehen (50 bis 300 %). Die gewählte
Größe und das Aussehen werden mit dem Projekt gespeichert. Über das „?“ öffnet sich eine Hilfe im Fenster.

![Arpeggiator – helle Oberfläche](docs/oberflaeche-hell.png)

## Bedienelemente

Alle Einstellungen außer dem Schrittmuster sind automatisierbar.

| Element | Wirkung |
|---|---|
| **Raster** | Länge eines Schritts: 1/1, 1/2, 1/4, 1/8, 1/16, 1/32, jeweils auch punktiert (.) und als Triole (T), soweit sinnvoll |
| **Tempo** | Normal, Doppelt (doppelt so schnell) oder Halb (halb so schnell) |
| **Richtung** | Auf, Ab, Auf/Ab, Ab/Auf, Zufall, Reihenfolge (so, wie die Tasten gedrückt wurden) |
| **Oktaven** | 1 bis 4: das Muster wird um bis zu drei Oktaven nach oben erweitert |
| **Gate** | Notenlänge im Verhältnis zum Schritt, 5 bis 100 % |
| **Swing** | Verzögert jeden zweiten Schritt, 0 bis 100 % |
| **Schritte** | Wie viele der 32 Schritte das Muster durchläuft (1 bis 32, Voreinstellung 16; z. B. 20 für 5/4 oder 24 für 6/4 bei Sechzehnteln) |

### Schritt-Editor

Unter den Reglern stehen die Schritte nebeneinander. Standardmäßig sind 16 sichtbar, mit dem Schalter „Ansicht: 16 Schritte“ unter dem Editor zeigt das Plugin alle 32 an (die Schrittzahl selbst stellt der Regler SCHRITTE ein):

- **Velocity** (obere Reihe): Anschlagstärke 1 bis 127 pro Schritt.
- **Tonhöhe** (untere Reihe): Versatz in Halbtönen von −24 bis +24 zur gespielten Note. Damit bleibt das Muster
  auch dann musikalisch, wenn man andere Akkorde oder Töne spielt.
- **Nummer:** Ein Klick schaltet den Schritt auf Pause oder wieder ein.
- Ziehen mit der Maus setzt den Wert, auch quer über mehrere Schritte. Doppelklick auf die Zahl öffnet die direkte Eingabe (Enter übernimmt, Escape verwirft), Doppelklick auf die Leiste setzt den Schritt zurück,
  „Muster zurücksetzen“ alle.
- Der gerade gespielte Schritt ist umrahmt. Schritte jenseits der eingestellten Anzahl sind abgedunkelt, behalten
  aber ihre Werte.

Das Schrittmuster wird im Projekt gespeichert.

## Einrichtung in der DAW

Der Arpeggiator wird als **Instrument** geladen. Seine MIDI-Ausgabe muss in der DAW auf die Spur mit dem
eigentlichen Klangerzeuger geleitet werden. Wie das heißt, unterscheidet sich je nach Programm:

1. Den Arpeggiator auf einer Instrumentenspur laden und die Tasten dort spielen oder aufnehmen.
2. Eine zweite Spur mit dem Klangerzeuger anlegen.
3. Als MIDI-Eingang dieser zweiten Spur den MIDI-Ausgang des Arpeggiators wählen.

Gedacht ist das für Cubase und Studio One. Die Bauart entspricht dem Stromscore-Instrument, das ebenfalls MIDI
ausgibt. Eine Abnahme in der jeweiligen DAW steht noch aus; Rückmeldungen dazu sind willkommen.

## Verhalten

- **Takt:** Die Schritte hängen an der Projektposition. Nach Sprüngen und in Schleifen stimmt das Raster sofort
  wieder; klingende Noten werden dabei sauber beendet.
- **Ohne laufenden Transport** spielt der Arpeggiator im Tempo des Hosts weiter, damit man die Einstellungen
  hören kann. Fehlt die Projektposition ganz, läuft er mit einem eigenen Zähler.
- **Eingehende Noten** werden nicht durchgereicht, nur das Arpeggio.
- **Tasten loslassen** beendet die klingenden Noten sofort. Im Bypass werden ebenfalls alle Noten beendet.
- **Zufall** ist reproduzierbar: Bei gleicher Position und gleichen Einstellungen entsteht dieselbe Folge.
- Bis zu 16 gleichzeitig gehaltene Töne.

## Installation (Windows)

1. Über den Download-Link oben die Release-ZIP laden.
2. ZIP entpacken und den **ganzen Ordner** `Arpeggiator.vst3` nach `C:\Program Files\Common Files\VST3` kopieren.
3. DAW neu starten bzw. Plugins neu scannen.

## Unterstützte Plattformen und Formate

Windows, VST3, 64 Bit. Stereo-Ausgang (ohne Klang, nur als Träger für den MIDI-Ausgang).

## Build-Anleitung

Voraussetzungen: CMake ≥ 3.22, ein C++17-Compiler, Internetzugang beim ersten Konfigurieren (JUCE wird per
FetchContent geladen, Version 8.0.9).

```
cmake -B build
cmake --build build --config Release
```

Nur den Arpeggiator-Kern bauen und testen (ohne JUCE, z. B. unter Linux):

```
cmake -B build-engine -DENGINE_ONLY=ON
cmake --build build-engine
ctest --test-dir build-engine --output-on-failure
```

## Versionen

Die Versionsnummer steht in der Datei `VERSION`, im Plugin-Kopf und im Namen der Release. Versionsschema und
Release-Ablauf: [docs/VERSIONING.md](docs/VERSIONING.md).

- **1.1** – Bis zu 32 Schritte (Voreinstellung 16), direkte Zahleneingabe für Velocity und Tonhöhe per Doppelklick. [Release-Hinweise](docs/releases/1.1.md).
- **1.0** – Erste Version. [Release-Hinweise](docs/releases/1.0.md).

## Aufbau

- `Source/ArpEngine.h`: Arpeggiator-Kern (reines C++). Alle Notenzeitpunkte werden aus der Projektposition
  berechnet, ohne Speicherzuteilung im Audio-Thread.
- `Source/PluginProcessor.*`, `Source/PluginEditor.*`: JUCE-Plugin, MIDI-Ein- und -Ausgang, Oberfläche.
- `.github/workflows/tests.yml`: Linux-Kerntests mit Speicher- und Fehlerprüfern bei jedem Push.
- `.github/workflows/screenshots.yml`: Oberflächenbilder aus der echten Oberfläche (Windows).
- `.github/workflows/build.yml`: Windows-Bau, Regressionstests und pluginval; Releases nur nach ausdrücklichem
  Workflow-Start mit `publish`.

## Qualität und Prüfung

- **Kerntests** (`Tests/EngineTests.cpp`, ohne JUCE): alle Raster und Tempo-Faktoren sample-genau, alle
  Richtungen, Oktaven, Gate und Swing, Schrittmuster mit Pausen, gleiches Ergebnis bei beliebiger Blockgröße,
  keine hängenden Noten nach Sprüngen, Loslassen und Transportwechseln, keine Speicherzuteilung im Audio-Thread.
- **Prozessor-Tests** (`Tests/ProcessorTests.cpp`, mit JUCE): freier Lauf, Host-Position, Parameter und
  Schrittmuster, Zustand speichern und laden (auch mit defekten Daten), Bypass.
- **pluginval** Stufe 8 im Windows-Bau.

### Bekannte Einschränkungen

- Die Freigabe für den Alltag erfordert einen Praxistest in der eigenen DAW. Die MIDI-Weiterleitung eines
  Instruments wird nicht von jedem Host gleich unterstützt.
- Eingehende MIDI-Ereignisse werden blockweise übernommen; die Noten selbst liegen immer exakt auf dem Raster.
- Es gibt keine Latch-Funktion (Tasten halten) und keinen Akkordmodus.

## Lizenz und verwendete Drittkomponenten

Gebaut mit [JUCE](https://juce.com) 8 (siehe JUCE-Lizenzbedingungen für die gewählte Build-Konfiguration).

---

## Hinweis / Disclaimer

**Open Source · Work in Progress**

Dieses Plugin wurde in erster Linie für den persönlichen Workflow des Autors entwickelt. Es ist auf diese
eigenen Anforderungen zugeschnitten und muss daher nicht für jeden Anwendungsfall geeignet sein.

Das Projekt wird laufend weiterentwickelt. Trotz sorgfältiger Tests können Fehler oder Kompatibilitätsprobleme
auftreten. Die Software wird ohne Gewährleistung bereitgestellt; die Nutzung erfolgt auf eigene Verantwortung.
Eine Haftung für mögliche Schäden oder Datenverluste wird, soweit gesetzlich zulässig, ausgeschlossen.

**Feedback, Fehlermeldungen und Verbesserungsvorschläge sind herzlich willkommen!**

*Der Arpeggiator soll das Musizieren und Ausprobieren nicht ersetzen, sondern die technische Umsetzung einfacher
machen – dankbar für den selbst gegangenen Weg.*

– Lars Eickstädt, Stromschlag Audio
