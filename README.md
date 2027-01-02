![Psio Plus, a new and open menu for the PSIO](site/img/en/banner.jpg)

<h1 align="center">Psio Plus</h1>

<p align="center"><b>English</b> · <a href="README.pt.md">Português</a></p>

<p align="center">A new and open menu for the PSIO, the cartridge that loads PlayStation 1 games from an SD card.<br>By <b>notth4tcold</b>, for the community.<br>In English, español, português and 日本語.</p>

<p align="center"><a href="https://psio-plus.notth4tcold.com"><b>psio-plus.notth4tcold.com</b></a>: install the menu and download covers from your browser</p>

<p align="center">
<img alt="Menu 1.0.34" src="https://img.shields.io/badge/menu-1.0.34-78aaff">
<img alt="Psio Plus Link 1.0.2" src="https://img.shields.io/badge/Link-1.0.2-5fd38a">
<img alt="PSIO firmware 2.8" src="https://img.shields.io/badge/PSIO-firmware%202.8-9aa5b8">
<img alt="GPL 3 license" src="https://img.shields.io/badge/license-GPL%203-ffc24a">
</p>

<p align="center"><img src="site/img/en/menu.gif" width="586" alt="The menu in use: list with covers, search, game details and options"></p>

<table>
<tr>
<td width="50%"><img src="site/img/en/lista.png" alt="Game list with cover"><br><b>List with covers</b><br>Fast with 10 games or 1000.</td>
<td width="50%"><img src="site/img/en/busca.png" alt="Search"><br><b>Search</b><br>Two letters and the list already gets shorter.</td>
</tr>
<tr>
<td><img src="site/img/en/detalhes.png" alt="Game details"><br><b>Game details</b><br>Region, discs and code, before you open it.</td>
<td><img src="site/img/en/opcoes.png" alt="Options"><br><b>Options that explain themselves</b><br>Each one says on screen what it does.</td>
</tr>
<tr>
<td><img src="site/img/en/abrindo.png" alt="Opening a game"><br><b>There and back</b><br>In Direct mode, L1+L2+R1+R2+Select+Start returns to the menu.</td>
<td><img src="site/img/en/carregando.png" alt="Loading screen"><br><b>Loads the covers first</b><br>Press any button to skip.</td>
</tr>
</table>

The games and covers in these pictures are made up.

> [!NOTE]
> It never erases or writes firmware on the PSIO. The only thing it writes to the cartridge is your options, and only after you confirm.
> Tested on a PlayStation Fat with a PSIO on firmware 2.8. Firmware 2.7 was tested only in the simulator.

## Getting started

