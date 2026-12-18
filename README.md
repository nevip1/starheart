# Starheart ⭐

Ein selbst gebauter digitaler Begleiter: ein Puffy-Stern mit einem lebendigen Auge.
Läuft auf dem **Waveshare ESP32-S3-Touch-AMOLED-1.43** (466 × 466 AMOLED, Touch, Bewegungssensor).
Funktioniert offline. Für das optionale WLAN und die Kopplung mit einem Konto siehe [WIFI.md](WIFI.md).

## Was das Auge kann (V1)

| Stimmung | Auslöser | Aussehen |
|---|---|---|
| wach | Standard | schaut gelegentlich zur Seite, manchmal auch gleich zur anderen |
| verliebt | antippen | Herz-Pupille, glückliches Lächeln, kurzes Brummen |
| aufgeschreckt | schütteln | beide Augen schwingen gemeinsam über das Display und federn zur Mitte zurück, in drei Varianten |
| schwindelig | Taste `d` | Spirale dreht sich |
| sauer | nach dem Schwindel | Lid mit Knick, schaut beleidigt weg (antippen versöhnt) |
| müde | nach 2 min Ruhe | schwere Lider |
| schläft | 8 s später | Auge zu, Zs steigen auf, Display gedimmt |

Neigen lässt das Auge in die Richtung schauen, Finger übers Display ziehen auch.
Bewegen oder Berühren weckt es auf. Die Zs verschwinden sofort, die Augen öffnen sich in zwei Schritten und schauen kurz hoch. Nach 10 Minuten Schlaf geht das Display ganz aus.

## Ordner

| Ordner | Inhalt |
|---|---|
| `src/`, `include/` | Firmware (PlatformIO, Arduino) |
| `include/eye_config.h` | Aussehen des Auges – kommt aus dem Simulator |
| `include/board.h` | Pins, Einbau-Drehung, Motor an/aus |
| `sim/index.html` | Augen-Simulator im Browser (Basisversion mit zwölf Bewegungen) |
| `tools/render_test.cpp` | rendert das Auge auf dem PC als Bilder (zum Prüfen ohne Board) |
| `cad/v0.10/` | Gehäuse: CadQuery-Quellen, STL/STEP, 3MF für den Anycubic S1 |

## Erster Start

1. **VS Code** öffnen, links bei Erweiterungen **PlatformIO IDE** installieren, VS Code neu starten.
2. Dieses Repo klonen (VS Code: *Source Control → Clone Repository → nevip1/starheart*) und den Ordner öffnen.
   PlatformIO lädt beim ersten Mal alles Nötige runter (dauert ein paar Minuten).
3. Board per USB-C anschließen.
4. Unten in der blauen Leiste auf **→ (Upload)** klicken.
   Klappt der Upload nicht: **BOOT** gedrückt halten, kurz **RESET** drücken, BOOT loslassen, nochmal hochladen.
5. Auf das **Stecker-Symbol (Serial Monitor)** klicken. Dort steht z. B.:
   ```
   Display-Treiber: CO5300 (ID 0xFF)
   Touch: ok | Bewegungssensor: ok | PSRAM frei: 8000 kB
   ```

### Was beim Start passieren soll

1. Aus dem zwinkernden :3 von nev:3 springt ein blauer Ball. Er prallt am runden Rand ab und teilt sich nach rund vier Sekunden in die beiden Augen. Die gesamte Animation dauert knapp fünf Sekunden.
2. Die Augen erscheinen in der in `include/board.h` gewählten Ausrichtung. Bei Bedarf mit `r0` bis `r3` testen.

### Einstellungen und microSD

Das Startmenü zeigt vier Karten mit dem aktuellen Wert: LOOK (Augenfarbe und Helligkeit), SLEEP (Schlafzeit, Rock to Sleep, Face Down Sleep, Uhr), MOTION (Schütteln, Streicheln, Richtungen) und ONLINE (Wi-Fi, SYNC NOW, Konto). Darunter die Kürzel LIVE, CLIPS, LOCK und OFF, unten DONE zurück zum Gesicht. In den Seiten HOME zurück zur Übersicht, seitlich wischen oder die Pfeile wechseln zwischen LOOK, SLEEP, MOTION und CLIPS. LIVE zeigt den Status von Touch und Bewegungssensor, drei Beschleunigungsachsen in mg und die Drehgeschwindigkeit in Grad pro Sekunde.

