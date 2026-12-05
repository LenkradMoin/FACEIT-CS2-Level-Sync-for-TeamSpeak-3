# FACEIT CS2 Level Sync für TeamSpeak 3

![FACEIT Level & ELO Status](icon.png)

> 🇩🇪 **Deutsch** | 🇬🇧 **[English version below](#-faceit-cs2-level-sync-for-teamspeak-3-english)**

---

## 🇩🇪 Deutsch

Ein schlankes, natives C++ TeamSpeak-3-Plugin, das automatisch dein aktuelles Counter-Strike 2 FACEIT Skill-Level (1–10) abruft und dir auf jedem unterstützten TeamSpeak-3-Server das passende Servergruppen-Icon zuweist.

### Features

- **Automatische Servergruppen-Synchronisation:** Erkennt beim Verbinden automatisch die Servergruppen `FACEIT Lvl 1` bis `FACEIT Lvl 10` und weist dir dein aktuelles Level-Abzeichen zu.
- **Eigener FACEIT-Nickname:** Nutzt standardmäßig deinen TeamSpeak-Nicknamen oder erlaubt dir einen abweichenden FACEIT-Namen über _Plugins -> FACEIT Level & ELO Status -> Settings_ zu hinterlegen.
- **Smarter Hintergrund-Refresh:** Prüft nach Matches automatisch alle 5 Minuten auf Rang-Änderungen – ganz ohne Chat-Spam.
- **Keine externen Bots nötig:** Läuft komplett clientseitig über die offiziellen TeamSpeak-3-SDK-Gruppenanfragen (Windows 64-Bit, TS3 API 26).

### Installation (Für Spieler)

1. Lade dir die aktuelle **`faceit_status_v1.3.0.ts3_plugin`** von der [Releases](../../releases)-Seite herunter.
2. Schließe TeamSpeak 3 vollständig und installiere das Plugin per Doppelklick auf die `.ts3_plugin`-Datei.
3. Starte TeamSpeak 3 und prüfe unter **Extras -> Optionen -> Erweiterungen** (_Tools -> Options -> Addons_), ob **FACEIT Level & ELO Status** aktiviert ist.
4. _(Optional)_ Falls dein FACEIT-Name von deinem TeamSpeak-Nicknamen abweicht, öffne **Plugins -> FACEIT Level & ELO Status -> Settings (FACEIT Nickname)**, trage deinen FACEIT-Namen ein und klicke auf **Save & Sync Now**.

### Einrichtung (Für Server-Admins)

So aktivierst du die automatischen FACEIT-Level-Icons auf deinem TeamSpeak-3-Server:

1. Öffne **Rechte -> Servergruppen** (`Strg + F1`) und erstelle 10 permanente Servergruppen mit den **exakten** Namen:
   - `FACEIT Lvl 1` bis `FACEIT Lvl 10`
2. Lade die dazugehörigen 16×16 px Level-Icons in die jeweilige Servergruppe hoch.
3. Aktiviere das Fortgeschrittene Rechtesystem (_Extras -> Optionen -> Anwendung_) und setze bei allen 10 `FACEIT Lvl X`-Gruppen folgende Rechte:
   - `i_group_needed_member_add_power = 10`
   - `i_group_needed_member_remove_power = 10`
4. Gib deiner Standard-Mitgliedergruppe (z. B. `Normal`) folgende Rechte:
   - `i_group_member_add_power = 10`
   - `i_group_member_remove_power = 10`

### Selbst kompilieren (Windows x64 / MSYS2 MinGW64)

```bash
rm -rf release faceit_status_v1.3.0.ts3_plugin faceit_status.zip && \
mkdir -p release/plugins/faceit_status && \
g++ -shared -O2 -std=c++17 -Iinclude -Isrc src/plugin.cpp -o release/plugins/faceit_status.dll -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lwinhttp -luser32 -lgdi32 && \
cp package.ini icon.png release/ && \
cp icon.png release/plugins/faceit_status/icon.png && \
(cd release && /c/Windows/System32/tar.exe -a -cf ../faceit_status.zip package.ini icon.png plugins) && \
mv faceit_status.zip faceit_status_v1.3.0.ts3_plugin
```

---

## 🇬🇧 FACEIT CS2 Level Sync for TeamSpeak 3 (English)

A lightweight, native C++ TeamSpeak 3 plugin that automatically fetches your Counter-Strike 2 FACEIT Skill Level (1–10) and assigns the matching server group icon on any supported TeamSpeak 3 server.

### Features

- **Automatic Server Group Sync:** Detects `FACEIT Lvl 1` through `FACEIT Lvl 10` server groups upon connecting and assigns your current level badge automatically.
- **Custom Nickname Support:** Uses your TeamSpeak nickname by default or lets you configure a custom FACEIT username via _Plugins -> FACEIT Level & ELO Status -> Settings_.
- **Smart Background Refresh:** Automatically checks for rank updates every 5 minutes after matches without chat spam.
- **Zero External Bots Required:** Runs purely client-side via official TeamSpeak 3 SDK group requests (Windows 64-bit, TS3 API 26).

### Installation (For Players)

1. Download the latest **`faceit_status_v1.3.0.ts3_plugin`** from the [Releases](../../releases) page.
2. Close TeamSpeak 3 completely and double-click the `.ts3_plugin` file to install it.
3. Start TeamSpeak 3 and verify under **Tools -> Options -> Addons** that **FACEIT Level & ELO Status** is enabled.
4. _(Optional)_ If your FACEIT name differs from your TeamSpeak nickname, open **Plugins -> FACEIT Level & ELO Status -> Settings (FACEIT Nickname)**, enter your FACEIT name, and click **Save & Sync Now**.

### Setup Guide (For Server Admins)

To enable automatic FACEIT level badges on your TeamSpeak 3 server:

1. Open **Permissions -> Server Groups** (`Ctrl + F1`) and create 10 permanent server groups named **exactly**:
   - `FACEIT Lvl 1` through `FACEIT Lvl 10`
2. Upload the corresponding 16×16 px level icons to each group.
3. Enable the Advanced Permissions System (_Tools -> Options -> Application_) and set on all 10 `FACEIT Lvl X` groups:
   - `i_group_needed_member_add_power = 10`
   - `i_group_needed_member_remove_power = 10`
4. Grant your default member group (e.g. `Normal`):
   - `i_group_member_add_power = 10`
   - `i_group_member_remove_power = 10`

### Building from Source (Windows x64 / MSYS2 MinGW64)

```bash
rm -rf release faceit_status_v1.3.0.ts3_plugin faceit_status.zip && \
mkdir -p release/plugins/faceit_status && \
g++ -shared -O2 -std=c++17 -Iinclude -Isrc src/plugin.cpp -o release/plugins/faceit_status.dll -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lwinhttp -luser32 -lgdi32 && \
cp package.ini icon.png release/ && \
cp icon.png release/plugins/faceit_status/icon.png && \
(cd release && /c/Windows/System32/tar.exe -a -cf ../faceit_status.zip package.ini icon.png plugins) && \
mv faceit_status.zip faceit_status_v1.3.0.ts3_plugin
```

---

## Datenschutz / Privacy

Um öffentliche Spielerstatistiken (Skill-Level & ELO) abzurufen, sendet das Plugin deinen hinterlegten FACEIT-Nicknamen per HTTPS an `https://himstedt-digital.com/api/faceit`, welche die offiziellen Daten über die FACEIT Data API abfragt. Es werden keine TeamSpeak-Serverdaten, IP-Adressen oder personenbezogenen Daten gespeichert.  
Datenschutzerklärung: https://himstedt-digital.com/datenschutz

---

To retrieve public player statistics (skill level & ELO), this plugin sends your configured FACEIT nickname via HTTPS to `https://himstedt-digital.com/api/faceit`, which queries the official FACEIT Data API. No TeamSpeak server data, IP addresses, or personal identifiers are stored.  
Privacy Policy: https://himstedt-digital.com/datenschutz
