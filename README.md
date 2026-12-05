# FACEIT CS2 Level Sync for TeamSpeak 3

A lightweight, native C++ TeamSpeak 3 plugin that automatically fetches your Counter-Strike 2 FACEIT Skill Level (1–10) and assigns the matching server group icon on any supported TeamSpeak 3 server.

![FACEIT Level & ELO Status](icon.png)

## Features

- **Automatic Server Group Sync:** Detects `FACEIT Lvl 1` through `FACEIT Lvl 10` server groups upon connecting and assigns your current level badge automatically.
- **Custom Nickname Support:** Uses your TeamSpeak nickname by default or lets you configure a custom FACEIT username via _Plugins -> FACEIT Level & ELO Status -> Settings_.
- **Smart Background Refresh:** Automatically checks for rank updates every 5 minutes after matches without chat spam.
- **Zero External Bots Required:** Runs purely client-side via official TeamSpeak 3 SDK group requests (Windows 64-bit, TS3 API 26).

---

## Installation (For Players)

1. Download the latest **`faceit_status_v1.3.0.ts3_plugin`** from the [Releases](../../releases) page.
2. Close TeamSpeak 3 completely and double-click the `.ts3_plugin` file to install it.
3. Start TeamSpeak 3 and verify under **Tools -> Options -> Addons** that **FACEIT Level & ELO Status** is enabled.
4. _(Optional)_ If your FACEIT name differs from your TeamSpeak nickname, open **Plugins -> FACEIT Level & ELO Status -> Settings (FACEIT Nickname)**, enter your FACEIT name, and click **Save & Sync Now**.

---

## Setup Guide (For Server Admins)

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

---

## Building from Source (Windows x64 / MSYS2 MinGW64)

```bash
rm -rf release faceit_status_v1.3.0.ts3_plugin faceit_status.zip && \
mkdir -p release/plugins/faceit_status && \
g++ -shared -O2 -std=c++17 -Iinclude -Isrc src/plugin.cpp -o release/plugins/faceit_status.dll -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lwinhttp -luser32 -lgdi32 && \
cp package.ini icon.png release/ && \
cp icon.png release/plugins/faceit_status/icon.png && \
(cd release && /c/Windows/System32/tar.exe -a -cf ../faceit_status.zip package.ini icon.png plugins) && \
mv faceit_status.zip faceit_status_v1.3.0.ts3_plugin
```