- LOCK (Pocket) sperrt die Eingaben und schaltet das Display aus. Zum Entsperren BOOT mindestens 650 ms halten und loslassen oder zweimal innerhalb von 2,2 Sekunden von unten nach oben über das ganze Display streichen.
- OFF → POWER OFF speichert den Zustand und versetzt den ESP32 in Tiefschlaf. BOOT weckt ihn. Bei reiner USB-Versorgung startet er nach Trennen und Wiederanschließen neu. Mit Akku ist kein automatisches Aufwachen am Ladegerät implementiert. Falls die Weckquelle nicht eingerichtet werden kann, greift die Taschensperre. BOOT sollte im Gehäuse erreichbar bleiben.

Die Einstellungen werden im internen Flash gespeichert, sobald das Menü verlassen wird. Keine SD-Karte notwendig.

- Vom oberen Displayrand nach unten wischen oder 2 Sekunden ruhig halten. Der Fortschrittsring füllt sich ab 240 ms im Uhrzeigersinn und das Menü öffnet automatisch. Loslassen oder Ziehen bricht den Ring ab. Im Menü seitlich wischen oder die Pfeile antippen. Farben und Werte direkt antippen. DONE speichert und schließt.
- LOOK zeigt die gewählte Farbe sofort und darunter Helligkeit als fünf Balken. SLEEP bietet die Schlafzeit. CLIPS prüft beim Öffnen die SD-Karte und zeigt die Kapazität in MiB. RESCAN CARD prüft erneut über ESP-IDF SDSPI. NO CARD bedeutet, dass die Karte nicht eingebunden werden konnte.
- MOTION → DIRECTIONS → CALIBRATE. Display zu dir halten, USB-C nacheinander nach unten, rechts, oben, links und wieder nach unten drehen. Jede Position knapp eine Sekunde ruhig halten, bis der Ring voll ist. CANCEL verwirft den Versuch. SAVED bestätigt die Speicherung im Flash, SESSION ONLY gilt nur bis zum Neustart. CHECK SENSOR bedeutet, dass aktuell keine Sensordaten verfügbar sind.
- Kopfüber bauen sich nach knapp zwei Sekunden kreisende Blicke und Spiralen auf. Nach dem Aufrichten klingen sie innerhalb von rund drei Sekunden ab. Mehrere Bewegungswerte können den Stern auch ohne Drehung wecken. Bei 1,8 Sekunden identischen Rohwerten versucht die Firmware, den Sensor neu zu starten. Mit `i` lässt sich der Zähler prüfen.
- BOOT-Taste: im laufenden Betrieb mindestens 650 ms halten und loslassen, um das Menü zu öffnen. Kurz drücken = weiter, halten = Wert ändern. Bei **DONE** halten = speichern und zurück. Beim Einschalten/Reset nicht gedrückt halten.
- Serial Monitor: `m` öffnen/schließen, `n` weiter, `+` ändern.
- Helligkeit: 25/45/65/85/100%; Schlaf-Timer: 15/45/120/300 Sekunden; Augenfarbe: Sapphire/Ice Blue/Violet/Jade/Cherry; SD-Status.

**8 GB microSD:** FAT32 (MS-DOS FAT), Master Boot Record (MBR). Formatieren löscht vorhandene Daten. Die Karte bei ausgeschaltetem Gerät einsetzen. Die Firmware greift nur auf der SD-Seite auf die Karte zu. Die normalen Augen und Gesten bleiben live gerendert, auch ohne Karte.

Beim Start wählt die Firmware eine von vier nev:3-Varianten mit unterschiedlichen Flugbahnen. Das :3 zwinkert einmal und zeigt danach eine Zunge, Schnurrhaare, ein Herz oder funkelnde Sterne. Der Schriftzug bleibt rund 2,3 Sekunden sichtbar. Der gesamte Start dauert 6,36 Sekunden. Eine vorhandene Datei `boot.raw` bleibt unverändert und wird ignoriert.

### Testbefehle im Serial Monitor

`t` antippen · `s` schütteln · `d` Spiralen · `z` müde · `i` Sensorwerte · `r0`–`r3` Drehung

