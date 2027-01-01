<div align="center">

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/banner-light.webp">
  <img src=".github/readme/banner-dark.webp" alt="Pulka: client for a self-hosted game library, on the Nintendo Switch" width="760">
</picture>

</div>

# Pulka

A Nintendo Switch homebrew that browses a library server you run yourself and installs **your own backups and homebrew** from it. It speaks [Lantern](https://lantern.boreale.dev/?utm_source=github&utm_medium=readme), an open protocol, and checks each package against the SHA-256 the server announced.

A server of another kind (AeroFoil, Ownfoil, RomM, a Tinfoil shop) needs a bridge: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

[![release](https://img.shields.io/github/v/release/boreale-labs/Pulka)](https://github.com/boreale-labs/Pulka/releases/latest)
[![build](https://github.com/boreale-labs/Pulka/actions/workflows/build.yml/badge.svg)](https://github.com/boreale-labs/Pulka/actions/workflows/build.yml)
[![license: GPLv3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)

[Documentation](https://pulka.boreale.dev/?utm_source=github&utm_medium=readme) · [Simulator in the browser](https://pulka.boreale.dev/simulator/?utm_source=github&utm_medium=readme) · [Roadmap](ROADMAP.md)

> [!WARNING]
> Custom firmware, at your own risk. Not every part of Pulka has been tried on every console.

> [!IMPORTANT]
> Pulka installs content you own. It does not support, and will not support, encrypted Tinfoil indexes, Tinfoil's authentication headers or any service that distributes games without the rights to do so.

## Requirements

- A Nintendo Switch running **Atmosphère**, with [sys-patch](https://github.com/impeeza/sys-patch) or sigpatches for the installed games to start.
- A Lantern server on your network or reachable over HTTPS (plain HTTP on your own network only, after a warning): [lantern-bridge](https://github.com/boreale-labs/lantern-bridge), or one made with [lantern-sdk](https://github.com/boreale-labs/lantern-sdk).
- `make switch2` compiles a Switch 2 build. It is not supported yet.

## Install

Download `pulka.zip` from the [latest release](https://github.com/boreale-labs/Pulka/releases/latest), extract it to the root of the SD card, then open Pulka from the homebrew menu. [Getting started](https://pulka.boreale.dev/docs/getting-started/?utm_source=github&utm_medium=readme) walks through the first server.

## Features

- **Catalogue**: the games of your servers, all together with each game once or server by server, with search, covers and a page per game. A server is found on the network or added by hand, then signed in to with a phone or an invitation code.
- **Several servers**, up to 16: a download goes on from another server that has the very same file (same SHA-256), at the byte where it stopped; two that both list the pieces of a file of 100 MB or more send it at once, kept only when that is at least a fifth faster. A server can name a second one of yours, added after one question.
- **Mirrors**: files read first from the machines the server names. When the server does not answer, its games stay listed and come from its mirrors until the permit it gave ends. [How each of these works](docs/servers.md#several-servers).
- **Between consoles**, off until turned on and not yet tried on a console: with the server's permit, a console gives a game it installed to another, over the local network when the server no longer answers, or by radio with no router. [How it works](docs/servers.md#several-servers).
- **Downloads**: a queue that pauses and resumes, and waits for its turn by itself when a server is full. NSP, NSZ, XCI and XCZ, installed as they arrive and checked on the way; an install that fails is undone.
- **Library**: the installed games, the updates and add-ons they lack. Lists exported as CSV, JSON, XLSX or PDF.
- **Homebrew**: installed to the SD card from the server, from [Bivouac](https://github.com/boreale-labs/Bivouac) or from any source in its [open format](docs/homebrew-sources.md), each file checked against the SHA-256 announced and shown with a grade out of five and what to know before installing it; with the build made for the console, Switch 1 or Switch 2.
- **Games for a Switch 2 launcher**: NUP packages, and your Switch games on a Switch 2, downloaded to the SD card folder your launcher reads, in parts on a FAT32 card, never installed.
- **Server services**, when it has them: cheats, copies of your saves, requests for a game, messages, encrypted backups of Pulka's settings. A server's page turns the backups and the saves on and off, and each family of what it offers.
- **Security**: HTTPS only, a certificate trusted after you compare its key, credentials sealed on the SD card, the serial number never sent.
- **Other apps**: *Apps and companions* lists what works with Pulka, ours and other authors', and *Linked apps* is where you allow another homebrew to use the console's link to your broker, behind PlayGuard's parental code when it is installed. Not yet tried on a console.
- **Offline names and icons**, from a title database kept on the SD card.
- 15 languages, light and dark, three looks (Boréale, Horizon, the console's own), [theme files](docs/themes.md).

[Getting started](https://pulka.boreale.dev/docs/getting-started/?utm_source=github&utm_medium=readme) · [library servers](https://pulka.boreale.dev/docs/servers/?utm_source=github&utm_medium=readme) · [troubleshooting](https://pulka.boreale.dev/docs/troubleshooting/?utm_source=github&utm_medium=readme) · [Home Assistant](docs/home-assistant.md)

## Screenshots

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/home-light.webp">
  <img src=".github/readme/home-dark.webp" alt="Home: the game chosen, its picture as the sky, the other games of the list on the shore" width="100%">
</picture>

<table>
<tr>
<td width="33%">

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/game-light.webp">
  <img src=".github/readme/game-dark.webp" alt="A game's page: its base game, update and add-ons, and the room they take" width="100%">
</picture>

</td>
<td width="33%">

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/catalogue-light.webp">
  <img src=".github/readme/catalogue-dark.webp" alt="Catalogue: the games of the servers, and what the console has or lacks of the chosen one" width="100%">
</picture>

</td>
<td width="33%">

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/downloads-light.webp">
  <img src=".github/readme/downloads-dark.webp" alt="Downloads: the queue, and a sled pulled along the shore as far as the download has gone" width="100%">
</picture>

</td>
</tr>
</table>

<sub>From left to right: a game's page, the Catalogue, the downloads. The Horizon look, with the demo's made-up games.</sub>

## Known limits

- Two servers at once, mirrors, a server that is off and the second server have run in the simulator and the host tests only, not yet on a console. No speed is published: the only figures are simulated.
- Two servers at once gain nothing when the console's Wi-Fi or the SD card is what limits the download, nor for a file of which no server lists the pieces.
- While a server is off, a file of more than 16 MB whose pieces it does not list waits for it.

## Build

```sh
git clone --recursive https://github.com/boreale-labs/Pulka && cd Pulka
make test        # host tests: gcc, g++, cmake, zlib and mbedTLS headers
make desktop     # the UI against a simulated console and a demo server: X11, Wayland and D-Bus dev packages, Playwright
make web         # the same simulator for a browser: Emscripten
make             # pulka.nro: devkitPro's switch-dev
make dist        # pulka.zip, laid out for the SD card
```

[Every target and what it needs](docs/contributing/build.md) · [simulator variables](docs/contributing/simulator.md) · [tests and CI](docs/contributing/tests.md)

## How it is built

| Path | |
|---|---|
| `source/install/` | the install formats (PFS0, HFS0, NCA, NCZ, CNMT) and the install transaction: plain C++, host-tested and fuzzed |
| `source/download/`, `source/library/` | the downloads' queue, the catalogue, search and suggestions (no UI) |
| `source/lantern_app/` | what Pulka does with a Lantern server, over the SDK |
| `source/action/` | the flows behind the screens |
| `source/activity/`, `source/tab/`, `source/view/` | screens, in C++ and XML |
| `source/core/`, `source/sim/` | the C layer over libnx, and its simulated console for the desktop and web builds |
| `library/` | submodules: [Aurore](https://github.com/boreale-labs/Aurore) (UI), [boreale-kit](https://github.com/boreale-labs/boreale-kit) (shared screens), [boreale-link](https://github.com/boreale-labs/boreale-link) (MQTT, TLS, agent), [lantern-sdk](https://github.com/boreale-labs/lantern-sdk) |

[Code layout](docs/contributing/layout.md) · [file formats](docs/contributing/formats.md) · [`config.json`](docs/config.md)

## Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) · [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md) · [Code of conduct](CODE_OF_CONDUCT.md) · [Security](SECURITY.md)

## How it's made

[![Human-led, AI-assisted](https://raw.githubusercontent.com/boreale-labs/boreale/main/branding/badge-ai.svg)](https://boreale.dev/how/?utm_source=github&utm_medium=readme)

Pulka is built by [JigSawFr](https://github.com/JigSawFr), a full-stack
engineer who has shipped production software for years, with AI coding
assistants as part of the toolbox.

- **I decide**: architecture, scope, what ships and what doesn't.
- **AI helps write**: first drafts of code and tests, docs, and the translations.
- **I review everything**: every change is read, tested (on a real console when it touches
  the console) and signed before it reaches `main`.

Nothing in the app calls an AI service. More on [boreale.dev](https://boreale.dev/how/?utm_source=github&utm_medium=readme).

## License and credits

**GPLv3**, see [`LICENSE`](LICENSE). Maintained by [JigSawFr](https://github.com/JigSawFr), part of [Boréale](https://boreale.dev/?utm_source=github&utm_medium=readme) with [PlayGuard](https://github.com/boreale-labs/PlayGuard) and [Aurore](https://github.com/boreale-labs/Aurore).

Called PlayShelf until December 2026. A pulka is the low sled pulled over the snow in the Nordic countries.

<sub>Pulka is not affiliated with or endorsed by Nintendo. Nintendo Switch is a trademark of Nintendo.</sub>
