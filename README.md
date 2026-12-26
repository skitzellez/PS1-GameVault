<p align="center">
  <img src="https://raw.githubusercontent.com/skitzellez/xbox-game-vault/main/GameVault/art/logo-banner.png" alt="Game Vault" width="720">
</p>

<h3 align="center">DuckStation for Game Vault</h3>

<p align="center">
  <b>PlayStation games on your Xbox, with the controller.</b><br>
  A standalone PlayStation emulator for <a href="https://github.com/skitzellez/xbox-game-vault">Game Vault</a> on <b>Xbox Series X|S</b> in Dev Mode:
  pick a PlayStation game in Game Vault and it plays here, then you are back in Game Vault.
</p>

<!-- gv-buttons:start -->
<p align="center">
  <a href="https://github.com/skitzellez/PS1-GameVault/releases/latest"><img alt="DOWNLOAD PS1" src="https://img.shields.io/badge/DOWNLOAD-PS1-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://github.com/skitzellez/xbox-game-vault"><img alt="Get Game Vault" src="https://img.shields.io/badge/GET-Game%20Vault-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://discord.gg/RmhhWgguvw"><img alt="Join the Game Vault Discord" src="https://img.shields.io/badge/JOIN-Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white"></a>
  &nbsp;
  <a href="https://www.patreon.com/Skitzelles"><img alt="Support on Patreon" src="https://img.shields.io/badge/SUPPORT-Patreon-F96854?style=for-the-badge&logo=patreon&logoColor=white"></a>
</p>
<!-- gv-buttons:end -->

<p align="center">
  <img src="src/duckstation-uwp/Assets/SplashScreen.scale-200.png" alt="DuckStation for Game Vault" width="520">
</p>

## 🎮 What it is