Alle 5 Sekunden zeigt die Konsole die Anzahl tatsächlich gezeichneter Bilder, Zeichenzeit, Übertragungszeit und verpasste Zeitbudgets. Im Wachzustand sind 60 Bilder/s das Ziel. Bei Stillstand werden keine Bilder übertragen. Mit `b` läuft ein sechssekündiger Blicktest. Dabei den Stern ruhig halten.

### Alltag und Uhr

- Unter SLEEP auf die Zeile CLOCK tippen. Mit Plus und Minus Jahr, Monat, Tag, Stunde und Minute einstellen, NEXT und am Ende SAVE wählen. Alternativ im Serial Monitor `TYYYYMMDDhhmm` als eine Nachricht senden. Die Uhr läuft in Ortszeit, Sommerzeit bei Bedarf manuell korrigieren. Ohne gültige Uhr entfallen Nachtmodus und Kalenderereignisse.
- Von 22 bis 7 Uhr schläft der Stern lieber und bittet nicht um Aufmerksamkeit. Wiederholtes Wecken innerhalb von 110 Sekunden macht ihn mürrisch. Am 14. Februar, 31. Oktober, 24.–26. Dezember und zum Jahreswechsel gibt es kurze Animationen im Leerlauf.
- MOTION stellt Schütteln und Streicheln getrennt ein. Ein Auge antippen, einen Kreis ziehen oder mehrfach langsam über eine Seite streicheln. Schnelle Striche kitzeln. Bindung, bevorzugte Seite und letzter Feiertag werden bei Änderungen in Ruhe gespeichert, frühestens nach 30 Sekunden und höchstens alle 30 Sekunden. Direktes Ausschalten kann die jüngste Änderung verlieren.
- ROCK TO SLEEP (Schalter unter SLEEP) ist zunächst aus. Erst 1,5 Sekunden still halten, dann langsam wie ein Pendel bewegen. Sechs Richtungswechsel mit jeweils 0,62 bis 1,65 Sekunden Abstand. Beim Tragen ausgeschaltet lassen. Schnelles Drehen um die Displayachse macht den Stern schwindelig.
- Die automatische Abschaltung mit dem Display nach unten ist optional. Unter SLEEP den Schalter FACE DOWN SLEEP einschalten, den Stern mit dem Display nach oben flach auf den Tisch legen und 1,5 Sekunden ruhig halten. Erneutes Antippen schaltet die Funktion aus.
- Die Augen wandern alle 47 Sekunden um wenige Pixel. Die Firmware passt die Bildrate an die gemessene Zeichenzeit an und lässt die Pupillen über gedämpfte Federn vor der Augenform reagieren.

### Mit der Zeit

- Nach drei Stunden ohne Kontakt gibt es eine Begrüßung. Die Uhr merkt sich typische Spielstunden, bei häufigen Besuchen lauscht der Stern öfter. Ein goldener Punkt markiert die am häufigsten gewählte Augenfarbe. Die Auswertung bleibt lokal.
- Wiederholte Streicheleinheiten auf derselben Seite lösen einen eifersüchtigen Blick aus. Mit wachsender Bindung gibt es Herzen und längere Schnurrreaktionen. Zweimal tippen lässt ihn zurückklopfen.
- Der Schlaf wird über drei Minuten tiefer. Leichte Bewegung kann anfangs einen kurzen Blick auslösen. Bei wiederholtem Wecken stellt er sich schlafend, morgens streckt er sich. Träume greifen Streicheln oder Schütteln auf. Um Mitternacht gibt es einen Blick zum Himmel oder eine Traumreaktion. Ein abgeschaltetes Display bleibt dunkel.
- Alle lokalen Tests im Projektordner mit einem C++17-Compiler ausführen, zum Beispiel `g++ -std=c++17 -O2 -Isrc -Iinclude tools/routine_test.cpp src/eye.cpp -o /tmp/routine && /tmp/routine`.

### Eigene SD-Animation

Die Datei [eyes.txt](sd/eyes.txt) ins Hauptverzeichnis der FAT32-Karte kopieren. CLIPS öffnen, auf CLIP LOADED achten und mit DONE zurückgehen. Der letzte gültige Clip wird im Flash gespeichert, erscheint gelegentlich im Leerlauf und lässt sich mit `P` testen. SESSION ONLY bedeutet, dass der Import nur bis zum Neustart gilt. Ein ungültiger Clip ersetzt den bisherigen nicht.

