# Security policy

## Reporting a vulnerability

Report privately through GitHub, from the repository's **Security** tab:
[Report a vulnerability](https://github.com/boreale-labs/Pulka/security/advisories/new).
That opens a private advisory visible only to you and the maintainer. Please do not open a
public issue: Pulka holds the addresses and credentials of servers people run at home.

Expect an acknowledgement within a few days. A confirmed report is fixed in a new release,
and the advisory is published once that release is out.

Include, if you can: the firmware and Atmosphère versions, the Pulka version, the kind
of server (and its software), what a person gains, and the smallest sequence
of steps that shows it.

## Supported versions

The latest release. Fixes are not backported. While no release is out, `main`.

## What is in scope

- **Credentials** — a server's password, token or address reaching a log, the diagnostic
  report, a backup or anything written in the clear on the SD card.
- **TLS** — a connection that skips certificate verification, or accepts another certificate
  than the one pinned for a local server; anything sent in plain HTTP or without TLS to a
  server or a broker the person did not accept.
- **What a server sends** — a malformed index, section, image or file making Pulka
  crash, write outside the folders it installs to, or install something other than what was
  chosen.
- **The encrypted backups** (*Preferences › Encrypted backups*) — a backup leaving without the
  user's agreement or readable by the server; a server's address, an access, a key or the
  recovery phrase reaching a backup, a log, the diagnostic report or an upload; a damaged or
  forged backup changing anything on the console.
- **Sharing with a server** (*Preferences › Sharing with the server*) — anything sent before the
  user's agreement, or after it was withdrawn; a serial number, a file's name, a user of the
  console or when somebody plays reaching the server.
- **Installs** — a package written to the wrong place, or a damaged package left installed
  after a failed or cancelled download.
- **Updates** — anything that makes Pulka trust an update that did not come from this
  repository's releases.

## What is not

- **The server itself.** Securing the library server, its accounts and the network it is on
  is its owner's part.
- **Physical access to the SD card.** Whoever can edit the card can already change
  Pulka's settings or replace the homebrew.
- **Custom firmware itself.** Pulka needs Atmosphère; a modded console can run any
  homebrew.
- **Content without the rights to it.** Pulka installs what its user owns. It does not
  support, and will not support, encrypted Tinfoil indexes, Tinfoil's authentication headers
  or any service that distributes games without the rights to do so.
- **Nintendo's software.** Behaviour of the console's system belongs with Nintendo. Pulka
  is not affiliated with Nintendo.
