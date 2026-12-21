<p align="center">
  <img src="https://github.com/ZiZc3/XPSemu/blob/main/assets/xpsemu-logo.png" alt="XPSemu" width="120">
</p>

<h1 align="center">Xbox Live with Insignia</h1>

<p align="center">
  <strong>Play original Xbox games online through <a href="https://insignia.live/">Insignia</a>, the Xbox Live revival.</strong>
</p>

---

## Set up

1. In XPSemu, open **Settings > Network** and set **Connection** to **Xbox Live (Insignia)**.
2. Get the **Insignia Setup Assistant** from [insignia.live](https://insignia.live/) and add it like any game. Run it and follow its steps. It registers the console and creates your account.
3. Open the Xbox dashboard, go to **Xbox Live**, select your account, and run the connection test. All four lines should be green, ending with **Connected to Xbox Live**.
4. Start a game and sign in. The account you made shows up in every game.

The PS5 needs no network changes, and the console needs no manual IP or DNS settings.

> [!NOTE]
> The first time a game goes online, it may ask to download an update. Accept it: the game installs the update and restarts by itself, and from then on the updated game starts every time.

---

## What XPSemu does for you

<details open>
<summary><strong>&nbsp; The network</strong></summary>
<br>

The console gets its own private network (10.0.2.x) through XPSemu's NAT, like xemu's. Its DNS server is Insignia's (46.101.64.175).

Some routers and internet providers answer every DNS question themselves, whichever server it was sent to. That sends the console to Microsoft's old servers, and the dashboard shows **Xbox Live not found**. To avoid that, XPSemu downloads Insignia's own list of server addresses from `insignia.live/dns_zones.json` each time it starts and answers those names itself, the way Insignia's insigniaDNS tool does. The last list is kept in `/data/xpsemu/insignia-dns.json`, so it works straight away on the next start.

</details>

<details open>
<summary><strong>&nbsp; The console's identity</strong></summary>
<br>

Insignia tells consoles apart by their serial number and hard disk key. Before Insignia support, every XPSemu console shared one hard disk key, and Insignia refuses sign-in with it.

The first time you start with **Xbox Live (Insignia)** turned on, XPSemu gives the console a new identity of its own: a new serial number, MAC address and hard disk key. The old identity is kept in `/data/xpsemu/hdd/eeprom-shared-hdkey.bin`.

> [!WARNING]
> Saves that a game locked to the console (signed with the old hard disk key) won't load with the new identity. To get them back, set **Connection** to **Off**, then copy `eeprom-shared-hdkey.bin` over `/data/xpsemu/hdd/eeprom.bin`. Turning Insignia on again after that creates another new identity, which you'd have to register with the Setup Assistant again.

</details>

<details open>
<summary><strong>&nbsp; Accounts in every game</strong></summary>
<br>

Xbox Live accounts live in the hard disk's config area. XPSemu keeps one config area for every game (`/data/xpsemu/hdd/config-area.bin`), so an account made in the dashboard or the Setup Assistant shows up in every game.

</details>

<details open>
<summary><strong>&nbsp; Game updates and patches</strong></summary>
<br>

Updates that a game downloads from Xbox Live go to `E:\TDATA\<title ID>\$u` and start in place of the disc's game, as on a real Xbox. XPSemu's widescreen and 60 FPS patches are made for the disc's version, so they're left off while an updated game runs.

</details>

---

## System link

**Settings > Network > Connection > System link** plays system link (LAN) games with other consoles on your local network instead.

---

## Troubleshooting

| You see | Try |
|---|---|
| The Setup Assistant says **Failed to connect to the server** | Check that **Connection** is **Xbox Live (Insignia)** and the PS5 is online. |
| The dashboard says **Xbox Live not found** | Start XPSemu again with the PS5 online, so it can download Insignia's server list. |
| **The serial number has already been taken** | This console was registered before it had its own identity. Run the Setup Assistant again and register as a new console. |
| A game doesn't list your account | Make the account in the dashboard or the Setup Assistant first, then start the game. |

### Logs for a bug report

Add this line to `/data/xpsemu/debug.txt` to log what the console connects to, including DNS names and answers and sign-in replies:

```
NC_NET=nettrace=1
```

`NC_NET=pcap=/data/xpsemu/net.pcap` writes every network frame to a capture file you can open in Wireshark. Remove the line when you're done.

Other settings in `settings.txt`: `net=` (0 Off, 1 Insignia, 2 System link) and `net_dns=` (another DNS server for the console, such as `46.101.64.175,129.80.250.17`).
