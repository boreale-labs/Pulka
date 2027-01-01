# Downloads

A game's page in the *Catalogue* adds its packages to the **Downloads**: its base game, its updates and its add-ons, each a package. They are installed one after the other. Each package is installed as it arrives, read from the server by signed ranges (the Lantern client's `Range` requests): nothing is written to the SD card first, so it takes no room beyond its install. A package fetched ahead (see below) is read from its file on the SD card, which the client checked against the server's size and SHA-256 as it was written, and which is deleted once the package is installed.

## The queue

Each game shows its packages, with their progress, their speed and the time left; the sidebar's **Downloads** shows how many are left and where they are, from any tab.

- Ⓐ on a game or a package: **Pause** or **Resume** it, **Try again**, or **Remove** it (what it installed so far is deleted).
- The queue's own actions: **Pause all**, **Resume all**, **Clear installed**.
- A package already on the console is not installed again.

## Where the time goes

Ⓐ on a package that downloads, or did since Pulka started: **Where the time goes** shows how it was shared between:

- **Receiving**: Pulka waits for bytes. The network and the server are behind it, and the console cannot tell one from the other.
- **Processing**: the console decrypts, decompresses and verifies.
- **Writing** to the SD card, or to the internal memory.

With them, whether the console is on Wi-Fi (and the strength of its signal) or on a cable, and the average speed. The time paused, or between two tries, is not counted.