Erste Zeile `STARHEART1`, dann 3 bis 48 Zeilen mit sechs Ganzzahlen je Zeile im Format `ms,x,y,Größe,Oberlid,Unterlid`. Beginn bei 0 ms, mindestens 50 ms Abstand, maximal 12000 ms. Blick jeweils −100 bis 100, Größe 55 bis 125, Oberlid 0 bis 80, Unterlid 0 bis 50, beide zusammen höchstens 90. Die Karte enthält nur Daten. WLAN, Konten und drahtlose Updates sind nicht aktiv.

Zum Testen im Serial Monitor dienen `O` für Kreise, `R` für Niesen, `Y` für Aufmerksamkeit und `N` / `Q` für den späteren Anwesenheitssensor. Der Sensor ist noch nicht angebunden.

### Reaktionen

Die Firmware hat 64 Bewegungsabläufe. Der Browser-Simulator zeigt weiterhin die ursprünglichen zwölf. Die Großbuchstaben A bis L testen sie direkt, Gesten wählen situationsabhängig aus mehreren Abläufen.

- Mindestens 260 ms horizontal mit einem Richtungswechsel streicheln. Die Augen folgen dem Finger und schließen sich bei wiederholten Strichen langsam zu weichen, flachen Ovalen. Nur Bewegung zählt. Kurze Pausen bleiben erhalten. Nach dem Loslassen entspannt sich der Stern noch bis zu 1,44 Sekunden und öffnet langsam wieder die Augen. Mehrfaches Tippen kann nerven, Streicheln beruhigt. Langes Halten unter zwei Sekunden löst eine ruhige Variante aus.
- Vier Varianten zum Einschlafen (8 Sekunden). Im Schlaf träumt der Stern alle 50–70 Sekunden für knapp fünf Sekunden. Sechs Varianten ohne direkte Wiederholung. Mit `z` einschlafen lassen und nach neun Sekunden mit `j` einen Traum testen. Berühren weckt ihn sofort.
- Vertrauen, Energie, Neugier und Gereiztheit verändern sich während einer Sitzung. Die zuletzt gespeicherte Gereiztheit bleibt beim Neustart erhalten. Energie und Neugier starten neu, Vertrauen wächst mit der Bindung. Die letzten drei Bewegungen werden bei der Auswahl nach Möglichkeit übersprungen. Automatische Blicke setzen den Schlaf-Timer nicht zurück.
- Sanftes Schütteln braucht drei abwechselnde Impulse und eine kurze Pause. Zum Hochheben zuerst mindestens 1,3 Sekunden flach liegen lassen, dann aufrichten und kurz ruhig halten. Beim Zurücklegen ebenfalls kurz warten. Die Erkennung nutzt Lagewechsel und kann ein Anheben ohne Drehung übersehen. Bei anhaltender Bewegung zählen nur drei starke Impulse mit zwei schnellen Richtungswechseln als Schütteln.
- Schon während des Starts den Stern zuerst etwa eine Sekunde aufrecht halten (USB-C unten). Die erste stabile senkrechte Lage wird für diese Sitzung als oben gelernt. Dann mit dem Display zu dir um 180° drehen und mindestens 0,4 Sekunden halten. Flach auf dem Tisch wird keine Richtung gelernt. Wenn die falsche Richtung gelernt wurde, im Serial Monitor `k` senden und wieder aufrecht halten. Nach `Upright saved` bleibt diese Kalibrierung auch nach einem Neustart erhalten. `i` zeigt `Upright ready`, die Achse und `inverted`.
- Serial Monitor: `p` Streicheln, `t` Tippen, `g` sanftes Schütteln, `u` kopfüber, `l` Hochheben, `i` Zustände. `c` Laden, `v` niedriger Akku, `x` Normalbetrieb simulieren die Stromversorgung. Automatische Meldungen erst nach Anbindung einer echten Lade- und Akkumessung über `Eye::power(charging,low)`. Keine Spannungen oder Ladestände werden geschätzt.
- Die Vibrationsseite entfällt. Der gespeicherte Motorstatus bleibt erhalten. `MOTOR_ENABLED` ist weiterhin der Hardware-Schalter.


