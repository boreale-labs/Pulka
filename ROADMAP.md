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

Pulka is **coming soon**: there is no release to install yet. The same
three steps are on the [website](https://pulka.boreale.dev/?utm_source=github&utm_medium=readme)
(keep them in step with `ROADMAP` in `tools/build_site.py`).

- **Done**: the catalogue, the downloads and the copies of your saves, working in the
  [web simulator](https://pulka.boreale.dev/simulator/?utm_source=github&utm_medium=readme).
- **In progress**: checking them on a real console.
- **Next**: a first release you can install.

## Ongoing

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