After a minute and 200 MB, Pulka names what slows the download when it takes 70 % of the time or more; otherwise nothing stands out. What it deduces is said as *probably*: the Wi-Fi when its signal is weak, the server when most of the wait is for its answers. When the server itself says why its bytes come slowly (it limits the speed, it is sending to others too, it fetches the file from a slower place first), Pulka repeats that and deduces nothing. Pulka cannot see the band of the Wi-Fi, what a network adapter is capable of, nor the kind of SD card, so it says nothing of them. All of this stays on the console, unless you agree to share your download speed with the server it comes from ([Sharing with the server](servers.md#sharing-with-the-server)); the [log](troubleshooting.md) has the details of each download.

## Going faster

When something can be done about it, or when the server is behind it, one line says so by the running download: Ⓐ on it (in Horizon), or **Where the time goes** in the package's menu, says more.

| What Pulka sees | What it suggests |
| --- | --- |
| The server says it limits the speed | Nothing to do on the console; when the limit ends, if the server says |
| The server says others are downloading too, or that it fetches the file from a slower place | Later, or the next download of it |
| Wi-Fi, one bar or none | Move the console closer to the router |
| Wi-Fi, below its usual speed | Open Pulka over a game rather than from the Album (4 connections and not 2); else try the router's 5 GHz network |
| Wi-Fi, at its usual speed on a Switch 1 (6 MB/s and more) | A network cable, if you have one |
| Cable, about 11 MB/s | The adapter, the cable or the router seems limited to 100 Mb/s |
| The console decompresses, with *CPU boost while installing* turned off | Turn it on |
| Writing to the SD card, on a Switch 1 | An old or worn card is often the cause; a microSD Express card is no faster there |

For the rest, Pulka says what slows the download and suggests nothing. No message pops up. **Hide these tips**, on the details, takes the line away; *Preferences › Downloads › Tips to go faster* brings it back.

A server may also ask to come back later: Pulka waits as long as it asks, ten minutes at most, says how long is left, and goes on by itself.

The queue is kept on the SD card (`sd:/config/boreale/pulka/queue.json`). A download cut short (Pulka closed, the console turned off) is paused at the next start, and its install goes on from where it stopped once resumed.

## When a download stops

A connection lost or a server that cannot answer for now: Pulka tries again by itself three times, from where it stopped, then the package says why it failed and what to do:

| Says | What to do |
|---|---|
| connection lost, server unavailable | **Try again** once the server is back. A server with two addresses: **Use the server's other address**. |
| access refused | The user name or the password: **Edit the server**. |
| no longer on the server | The package was renamed or moved: **Look for it in the catalogue** finds it again. |
| server key not trusted | The server shows another key: forget the old one in its profile, then trust it again. See [Certificates](servers.md#certificates). |
| not enough free space | Free some space on the SD card, then **Try again**. |
| damaged package | A content of the package is not what it should be: the file on the server may be damaged. |

With several servers, another one that has the same file takes over first, from the byte where the download stopped. See [Several servers](servers.md#several-servers).

A server in maintenance is no failure: its downloads wait, say until when, and go on by themselves. See [A server in maintenance](servers.md#a-server-in-maintenance).

Neither is a server where many people download at once: the package waits for its turn, says its rank and about how long, and starts by itself. See [When a server is full](servers.md#when-a-server-is-full).

A content that is not signed by Nintendo stops its package: it may have been changed or damaged. **Install anyway** goes on, at your own risk.

## Install from a URL

*Help and about › Developer › Install from a URL* installs a package from an HTTPS address in the background: no dialog blocks the screen, the pill in the header shows *Installing name · 34 %* with the downloads' summary, and a toast tells when it is done or failed. Choose the same entry again to cancel it (nothing of it is left on the console). One install at a time: the downloads' queue waits for it, and it is refused while a download installs.

## Switch 2 Editions

A **Switch 2 Edition** is the Switch 2 version of a first Switch game. A server lists it under that game, not as another game: the Catalogue shows one cover, and the game's page has one line for the **Base game** and one for the **Switch 2 Edition**.

- **On a Switch 2**, choose the one to install on the game's page. *Install everything* takes the Switch 2 Edition when the server has it; the line *Base game* installs the first Switch game instead.
- **On a first Switch**, the edition is never offered: the console cannot run it. A first Switch is not shown what is made for a Switch 2 only: Switch 2 Editions and games, their updates and add-ons, NUP packages, and homebrew listed for the Switch 2 alone. What cannot be told stays.
- Once installed, the Library says *Switch 2 Edition* beside the game's version. The game's updates and add-ons are listed as before.

## Games for a launcher (NUP packages, and Switch games on a Switch 2)

A server can offer a game as a **NUP** package, the format the Switch 2 launchers read. Pulka never installs one: it **downloads it to the `/Games/` folder of the SD card**, and the launcher you installed (N Launcher, NX2 BreRun…) runs it.

- NUP packages are for a Switch 2 alone: a first Switch shows neither them nor their settings. A game the server offers both as a NUP and as an installable package is listed once, as the installable one.
- **Switch games on a Switch 2**: the console cannot install them, so Pulka places an NSP, NSZ, XCI or XCZ that needs nothing else in the same folder, as `<game> [<id>][v<version>].<format>`; an update or an add-on takes its game's name, which is how the launchers pair them. The file is kept as received when a launcher reads it. **NSZ and XCZ** that no launcher on the card reads: before downloading, Pulka offers to **convert** them to NSP or XCI, or to download them as they are. A converted file is downloaded and checked as usual, made over on the card (every content is checked against its SHA-256; no key is asked and no signature is changed), then the downloaded file is deleted. The card needs room for both at once, and the dialog says how much. A conversion cut short starts again from the downloaded file. A package that states a requirement stays unavailable. These launchers need your console's own keys, and most of them an installed Switch game to stand in for: that is their part, not Pulka's.
- What each launcher reads (from their sources, not tried on a console): nx2-flow reads NSP, XCI and NUP, and large files in numbered parts only; N Launcher reads NSP, XCI, NSZ and NUP, and large files as a folder of parts only; NX2 BreRun reads NSP, XCI, NSZ and NUP, in either form; SeedSwap reads those and XCZ, in either form. When no launcher on the card reads a format, Pulka says so before downloading.
- The file is written with a `.part` suffix (on the folder, for a folder of parts), checked against the server's SHA-256 as it arrives, read back from the card and checked again, then renamed: an interrupted download leaves nothing a launcher takes for a complete game, and goes on from where it stopped. A file of the same name that Pulka did not put there is never written over.
- A launcher may need as much free space again to prepare a game. *Remove from Games* on the game's page deletes what Pulka placed for that game, its update and add-ons included.
- A FAT32 card holds no file of 4 GiB or more. **Split large launcher files in parts** is on **Automatic** by default: Pulka asks the card once (it briefly sets a temporary file to 4 GiB, then removes it) and writes a larger package in parts on a FAT32 card (`….001`, `….002`…, or a folder `<name>.<format>` holding `00`, `01`…), as one file on an exFAT card. When the card cannot be told (less than about 4 GiB free), parts are used. Choose **Always in parts** or **Never (one file)** to force it. **Parts of large files for** says which form: on **Automatic** it follows the launchers on the card, and Pulka asks once when both nx2-flow and N Launcher are there.
- **Open in…** (on the game's page of a placed game, when Pulka was started from the Homebrew Menu) lists the launchers found on the card (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), closes Pulka and starts the one you pick. Only the launchers that read the game's files are listed. NX2 BreRun scans `/Games/` and `/nx2-flow/games/` and has no setting for another folder. nx2-flow and N Launcher each read one folder: when it is not the deposit folder, Pulka offers to set it (the `games=` line of `/nx2-flow/menu.cfg` or `/switch/n-launcher/menu.cfg`). The launcher then no longer lists the games of its former folder. Pulka moves and deletes no file, and a game nx2-flow prepared stops starting if you move its file. The other lines stay, a copy is kept once as `menu.cfg.pulka.bak` (put it back over `menu.cfg` to undo), and a file Pulka does not fully understand is left as it is: Pulka then says which folder to choose in the launcher. For SeedSwap, Pulka offers to add the deposit folder to `dump_dirs` in `config/seedswap/config.ini` when SeedSwap does not read it: the other lines stay as they are, a copy is kept as `config.ini.pulka.bak`, and nothing is written when the file is larger than the 4,096 bytes SeedSwap reads. SeedSwap reads the files directly in a folder, not in sub-folders. The entry is there only when one of these launchers is on the card. Another folder for the packages can be typed in *Preferences › Downloads › Folder for NUP packages › Another folder…*. **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), a fork of SeedSwap, reads the same formats; for it Pulka adds the deposit folder to `dump_dirs` in `config/kgi/config.ini` the same way.
- A newer version of the same game replaces the older files only once it is complete and checked. **Remove from Games** (on the game's page) deletes the files, never the launcher's saves.
- The list of what was placed is `sd:/config/boreale/pulka/placed.json`. Nothing is installed: the game is not in the console's own list.

## Save copies

*Preferences › Downloads › Save copies* keeps your games' saves on the SD card, in `sd:/config/boreale/pulka/saves/<title id>/`. **Copy all saves now** copies every game's save, for every user of the console; with **Copy the saves when Pulka opens** (off by default) it happens at each start, and **Copy the saves before an update** (on) covers the game about to be updated. A save that has not changed is not copied again, the last 10 copies of each user are kept, and `history.json` beside them says when each was made, whose it is, the game's version and a fingerprint of its contents. **Copies on the SD card** lists them by game with the room they take; a copy is put back from there or from the game's own menu. Copying only reads the saves; the data a game downloaded by itself (BCAT) is left out of the copy of everything.

**Putting a copy back.** The save in place is first copied to the card and that copy read back; only then is it replaced, and what was written is read back too. A larger save from another copy is made room for first. Should the console lose power or Pulka stop in the middle, Pulka says so the next time it opens and offers to put back the save from before, or to leave things as they are. Nothing is written until you choose.

### Coming from JKSV or Checkpoint

**Import JKSV and Checkpoint copies** adds the copies these apps left on the SD card to each game's copies, where **Restore a saved copy** finds them, marked with the app's name. Their files are only read: nothing of theirs is changed or deleted, and no save is written. The game and the profile come from what the app wrote: JKSV's own note in the copy, else the folder's name and a copy named as JKSV names it; for Checkpoint, the title id of the folder and the nickname after the date. A copy whose game or profile cannot be told, that cannot be read or that holds no file is left out and named. A second run adds nothing already there, and these copies are never counted among the 10 nor deleted.

### Sending them to a server

**Send to a server** (off by default) sends the copies to a server of yours, so that they are not only on the SD card. Pulka asks first, naming the server. They are encrypted on the console with a key from your **recovery phrase**, the same as for the [encrypted backups of Pulka](servers.md): the server cannot read them, but it sees the game, the date, the size and the console's name. From then on the newest copy of each game and user that the server does not have leaves after each copy, and the saves are copied each time Pulka opens. A send that stops resumes where it was. **Sync now** copies and sends at once; **Recovery phrase** shows the words again. It needs a server that takes encrypted saves and the right to saves on your account. A full account erases nothing: Pulka says so, and you delete old saves from the server's web page. Nothing is ever written into a save of the console. In a game's saves on the server, those sent this way are marked **Encrypted** and can only be deleted there.

## Settings

Under the queue, and in [`config.json`](config.md):

- The console never goes to sleep by itself while downloads run (nothing to set). *Preferences › Controllers and sleep › Keep the console awake* keeps it awake for as long as Pulka runs. With *Preferences › Controllers and sleep › Controller light* on, the HOME light of a right Joy-Con or a Pro Controller pulses while a download runs and blinks when one failed, until you open this screen; with *Haptic feedback* on, the controller vibrates when a download is done or fails.
- **Share homebrew with the network** (off by default): see [Servers › Homebrew](servers.md#homebrew).
- **Connections per download**, 1 to 8 (4 by default): how many pieces of a library server's package (2 to 8 MB each, by the speed your console really reaches and its free memory) are fetched at once. They are installed in order, as they arrive, and a piece cut short goes on from where it stopped. When the network or the server does not keep up, Pulka opens fewer connections, then comes back to your setting. Started from the Album, it opens two at most. An install from a URL and the download of a NUP package open as many, and go on over a single one when a request fails.
- **Fetch ahead**: while a package installs, the next one or two are fetched to the SD card, when it has room for them and their install; their install then starts from the file. Each takes its size twice on the SD card until it is installed (off by default).
- **Split large launcher files in parts** (Automatic by default) and **Parts of large files for**: see *Games for a launcher* above.

## Before the first install

Games installed this way need sys-patch or sigpatches to start. When Pulka finds neither on the console, it says so before installing and asks whether to go on.

Back to the [README](../README.md).
