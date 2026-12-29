<p align="center"><img src="assets/logo.png" width="120" alt="Neodymium"></p>

<h1 align="center">ErbiumApollo</h1>

<p align="center"><strong>Neodymium game server &nbsp;·&nbsp; Fortnite Chapters 1–5 &nbsp;·&nbsp; Bots included</strong></p>

<p align="center">
  <img alt="C++" src="https://img.shields.io/badge/C%2B%2B-x64-00599C?style=for-the-badge&logo=cplusplus&logoColor=white">
  <img alt="Windows" src="https://img.shields.io/badge/Platform-Windows-007aff?style=for-the-badge">
  <img alt="GPL-3.0" src="https://img.shields.io/badge/License-GPL--3.0-2ea44f?style=for-the-badge">
</p>

<p align="center">
  <a href="https://github.com/delta1777/ErbiumApollo/releases/latest"><strong>📦 Get the DLL</strong></a> &nbsp;·&nbsp;
  <a href="#seasons">🗺️ Seasons</a> &nbsp;·&nbsp;
  <a href="#build">🛠️ Build</a> &nbsp;·&nbsp;
  <a href="https://discord.gg/ZbXbFVfKQy">💬 Discord</a>
</p>

---

ErbiumApollo is the game server behind Neodymium. One DLL hosts matches on many old Fortnite builds.

- **Bots that play the match.** They land, loot, build, fight, drive and run from the storm.
- **Real squads.** Bots follow you, revive you, collect your reboot card and bring you back at the van.
- **Season content.** Bosses, guards and reality augments in the seasons that had them.

## Seasons

| Chapter | Builds |
|:--|:--|
| 1 | 1.7.2 · 1.8.2 · 1.11 · 2.5 · 4.5 · 5.10 · 6.20 · 7.40 · 8.50 · 9.40 · 10.40 |
| 2 | 11.00 · 12.41 · 13.40 · 14.60 · 17.50 |
| 3 | 19.01 |
| 4 | 23.20 |
| 5 | 28.30 |

> [!NOTE]
> 28.30 is still slow and unfinished. Not every season has been retested with this release.

## Build

1. Install Visual Studio 2022 with **Desktop development with C++**.
2. Run `build.cmd`.
3. Take `out\ErbiumApollo.dll`.

> [!IMPORTANT]
> This is the game server only. It loads into your own copy of the game and needs a separate backend for login and profiles.
> The repository contains no game files.

## Credits

Based on [Erbium](https://github.com/plooshi/Erbium) by plooshi, released under [GPL-3.0](LICENSE).
Uses [MinHook](https://github.com/TsudaKageyu/minhook), [Dear ImGui](https://github.com/ocornut/imgui), [libcurl](https://curl.se) and [Memcury](https://github.com/kem0x/memcury).

### Disclaimer

ErbiumApollo is an unofficial community project. It is not affiliated with Epic Games and does not work with official servers.
It is provided as is, without warranty.