DuckStation for Game Vault is built from [DuckStation](https://github.com/stenzek/duckstation) by Stenzek, using its code from up to
31 August 2024, which is GPL-3.0, through the Xbox port [DuckStation-UWP](https://github.com/izzy2fancy/duckstation-uwp).
Game Vault sends your PlayStation games to it by itself.

**No games or BIOS files are included.** Bring your own, and only play what you have the right to play.
Without a BIOS it starts games with the free [OpenBIOS](https://github.com/grumpycoders/pcsx-redux) from PCSX-Redux.

## ✨ What's different

| | |
|---|---|
| 🎯 **Starts from Game Vault** | Pick a PlayStation game in Game Vault and it starts here. Quit and you are back in Game Vault. |
| 💾 **Saves on your drive** | Memory cards and save states go in `Game Vault\saves\PS1` on your games drive, so they survive a reinstall. |
| 🌐 **Network games** | A game on your PC or NAS is copied to your drive the first time you play it. |
| 📋 **Quick menu** | Press View + Menu for the menu: save and load states, settings, and **Return to Game Vault** at the top. |
| 🧩 **Your BIOS or a free one** | Put a PlayStation BIOS from a console you own in `Game Vault\bios`. It is found by itself. |

## 1️⃣ 2️⃣ 3️⃣ How to play

| | |
|---|---|
| **1** | Install [Game Vault](https://github.com/skitzellez/xbox-game-vault). Its setup adds this app, or press RT in Game Vault to add it with your phone. |
| **2** | Optional: put a PlayStation BIOS from a console you own (for example `scph1001.bin`) in the `Game Vault\bios` folder on your games drive. |
| **3** | Put your PlayStation games (`.cue` + `.bin`, `.chd`, `.pbp`, `.m3u`, `.iso`) on the drive or a network share, open the **PLAYSTATION** shelf in Game Vault and press A. |

## 🕹️ Controls

| Controller | PlayStation pad |
|---|---|
| D-pad / Left stick | D-pad / Left stick |
| A / B / X / Y | Cross / Circle / Square / Triangle |
| LB / RB | L1 / R1 |
| LT / RT | L2 / R2 |
| View / Menu | Select / Start |
| Press View + Menu | The menu (Return to Game Vault is at the top) |
| Hold View + Menu | Quit, back to Game Vault |

## 📜 Credits and licence

- DuckStation: © Stenzek (Connor McLaughlin) and contributors. This app uses only the code released under GPL-3.0, up to 31 August 2024: see [LICENSE](LICENSE).
- Xbox port: [DuckStation-UWP](https://github.com/izzy2fancy/duckstation-uwp) by irixaligned and izzy2fancy, with USB and file fixes by hotnugs.
- OpenBIOS: from [PCSX-Redux](https://github.com/grumpycoders/pcsx-redux), MIT licence (`src/duckstation-uwp/gv/openbios-LICENSE.txt`).
- Orbitron font (tile art): SIL Open Font License (`src/duckstation-uwp/gv/Orbitron-OFL.txt`).
- The libraries in `dep/` keep their own licences.
- Game Vault changes: [Skitzelles](https://github.com/skitzellez), in `src/duckstation-uwp/` and the commits marked "GV".

This is a modified version of DuckStation, not made or supported by the DuckStation project. Please report problems with this app to Game Vault, not to them.
The original project's README is kept as [README.upstream.md](README.upstream.md).

<!-- gv-family:start -->
## 🎮 The Game Vault family

Game Vault is one launcher plus emulators built to work with it. **Install [Game Vault](https://github.com/skitzellez/xbox-game-vault) and its setup adds the emulators for you**; for anything it leaves out, press **RT** in Game Vault.

**Apps**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault](https://github.com/skitzellez/xbox-game-vault) | The launcher: plug in a USB drive, pick a game, play. | Xbox Series X&#124;S |
| [Game Vault for Android](https://github.com/skitzellez/game-vault-android) | The same game library for phones, tablets and Android TV (beta). | Android |
| Game Vault for iPhone | The Game Vault look on iPhone (early test, not out yet). | iPhone |

**Emulators built for Game Vault**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault · Xbox (xbased)](https://github.com/skitzellez/xbased-GameVault) | Original Xbox and Sega Chihiro arcade | Xbox Series X&#124;S |
| [xemu for Xbox Dev Mode](https://github.com/skitzellez/xemu-uwp) | Original Xbox (the backup for games that need it) | Xbox Series X&#124;S |
| [Xenia for Game Vault](https://github.com/skitzellez/Xenia-GameVault) | Xbox 360 | Xbox Series X&#124;S |
| [**DuckStation for Game Vault**](https://github.com/skitzellez/PS1-GameVault) 📍 *you are here* | PlayStation | Xbox Series X&#124;S |
| [XBSX2 for Game Vault](https://github.com/skitzellez/XBSX2-GameVault) | PlayStation 2 | Xbox Series X&#124;S |
| [RPCS3 for Game Vault](https://github.com/skitzellez/RPCS3-GameVault) | PlayStation 3 (early) | Xbox Series X&#124;S |
| [PPSSPP for Game Vault](https://github.com/skitzellez/PPSSPP-GameVault) | PSP | Xbox Series X&#124;S |
| [Game Vault · PS Vita](https://github.com/skitzellez/Vita-GameVault) | PlayStation Vita (early) | Xbox Series X&#124;S |
| [Dolphin for Game Vault](https://github.com/skitzellez/Dolphin-GameVault) | GameCube, Wii and Triforce arcade | Xbox Series X&#124;S |
| [Game Vault · Wii U (Cemu)](https://github.com/skitzellez/Cemu-GameVault) | Wii U | Xbox Series X&#124;S |
| [Game Vault · Azahar](https://github.com/skitzellez/Azahar-GameVault) | Nintendo 3DS | Xbox Series X&#124;S |
| [Game Vault · Ymir](https://github.com/skitzellez/Ymir-GameVault) | Sega Saturn | Xbox Series X&#124;S |
| [Flycast for Game Vault](https://github.com/skitzellez/Flycast-GameVault) | Dreamcast, and NAOMI, NAOMI 2 and Atomiswave arcade | Xbox Series X&#124;S |
| [RetroArch for Game Vault](https://github.com/skitzellez/RetroArch-GameVault) | Classic consoles, handhelds, computers and arcade (180+ systems) | Xbox Series X&#124;S, Android |
| [Supermodel for Game Vault](https://github.com/skitzellez/Supermodel-GameVault) | Sega Model 3 arcade (inside RetroArch) | Xbox Series X&#124;S |
| [Gambatte for Game Vault](https://github.com/skitzellez/Gambatte-GameVault) | Game Boy link cable in online rooms (inside RetroArch) | Xbox Series X&#124;S, Android |
| [Game Vault · Ikemen GO](https://github.com/skitzellez/IkemenGO-GameVault) | MUGEN fighting games | Xbox Series X&#124;S |
| [Game Vault · OpenBOR](https://github.com/skitzellez/OpenBOR-GameVault) | OpenBOR beat 'em up games | Xbox Series X&#124;S |
| [Game Vault · Visual Pinball](https://github.com/skitzellez/VPinball-GameVault) | Pinball tables | Xbox Series X&#124;S |
| [Game Vault · Flash](https://github.com/skitzellez/Flash-GameVault) | Flash games | Xbox Series X&#124;S |
| [Game Vault · Arcade](https://github.com/skitzellez/Arcade-GameVault) | Windows arcade games (early) | Xbox Series X&#124;S |
| [X1 BOX for Game Vault](https://github.com/skitzellez/x1box-gamevault) | Original Xbox | Android |

**Extras**

| Project | What it is | Runs on |
|---|---|---|
| [gamevault.fyi](https://gamevault.fyi) | The Game Vault website, with a page for every system | Any browser |
| [Install guide](https://gamevault.fyi/guide/) | From a new Xbox to your first game, step by step | Any browser |
| [Compatibility list](https://skitzellez.github.io/game-vault-compatibility/) | How games run, from real player reports | Any browser |
| [Free games](https://github.com/skitzellez/game-vault-free-games) | Freeware and shareware for the FREE GAMES tab | Game Vault |
| [Game Vault · Web](https://github.com/skitzellez/Web-GameVault) | Websites from the WEB menu, with the controller | Xbox Series X&#124;S |
| [Game Vault · Java](https://github.com/skitzellez/Java-GameVault) | Java phone games, and Old School RuneScape through RuneLite (beta) | Xbox Series X&#124;S |
| [Visual Pinball for Xbox](https://github.com/skitzellez/VisualPinball-Xbox) | Visual Pinball X as its own app, without Game Vault | Xbox Series X&#124;S |
| [Fallout 1in2 for Xbox](https://github.com/skitzellez/Fallout1in2-Xbox) | The original Fallout, made for the controller | Xbox Series X&#124;S |
| [Game Vault updates](https://github.com/skitzellez/game-vault-updates) | Data Game Vault reads when it starts | Game Vault |

**💬 Help, news and bug reports:** [gamevault.fyi](https://gamevault.fyi), the [Game Vault Discord](https://discord.gg/RmhhWgguvw) (or this repo's Issues).
Please don't take problems with these builds to the original emulator teams: they don't make or support them.
<!-- gv-family:end -->

## ❤️ Support

Game Vault and its emulators are free and stay free. If you'd like to help, you can support it on **[Patreon](https://www.patreon.com/Skitzelles)**. ❤️
