# Starheart online

This is build 3 for the 1.43 inch ESP32-S3. Upload once by USB using the existing PlatformIO starheart environment. The companion stays offline until you choose Set up. Deploy [starheart-web](https://github.com/nevip1/starheart-web) before pairing.

1. Go to https://star.nevip.dev and sign in (or create your account with your private membership invitation and save your password; there is no email reset).
2. On the star open **Settings → WIFI → SET UP**. Scan **1 JOIN WIFI** with your phone camera and accept the STARHEART network. The setup page then opens by itself (a captive portal). If it doesn't, scan **2 OPEN SETUP**, or tap MANUAL to read the name, password and address. The temporary network has no internet and shuts down after five minutes.
3. Enter your exact 2.4 GHz home network name and password. That is all you type on the star's own network.
4. The star joins your Wi-Fi and shows a short **link code** (like `K7M 4QX`) with a QR. Scan that QR with your phone, which is back on normal internet, or open star.nevip.dev, tap **Link a star** and enter the code. The star shows LINKED within a few seconds. The code works for ten minutes and a fresh one appears if it expires.
5. Choose **Get free**, then **Equip** in the store. A local color tap overrides the store until another Equip.
6. Use **SYNC NOW** on the star's WIFI screen to check in immediately instead of waiting for the 30 second cycle. The same screen shows which account the star belongs to.
7. To change networks repeat Set up. To move accounts use **Forget** on the star and **Unlink** in the old account if it still appears there.

Wi-Fi credentials and a device token are in local NVS. A person with physical flash access may extract them. The setup page uses local HTTP inside the temporary password-protected network. The device uses NTP to set system time for HTTPS. The companion RTC remains separately adjustable. Roughly every 30 seconds it sends the current mood, bond, energy, curiosity, eye colors, palette revision and build. Pocket mode pauses future syncs. Unlink on the website deletes the server record and clears the local connection on the next authenticated sync. Forget while offline only clears local credentials. Neither operation erases personality memory.

## Updates

Request a published build online, then tap **INSTALL** on the WIFI screen while connected to reliable power. The device rechecks the request and writes the inactive slot. Hash, size or ESP image validation failures leave the current boot selection intact. No automatic recovery after a bad first boot is guaranteed. Keep a working USB build for recovery. See the web repo for publishing and trust assumptions.

If the hotspot is missing, cancel and retry. Each attempt starts on the next of channels 6, 1 and 11. Watch the serial monitor at 115200 baud for the setup status. A ready status verifies the AP configuration and local IP, but cannot measure radio reception at the phone.