1. Put the PSIO SD card in your computer.
2. Open [Card and covers](https://psio-plus.notth4tcold.com/cartao.html) in Chrome or Edge. It installs the menu, keeps the old one, and downloads the missing covers.
3. **Eject the card** before removing it, put it back in the PSIO and turn on the console.

To go back, the same page restores the old menu.

![The Card and covers page](site/img/en/cartao.jpg)

The page finds covers by the code of each game, and also takes your own images.

## Achievements on a real PS1

![An achievement popping up during Crash Bandicoot](site/img/conquista.jpg)

Psio Plus Link puts the console on your Wi-Fi and shows RetroAchievements while you play, with a notice and a sound.
The notice title is still in Portuguese for now ("CONQUISTA" means "achievement").
Everything is set up from the menu, in Options, Link:

<img src="site/img/en/link.png" width="480" alt="The Link screen, with Wi-Fi, account, notice and sound">

![Wiring: the PSXMemCard Gen2 in the console, connected by cable to the ESP32 board, and the board on a charger](site/img/en/ligacao.svg)

You need a PSXMemCard Gen2 and an ESP32-S3 N16R8 board. It is experimental. To build it, follow the
[Psio Plus Link page](https://psio-plus.notth4tcold.com/link.html). How it works inside: [esp32/](esp32/README.md) (in Portuguese).

## Four languages

<table>
<tr>
<td width="33%"><img src="site/img/opcoes.png" alt="Options in Portuguese"><br>Português</td>
<td width="33%"><img src="site/img/es/opcoes.png" alt="Options in Spanish"><br>Español</td>
<td width="33%"><img src="site/img/ja/opcoes.png" alt="Options in Japanese"><br>日本語</td>
</tr>
</table>

The menu asks for your language the first time; you can change it later in Options. The site follows your browser.
Found a bad translation? The texts are in [ferramentas/idiomas.txt](ferramentas/idiomas.txt) (menu) and [site/idiomas.txt](site/idiomas.txt) (site).
Corrections are very welcome.

## What the menu does

| Button in the list | Action |
|---|---|
| X / Start | open details / play right away |
| Square / Triangle | search / options |
| Circle | back to the root, or clear the search |
| Left/Right or L1/R1; L2/R2 | page; previous/next letter |

It also has: multi-disc (`MULTIDISC.LST`), wallpaper (`WALLPAPER.BMP` in the root, 320x240 to 320x256, 24-bit), LibCrypt,
CU2, a patch warning on PAL consoles, removed card detection, screen saver, sounds, the PS1 home screen and system information.

Options, with the same values and positions as the original menu: video, progressive scan, region, start mode, fastboot in games
and at power on, start animation, sound effects, vibration, color, confirm button, wallpaper, alphabetical order, screen saver
and screen position.

When you leave the options with something changed, the menu asks whether to save it to the PSIO. Only if you say yes does it send
command 0x24, the same one the original uses, and read it back to check. That is the only thing it writes.

Still missing from the original: music, other EXTDSP modes in Direct start, USB mode, the first-run wizard, changing the user
name, the opening video, and firmware updates (this one on purpose).

## Back to the menu from inside a game (IGR)

In Options, set **Start mode** to Direct and **Return to menu (IGR)** to Yes. In the game, hold L1+L2+R1+R2+Select+Start for half
a second. Anything not saved to the memory card is lost. It works on a console with firmware 2.8, in some games; others may not
accept it.

## Building and testing

The code comments and technical notes are in Portuguese. Questions in English are fine: open an
[issue](https://github.com/notth4tcold/psio-plus/issues).

<details>
<summary><b>Build</b></summary>

    ferramentas/preparar.sh   # once: downloads the build kit to sdk/
    ./gerar.py                # creates saida/MENU.SYS

It needs the original PSIO `MENU.SYS` in `base-menu/`, or `--original PATH`: the license sectors (0 to 15) are copied from it.
That area belongs to Sony; to share your version, publish the code, not the image.

</details>

<details>
<summary><b>Covers from the terminal</b></summary>

If you prefer the terminal, put an image in the folder of each game and run:

    ./capas.py                  # finds the card by itself
    ./capas.py /path/to/card    # if there is more than one

</details>

<details>
<summary><b>Test on the console</b></summary>

1. Preferably use another card, with 2 or 3 games in folders. If you use the same one, keep a copy of the original `MENU.SYS`.
2. Copy `saida/MENU.SYS` to the root. Do not leave `FIRMWARE.AFW`, `UPDATE.FPG` or `RECOVERY.BIN` on the card.
3. Eject the card, turn on the console and see how far it goes:

| What you see | What it means |
|---|---|
| The PSIO or Sony screen, without the menu | The cartridge did not accept or find the image, or the copy is incomplete |
| The list of games | The cartridge answers and the card is read |
| A cover when you open a game (24-bit BMP, 80x84, in its folder) | Files on the card are read |
| The game starts with X | Normal start, the same as the original menu |
| The game starts with Start mode on Direct | Direct start, without restarting the console |

If it hangs, tell us the last numbered line on screen. To undo it, put the original `MENU.SYS` back.

</details>

<details>
<summary><b>Test in the emulator</b></summary>

Open `saida/teste.cue` in DuckStation. Without a cartridge, press Start for the demo mode.

</details>

<details>
<summary><b>Host the site</b></summary>

With the menu already built and Docker installed:

    make            # builds the site and starts the container
    make status     # shows whether it is up
    make validate   # checks the configuration and the answer
    make logs
    make down       # takes it down

Run `make` again after changing a page or the menu. The container comes back by itself when the computer starts, as long as the
Docker service is enabled (`systemctl enable docker`). Port 8017 answers in https, for Cloudflare (Origin Rule to 8017, SSL mode
"Full"): put your address in `.env`, as in `SITE_HOST=psio.example.com`. Outside `localhost`, browsers only let a page write to
devices and open the card over https.

To just open it on your computer: `./gerar.py` and then `./esp32/instalar.py`.

</details>

<details>
<summary><b>Folders</b></summary>

| Where | What it is |
|---|---|
| `src/` | the menu, in C |
| `gerar.py` | builds and creates `saida/MENU.SYS` |
| `capas.py` | prepares the covers on the card; run it when you add games |
| `site/` | the pages: home, Psio Plus Link and card with covers; `esp32/instalar.py` puts them together in `saida/site/` |
| `esp32/` | the program of the ESP32 board |
| `ferramentas/` | build kit, fonts, buttons and menu translations |
| `simulador/` | an emulator adapted to play the part of the PSIO |
| `testes/` | checks the commands sent to the cartridge |
| `docs/` | [history](docs/historico.md), [technical notes](docs/tecnico.md) and design drawings |

Only on your computer, outside git: `base-menu/` (original menu and firmware), `analise-rea/`, `sdk/` and `saida/`, with older
versions in `saida/versoes/`.

</details>

## Credits

| Project | By | What we owe it |
|---|---|---|
| [sd2snes+](https://github.com/ludufre/sd2snes) | ludufre | the inspiration: it showed, on the Super Nintendo, what a community menu can be |
| [PS1 Link](https://github.com/hudsonbrendon/ps1-link) | Hudson Brendon | the base of Psio Plus Link: achievements on the PS1, and the PSXMemCard Gen2 program, which we use unchanged |
| [sd2psXtd](https://github.com/sd2psXtd/firmware) | the sd2psXtd team | the open memory card program PS1 Link was built on |
| [RetroAchievements](https://retroachievements.org) | the community | the achievements |
| [psx-covers](https://github.com/xlenore/psx-covers) | xlenore | the cover collection the site downloads from |
| [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) | Lameguy64 | the kit the menu is made with |
| [Mednafen](https://mednafen.github.io) | the Mednafen team | the emulator that became our simulator |
| [esptool-js](https://github.com/espressif/esptool-js) | Espressif | writes to the ESP32 board from the browser |

## License

Psio Plus is free software under the [GPL 3](LICENSE): use it, change it and share it, as long as the code of your version is
open too. Exceptions:

- `ferramentas/letras.txt` comes from Liberation Sans, and `letras-ja.txt` from Noto Sans CJK JP; both follow the
  [SIL OFL 1.1](ferramentas/letras-LICENSE.txt).
- `simulador/psio_sim.inc` follows the GPL 2 or later, the same as Mednafen.

The menu uses the [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) libraries, which have their own license.
An independent project, not affiliated with Sony or Cybdyn Systems. PlayStation and PSIO are trademarks of their owners.