| Taste | Animation | Auslöser |
|---|---|---|
| A | Staunen | Ruhe oder schnell nach oben wischen |
| B | Fliegenjagd | Ruhe |
| C | Schüchtern | Ruhe |
| D | Augenrollen | Ruhe |
| E | Nicken | Ruhe |
| F | Spähen | Ruhe |
| G | Jubel | zweimal innerhalb von 380 ms tippen |
| H | Kuscheln | mindestens 700 ms halten und loslassen oder hin und her streicheln |
| I | Traurig | schnell nach unten wischen |
| J | Nervös | zwei kräftige Rucke |
| K | Frösteln | schnell seitlich wischen |
| L | Erschrecken | ein kräftiger Ruck |

Drei getrennte Rucke mit jeweils weniger als 420 ms Abstand lösen sofort eine der drei Schüttelreaktionen aus. Einzel- und Doppelrucke werden erst nach 420 ms Pause ausgewertet. Weitere Rucke verstärken und verlängern die Bewegung, ohne den Ablauf neu zu starten. Die Stärke und die Dauer bestimmen, wie weit und wie schnell sich beide Augen bewegen. Am unteren Umkehrpunkt werden die Pupillen breit und flach. Beim Hochfedern strecken sie sich und folgen dem Blick leicht verzögert. Die Firmware berechnet diese Formen direkt und benötigt dafür keine SD-Karte. Richtung und Rhythmus variieren. Im Simulator den Regler „Stärke“ einstellen und „Schütteln“ gedrückt halten.

Mit `i` im Serial Monitor (115200 Baud) lassen sich Touch (0x38) und IMU (0x6B) getrennt prüfen. `Reads` und `Errors` zählen erfolgreiche und fehlgeschlagene Zugriffe seit dem Start. `Shakes` zählt erkannte Schüttelbewegungen, `hits` die bisher erkannten Rucke. `peak` zeigt den höchsten Ausschlag seit der letzten Abfrage. Die Sperre nach einer Animation endet spätestens nach 180 ms. Auch Richtungswechsel ohne gemessenen Nulldurchgang zählen. Bei wiederholten I²C-Fehlern wartet die Firmware vor dem nächsten Versuch 125 ms bis 4 Sekunden. Nach sechs Touch-Fehlern prüft sie den Touchcontroller bei einem Signal auf GPIO7 oder nach 30 Sekunden. Wenn beide Geräte ausfallen, wird der Bus neu gestartet. Mit `s` lässt sich die Animation ohne Sensor auslösen.

 Die Gesten ersetzen Kamera-, Temperatur- und Geräuscherkennung. Die Bewegungen in `src/motions.h` bestehen aus Zeitpunkten, Blickrichtung, Pupillengröße und Lidpositionen. Die Werte im Simulator stehen in `motions` in derselben Reihenfolge.

## Probleme beim ersten Bauen

**„Please install Python built with LZMA support“**
Das Python auf dem PC kann keine `.xz`-Archive entpacken (darin steckt der ESP32-Core).
Prüfen: `python3 -c "import lzma; print('ok')"` – kommt ein Fehler, fehlt LZMA.

- **macOS:** Python von python.org installieren (hat LZMA dabei). Wer Homebrew/pyenv nutzt: `brew install xz`, danach Python neu installieren.
- **Windows:** Python von python.org installieren (Haken bei „Add to PATH“).
- **Linux:** `sudo apt install liblzma-dev` und Python neu bauen – oder einfach das System-Python (`/usr/bin/python3`) nehmen.

Danach den Ordner `~/.platformio/penv` (Windows: `%USERPROFILE%\.platformio\penv`) löschen und VS Code neu starten.
PlatformIO baut seine Umgebung dann mit dem neuen Python neu auf.

## Aussehen ändern

1. `sim/index.html` im Browser öffnen, Regler einstellen.
2. **Kopieren** drücken und `include/eye_config.h` damit ersetzen.
3. Hochladen.

## Noch offen (nach dem ersten Test)

- Neigungsrichtung prüfen: kippt der Stern nach rechts, soll das Auge nach rechts schauen.
  Sonst in `board.h` `IMU_FLIP_X` / `IMU_FLIP_Y` / `IMU_SWAP_XY` umstellen.
- Echter Stromsparmodus (Light Sleep mit Aufwachen per Bewegung/Touch), Akkulaufzeit messen.
- Vibrationsmotor testen (`MOTOR_ENABLED` in `board.h`).
- Im Gehäuse: Höhe der USB-C-Buchse messen (`USB_Z` in `cad/v0.10/quelle/starheart_v09.py`).
