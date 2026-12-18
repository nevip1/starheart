# Starheart build 22 · Kobra S1 case v0.14

## Startup

Checks run during the intro. The logo appears on black. A white circle grows from the colon as the ball launches. The dark dot bounces on white until touch, motion, two fresh radar reports and a plausible battery reading have passed together for 420 ms. The background returns to black before the eyes open. Disabled radar and CELL are exempt. Wi-Fi is optional. No timeout or skip. A failed input is retried and listed over serial every five seconds (0 means pending). The display dims during extended waits. Disable unused inputs before updating if the corresponding hardware is absent.

## Clock

After a successful network time sync, the star uses Europe/Berlin time including daylight saving and writes the local calendar and seconds to the RTC. The RTC supplies the clock at offline startup. A manual clock edit lasts until the next network time sync.

## DEV

GIFT MODE → swipe right plays the farewell and enters standby. Hold the screen for two seconds to restart. The next boot plays First Light. Gifts opened through December 25, 2026 replay it on every restart through that date (Berlin time). If the clock is lost, the star favors replay until it knows the date. The gift flag survives an interrupted intro. Colors, settings, bond, device pairing and Wi-Fi credentials remain in place. Use RESET instead to remove personal data before handing over a device.

The hiding game waits for touch, handling or renewed radar presence. Face-down sleep and low power still take priority. A missed radar packet does not start the game. Preferred strokes and circles are learned across restarts. For gravity, run MOTION → DIRECTIONS in the final case.

RESET opens a separate confirmation screen. Swipe across the red bar from left to right to erase the local star and restart. This clears settings, calibration, memories, imported clip cache, Wi-Fi credentials, pairing and equipped colors. It preserves firmware, SD files, hardware clock, web account and collection. If offline or unlink fails, remove the old entry in My stars. A new or reset star gets a 20.76 s welcome with a comet, heart constellation and its first encounter with a firefly. Regular boot takes 10 seconds, extending the bounce if checks are still pending at 8.2 seconds. Standby takes 6.36 seconds.


NO SLEEP keeps the face awake for bench tests until disabled, rebooted or a low cell is detected. Manual lock and standby still work. Enable cell sensing for low battery detection. Power profiles still apply.

LIVE MOTION shows IMU and touch health. RADAR AND CELL shows packet age, signal history and millivolts. SD CLIPS scans the card. Back returns to DEV.

## PWR → RADAR

The LD2410S uses its J2 OT1 serial output (pin 3) on IO5, plus 3V3 (pin 1) and common ground (pin 2). Verify the board revision and labelled pins before connecting with power removed. Leave RX and OT2 disconnected. Use the 115200 baud 8N1 minimal report mode (6E, state, cm low, cm high, 62). No firmware commands are sent to the sensor. NO SIGNAL also covers unsupported report formats. OFF ignores the stream but leaves the module powered.

Select a 1, 2 or 3 m software boundary. Compare the displayed centimetres at a known distance with the case open and closed. Try FAST, NORMAL or CALM to change how long a presence or departure must persist. WEAR AUTO suppresses greetings while moving. Range alone does not measure left or right. Tilt steers the eyes. Test through the printed shell before fixing the sensor in place.

## PWR → BATTERY

CELL measurement defaults to on for new installations and resets. Saved choices are preserved. Turn it off for USB-only use. Verify the cell connector, polarity, protection and charge current compatibility independently before fitting a battery. The menu switch only enables measurements. With a verified single cell installed, open DEV → RADAR AND CELL, check CELL is enabled and wait two seconds. Compare the indicated millivolts against a meter on battery power. GPIO4 uses a candidate 3 or 1.5 divider factor based on ADC range. Disable CELL if the result disagrees. Voltage-based percentages and runtime are estimates. Runtime needs ten minutes and a fall of five points. The 250 ms sampler looks for a sustained voltage step over three samples. RISING and unplug effects are estimates. Load changes can mimic a cable event. A plateau alone never animates an unplug. A full or already charging battery may show no animation. Neither input current nor charge cutoff is software controlled.

While external power is detected the star stays awake at the selected brightness and bypasses automatic dimming and frame caps. Manual standby and pocket lock still work. On disconnect the normal timer and saved power profile resume. A USB data host can provide frame activity. With a wall charger, keep CELL enabled. A voltage step is an estimate, so a connection already present at boot, load changes or a full battery can fool it.

AUTO and ECO save power only below 35% on battery with CELL enabled. Both cap frame rate and brightness and space out account sync. ECO dims more than AUTO. At 35% or above, on USB or with an unknown level, saving is off. FULL keeps normal performance except for low battery. Use LOCK for pocket mode and swipe up twice to unlock. Select LOCK → STANDBY → STANDBY for a 6.36-second nev :3 farewell with white confined to the bounce, black behind the eyes and logo, and no sensor wait followed by timed light sleep. Hold the screen for two seconds to reboot. With CELL enabled, a sustained battery rise can also restart it after the standby voltage settles. A full battery or connecting before the baseline has settled may require touch. The radar and touch controller remain powered. This is not a battery disconnect.

## ONLINE → UPDATE

Open UPDATE to check, tap INSTALL then CONFIRM with stable power. Background sync still fetches version metadata and store items. Only the displayed and approved build can install. Avoid disconnecting during flashing.

Serial monitor at 115200: i prints telemetry, c previews a charge, h simulates 25 % (he starts asking for the charger), v simulates low battery, x clears the simulation.
