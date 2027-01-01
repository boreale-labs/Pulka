# Roadmap

Where Pulka is going. Nothing here is a promise or a date: it is a list to
pick from. To propose something, open an
[issue](https://github.com/boreale-labs/Pulka/issues/new); to take something
on, say so in an issue first.

The main subjects are on the [public roadmap board](https://github.com/orgs/boreale-labs/projects/1/views/3): add a 👍
to a subject's issue to vote for it.

The goal: browse a library server you run yourself and install your own
backups and homebrew from it, on the console, with every package checked
against the SHA-256 the server announced. What a server offers is in
[docs/servers.md](docs/servers.md).

## Where it stands

Pulka is released: get it from the
[latest release](https://github.com/boreale-labs/Pulka/releases/latest). It
has the catalogue, the downloads and the copies of your saves, which you can
also try in the
[web simulator](https://pulka.boreale.dev/simulator/?utm_source=github&utm_medium=readme).

## Ongoing

- **Checks on real consoles**: parts of Pulka are not yet tried on one.
- **Translations by native speakers** of the 15 catalogues (see
  [Translating Pulka](docs/contributing/translating.md)).
- **Nintendo Switch 2**: work in progress, not supported yet.
- **New firmware**: each new firmware needs a check on a console.

## Not planned

| | Why |
|---|---|
| Encrypted Tinfoil indexes, Tinfoil's authentication headers | Pulka installs content you own, from a server you run |
| Any service that distributes games without the rights to do so | Same reason |
| Turning TLS verification off | Nothing is read or changed on the way; a server with a certificate of its own is trusted once, after you compare its key |
| Sending a hardware identifier of the console to a server | Pulka sends none |
