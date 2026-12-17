# Starheart online

This is build 2 for the 1.43 inch ESP32-S3. Upload once by USB using the existing PlatformIO starheart environment. The companion stays offline until you choose Set up. Deploy [starheart-web](https://github.com/nevip1/starheart-web) before pairing.

1. Go to https://star.nevip.dev and create an account. Use your private membership invitation and save your new password. There is no email reset.
2. Select **Link a star**. Copy the 12-character link code. It expires after ten minutes.
3. On the star open **Settings → WIFI → SET UP**. Scan **1 JOIN WIFI** with your phone camera. Accept the STARHEART network and stay connected even if you see a no-internet warning. The temporary network has no internet and shuts down after five minutes.
4. Scan **2 OPEN SETUP** after the display switches. Tap NEXT to switch manually. If scanning fails, MANUAL shows the Wi-Fi name, password and **http://192.168.4.1/** address. Enter the exact 2.4 GHz network name, its password and the link code. Only use the link code here. Keep your membership invite and account password private. Confirm only a matching code on the star within a minute.
5. Reconnect your phone to the internet and choose **Check connection**. Allow a minute for the first status report. Choose **Get free**, then **Equip** in the store. A local color tap overrides the store until another Equip.
6. To change networks repeat Set up. To move accounts use **Forget** on the star and **Unlink** in the old account if it still appears there.

Wi-Fi credentials and a device token are in local NVS. A person with physical flash access may extract them. The setup page uses local HTTP inside the temporary password-protected network. The device uses NTP to set system time for HTTPS. The companion RTC remains separately adjustable. Roughly every 30 seconds it sends the current mood, bond, energy, curiosity, eye colors, palette revision and build. Pocket mode pauses future syncs. Unlink on the website deletes the server record and clears the local connection on the next authenticated sync. Forget while offline only clears local credentials. Neither operation erases personality memory.

## Updates

Request a published build online, then tap **INSTALL** on the WIFI screen while connected to reliable power. The device rechecks the request and writes the inactive slot. Hash, size or ESP image validation failures leave the current boot selection intact. No automatic recovery after a bad first boot is guaranteed. Keep a working USB build for recovery. See the web repo for publishing and trust assumptions.

If the hotspot is missing, cancel and retry. Each attempt starts on the next of channels 6, 1 and 11. Watch the serial monitor at 115200 baud for the setup status. A ready status verifies the AP configuration and local IP, but cannot measure radio reception at the phone.
