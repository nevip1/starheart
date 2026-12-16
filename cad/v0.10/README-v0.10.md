# Starheart v0.10 – nur Amazon-Teile

Stand 13.12.2026. Alles für diesen Stand gibt es auf Amazon, es wird keine eigene Platine mehr bestellt.

## Was sich gegenüber v0.9 ändert

- **Kamera gestrichen.** Sie braucht 1,2 V und 2,8 V. Dafür gibt es auf Amazon keine Fertiglösung, die in die Sternspitze passt (FPC-Adapterplatinen sind 34 × 26 mm), und keinen 1,2-V-Regler. Mit Kamera müsste der Kamera-Adapter bei JLCPCB bestellt werden – dafür bleibt v0.9 im Archiv.
- Damit entfallen Kamerafenster, Kameratasche, Rahmen, Halteplatte und FPC-Schlitz. Die obere Spitze ist wieder geschlossen.
- **Bleibt aus v0.9:** USB-C-Öffnung unten (Höhe noch am Board messen), runde Unterkante R 4 mm, weichere Spitzen, versetzte obere Schraubdome, Vibrationsmotor 1027 im rechten oberen Arm.
- Außenmaße 78,0 × 74,9 × 23,5 mm.

## Was der Stern kann

Augen-Animation auf dem runden AMOLED, Touch, Bewegungssensor (hochheben, schütteln), Uhr für Tag/Nacht, Vibration. Laden und Firmware-Updates über USB-C.

## Prüfung

- 15 Kollisionsprüfungen, alle 0 mm³ (Display, Akku, Motor, Treiber, USB-C-Stecker und Kabel).
- Obere Spitze geschlossen, Kontaktsitz geschlossen, alle 4 Schraubsenkungen frei.
- STEP-Baugruppe (9 Körper) gültig, alle STL wasserdicht.

## Druckteile

- Frontschale (Display-Seite nach unten drucken), Rückschale (Boden nach unten), optional Passprobe-Display.
- `Starheart-v0.10-Prototyp-PLA.3mf`: alles auf einer Platte für den Kobra S1. Einstellungen wie in `CAD/v0.9/Druck-Prototyp-PLA.md`.

## Dateien

- `Starheart-v0.10-Fusion.step`, `Starheart-v0.10-Explodiert.step`
- `exports/STL`, `exports/STEP`: front, back, coupon_display
- `quelle/`: CadQuery-Quellen
