# Library servers

Pulka installs from a library server you run yourself, on a computer or a NAS, that speaks [Lantern](https://lantern.boreale.dev): it reads the server's catalogue, then downloads the packages from it, each one checked against the size and the SHA-256 the server announced. Up to 16 servers can be kept, each with its own address.

Lantern is the only protocol Pulka speaks. A server that speaks another one (AeroFoil, Ownfoil, a JSON index, Tinfoil's) needs a bridge that serves it as Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

Pulka never sends the console's serial number to a server, and says nothing of what is on the console unless you agree (*Sharing with the server*, below).

## Adding a server

**Connections › Lantern servers** lists them, each with its state, and is where one is added, signed in to, renamed, moved or removed. The same screen is in PlayGuard: the servers are every Boréale app's. **Add a server**, on *Home* and in the *Catalogue* while there is none yet, and **Manage this server**, on the *Catalogue*'s **Server** pill, lead there too.

To add one:

- **Find on this network** sends a discovery request on the console's network (UDP port 47115) and lists the Lantern servers that answer.
- **Type its address**: the server's address. `https://`, on your network or over the Internet; `http://` for a server of your local network only, [without encryption](#without-encryption).

Pulka then signs in to it. A server's own page holds the rest:

- what Pulka has there: **My account**, **Games sent here**, **Your account's wishlist** and **About this server**, each shown when the server has it;
- [**Services**](#services): what is turned on or off with this server;
- **Sign in**, or **Sign in again**;
- **Name**, as the Catalogue shows it;
- **Addresses**: **On this network** and **Over the Internet**, one of them at least, and **Which address**: **Automatic** uses the network's when the server answers there, else the Internet one; or always one of them;
- **Place in the list** and **Also download elsewhere**, with two servers or more;
- **Remove this server**, from every Boréale app of the console.

## Without encryption

A Lantern server in `http://` is accepted on the local network only, never on the Internet, and only once you agreed: *Refuse*, *This time* or *Always for this server*. Its card then says *Not encrypted*, and its page lets you withdraw the agreement. A server paired in `https://` is never called in `http://`, and discovery and invitations stay in `https://`. Whoever is on your network can then read what passes, the pairing code included, and change what the console downloads and installs: compare the key shown on the console with the one the server shows when you approve it.

An MQTT broker without TLS needs your agreement too: its password goes unencrypted, and whoever reads it can send orders. When the broker is on the Internet, each order is confirmed on the console. The agent must be up to date for that; Pulka says when it is too old.

## Several servers

With two servers or more, the *Catalogue*'s **Server** pill also says what is shown, and Pulka keeps the choice from one run to the next:

- **Every server**: one catalogue for them all. A game that several servers have shows once, with the updates and add-ons of each of them, and each package comes from a server that has it. The panel beside the covers names the servers that have the game and what each one holds, and says when it is the very same file.
- **By server**: a row of covers for each server, with how many games it has and whether it was reached on this network or over the Internet. **See all**, at the end of a row, shows that server alone.
- **One server**, by its name: its games only, with its sections, its messages and its services.

A game's name, picture, description and rating come from the first server that has them, and the next ones fill in what it lacks. **Place in the list**, on a server's page, changes that order; it does not choose where a game is downloaded from. A server that does not answer holds nothing up: the games of the others are there, and the pill, or its row, says why its own are missing and lets you try again. **Requests** goes to the server you choose, and Pulka first tells you when another of your servers already has the game. No server is told that you have another one, and each only ever receives its own access.

**When a server fails during a download**, Pulka goes on from another one that has the very same file, at the byte where it stopped: nothing is downloaded twice. What comes from each is checked against the game's own fingerprints, and a part that does not match is taken again from one server alone. When no other server has that file, another package of the same version is used, and what is already installed stays. The running download, then its menu, say who went away and what came from whom. *Also download elsewhere*, turned off on a server's page, keeps it out of this.

**When two of your servers have the same big file** (100 MB or more) and list its pieces, both can send it at once. Pulka starts with one, measures it, then tries the other beside it: each connection takes its next piece from the server that would bring it first, and the number of connections stays the one you chose. The second server is kept only when the download becomes at least a fifth faster; otherwise it is left alone, so two are never slower than one. If it goes silent, asks to come back later or sends a wrong piece, the first server goes on by itself. Each server only sees its own access. The running download says who sends it. There is nothing to set: *Also download elsewhere*, turned off for a server, keeps it out of this too.

**When a server names another of yours**, a second one with the same accounts (SPEC § 26), Pulka asks once whether to add it too, with its name, its address and the server that names it: right after you pair the first one, or from the bell. Nothing is typed again: the first server vouches for this console, and Pulka gives the other one nothing before checking that it is the one named. Once added, it is a server like the others, so your games go on from there when the first is down. If you say no, it is not asked again: **Servers not added**, under the list in *Connections › Lantern servers*, lists it and adds it if you change your mind. If it moves, Pulka takes its new address by itself when it proves that it is the same server, and asks you otherwise.

**When a server has mirrors**, copies of its files on other machines that it names with each file (SPEC § 19.7), Pulka reads from them first, the one the server recommends before the others, moves to another when one slows down, and comes back to the server for what none of them gives. A mirror never sees your access to the server. When the server lists the fingerprint of each piece of a file (SPEC § 22.1), Pulka checks every piece before it installs or writes it, whoever sent it: one that does not match is asked for elsewhere, alone. The package's menu, in the *Downloads*, says how much came through the mirrors. While the server has your console wait for its turn, a file its mirrors hold comes from them meanwhile, and your place is kept for the others.

**When the server doesn't answer** (switched off, or its connection cut), Pulka can carry on with its mirrors if the server allows it (SPEC § 27). While it answers, it gives this console a permit, valid until a date it chooses and renewed as time goes by, which opens the files your account may have. Pulka keeps it with the catalogue. When the server falls silent, a download in progress goes on from its mirrors at the point it had reached, the *Catalogue* shows the server's games as last seen and says so, and Pulka goes back to the server as soon as it answers. Your access is never sent to a mirror, and everything received is checked. A server in maintenance, or one that refuses this console, isn't bypassed. *Connections › When a server doesn't answer* turns this off, and says for each server until when it is possible. A file of more than 16 MB whose pieces the server doesn't list waits for the server.

**From a console nearby.** A server may also let its consoles give each other the games they installed (SPEC § 27.4). *Connections › When a server doesn't answer › Give my installed games* makes this console one that gives: to the consoles of your account, or to all the server's. Pulka reads the installed game again and hands it out as the server had it, each piece checked before it leaves: only on your local network, only while Pulka is open, only to a console that shows the server's permit, and not under 20% of battery unless it is charging. *Take from consoles nearby* makes this console ask them for what the server no longer gives; only a console holding a card signed by the server is asked, and everything received is checked. Both are off until you turn them on. Games installed before this version, and those the console can't put back together exactly (compressed packages, most game card images), aren't given.

**With no router at all.** *Direct link, without a router* (off until you turn it on) adds *Link two consoles* on the same screen. Press *Give games* on one console and *Get games* on the other, side by side: they link by radio, show the same code, and the one that gets takes what waits in its downloads from the one that gives. Put the games in the downloads first: the catalogue stays shown without the server. The same rights apply as from a console nearby, and each piece is checked. Both leave their Wi-Fi while linked and go back to it afterwards. It never opens where the parental controls restrict communication with others. Not tried on consoles yet.

| Two servers at once | Server off, from its mirrors |
|---|---|
| ![Two servers at once](../images/screenshots/together.png) | ![Server off, from its mirrors](../images/screenshots/away.png) |

| When a server doesn't answer | Link two consoles |
|---|---|
| ![When a server doesn't answer](../images/screenshots/nearby.png) | ![Link two consoles](../images/screenshots/link.png) |

## Pairing

A server lets a console in once a person has agreed on the server's side:

1. Pulka shows a QR code, the server's address and a code, with the fingerprint of the server's key when its certificate is its own.
2. Scan the QR code with a phone, or open the address and enter the code there. Sign in, check that the code (and the key) is the same on both screens, then let this console in.
3. Pulka is told, and keeps what the server gave it: a token, bound to a key this console made for this server only. Every request is signed with that key, so a copy of the token alone opens nothing.

**Name of this console**, on the same screen, is how the server lists it: change it there before you approve. No password is ever typed on the console.

**I have an invitation code** does without the phone: enter the code given to you by the person who runs the server. When the server has a certificate of its own, compare the key shown with theirs first: the invitation is sent only to the server that has that key.

The token and the key are kept in `sd:/config/boreale/lantern.json`, sealed for this console (encrypted and authenticated with keys derived from the console's own): a copy of the SD card opens nothing elsewhere. *Sign out*, in *My account*, asks the server to withdraw this console's access, then erases them whatever it answers; deleting the server or changing its address does the same. When the server cannot be reached, Pulka says so: this console stays in its list of devices until you remove it there.

**Session closed.** When the server no longer accepts this console (it was removed from the list of devices there, for example), Pulka says that your session was closed and offers to sign in again. Your server's name, addresses and settings stay.

## Your account on the server

**My account**, on the *Catalogue*'s **Server** pill when the server has accounts, or on the server's page, shows what the server says of you: your name there and what you may do, your devices and your recent activity, which you can clear. The server's own account page opens on your phone with a QR code, and **Sign out** is there too. **About this server**, on the server's page, shows the server's address, its software, its key and what it says of itself. **Synchronise**, there, reads this server's catalogue and messages again and sends it what is due: what you agreed to share and the backup of the day.

**Messages**, on the same pill when the server takes them, is where you write to the people who run it and read their answers and announcements. The bell says when some wait to be read. A message may come with a picture and up to three buttons: a game or a homebrew of the server, a screen of Pulka, an answer to send, a link shown as a QR code. Nothing opens until you press one, no button installs anything by itself, and one Pulka has nothing for is left out. Pulka looks for new messages as it starts, then every five minutes, and every 45 seconds while their screen is open. One may also show as a brief notice or as a banner at the top of *Home*, or on the whole screen as Pulka starts once you allow it for that server; never over another screen or a game, nor while something is being installed. *Message settings*, in their screen, decides all of it server by server, for all the Boréale apps, and the server only learns which ones you saw if you agree. A message that could not be sent stays on the screen with the reason, to be sent again or changed; removing one takes it out of your view only. When this console may not read them yet, the bell and the screen offer **Sign in again**. *My account* is also in *Connections*, once signed in.

**Signed in before.** At sign-in, Pulka asks the server for the catalogue, the cheats, the saves, the requests, the account and the messages; the server gives what it has and what you agree to. Pulka also asks for the right to keep its own encrypted backups there (below). An access gains no right afterwards. A console that signed in before Pulka asked for the account keeps working as before, and the bell offers **Sign in again** to see the account; if you leave it, nothing else changes. Once it has signed in again, its old access is withdrawn from the server. The same goes for the backups: a console that signed in before Pulka asked for them signs in again once.

## A suspended access

The person who runs a server can suspend a console's access. Pulka's screens of that server then say so, with what is closed meanwhile and whom to ask, and offer no new sign-in, which would change nothing. It goes away by itself once lifted. A sign-in code on screen is kept while it lives: leaving the screen and opening it again shows the same one.

When they said why and until when, the screens say that too, and their messages stay open, to read and answer, if the server keeps them open. The console keeps its device key for a server after signing out, and sends it again when pairing again, so that a suspension is not lifted that way.

## Services

A server's page lists what it can do with this console, each line saying **On**, **Off**, **Proposed by the server** or **Required**:

- **Encrypted backups**: [Pulka's own](#encrypted-backups-of-pulka). Only one server at a time keeps them: turning them on elsewhere moves them there.
- **Game saves**: the saves you send to that server. Pulka asks once, naming the server, before the first save leaves. Once on, **Manage** sends [the copies by themselves](downloads.md) and opens the saves the server keeps; **Turn off** stops sending any. A server may take no new saves: those it has stay within reach.
- **Sharing with the server**: [what you agreed to tell it](#sharing-with-the-server).
- **Messages**: what the server may be told of the messages you saw. The messages themselves are read from **My account**.

A server can require the backups or the saves: it says so before asking for a sign-in code, and a console already connected is never blocked. Turning off a service you accepted as required warns first: Pulka then no longer uses that server until it is on again.

The same page has a switch for each family the server offers: **Games**, **Game details and images**, **Homebrew**, **Cheats**, **Game requests**, **Games left for this console**, **Wishes and follows**, **Rankings**, **Mirrors and consoles nearby**, **Going on without the server** and **Companion servers**. All are on to start with. Turned off, Pulka neither asks the server for it nor shows it, and erases nothing kept on the card. Turning off **Games left for this console** also tells the server to send none. With a server that keeps no game library, the *Catalogue* says so instead of showing an empty list.

## Encrypted backups of Pulka

When the server offers it and the people who run it turned it on, **Encrypted backups** (*Connections*, or *Services* on the server's page) keeps a copy of Pulka there: its settings, your wishlist and the games you do not want suggested. It is encrypted on the console before it leaves, so the server cannot read it. Never in it: your servers and their accesses, a key, or the addresses you typed (title databases, time servers).

The first time, Pulka asks for your agreement and shows a **recovery phrase** to write on paper; three of its groups are asked for again. Without it, and without a console that still holds it, nobody can open these backups. It is the same one for all the Boréale homebrews of the console: with PlayGuard's already there, nothing new is written down. Then one leaves a day at most, when Pulka starts and something changed, or at once with *Back up now*. One the server refuses is told in the bell.

The screen shows the largest backup the server takes and how many it keeps for each console. While one is being sent, it shows its step, what has left the console and what it holds (the settings, the wishlist, the games not to suggest, each with its size). You can leave the screen: the sending goes on as long as Pulka stays open, and no second one is started. With the agent installed (Switch 1), a backup still going out when Pulka is closed is finished by the agent, and the screen says so when you can close it. One that could not go waits on *My backups*, with *Send it now*; the next start says whether the agent sent it, and it gives up after three days. This needs a server whose certificate a public authority vouches for, not one whose key was pinned. *See what it holds*, on a backup already there, lists the same for that one.

*What my backups hold*, on that screen, chooses what goes in: the settings, the wishlist, the games not to suggest (all three at first, one at least). A list with nothing in it is left out. When a part you chose cannot be read, no backup is sent and the bell says so, so that short ones never push out whole ones. Restoring changes only what the backup holds; the rest stays as it is on the console. A server may ask to be told which kinds of data a backup holds, with Pulka's version, never their content: it is told only if you say yes, and a server that requires it takes no new backup without.

Restoring one replaces Pulka's settings, the wishlist and the games not to suggest; the servers stay as they are. A backup that does not open whole, or that a newer Pulka made, changes nothing. On another console, the recovery phrase opens them. *Stop the backups* asks whether to keep or erase those on the server. When the backup holds two kinds of data or more, restoring it first asks which to put back, and only those are downloaded.

## Sharing with the server

When the people who run the server ask what your console has, one screen says it once you are signed in, or as Pulka starts: what the console would send, what the server does with it and for how long, then **Turn it all on**, **Choose** or **No thanks**. Nothing leaves before you agree, and nothing is proposed by a server that does not ask. Pulka can say the system (its version, the console's model, Atmosphère and the Boréale agent), the games, updates and add-ons installed and their versions, the homebrew on the SD card by the name and version it gives itself, and which messages you saw. When the server asks for it, Pulka can also say how fast your downloads from that server went over 4 weeks: how many, their usual speed, what slowed them, Wi-Fi and its signal or cable, console memory or SD card. Never the game nor the day, and no server gets another's figures. They are kept on the SD card only once you agree, and erased when you change your mind; **See the speeds sent**, on the same screen, shows exactly what leaves. Never the serial number, who plays, when or how long, a file's name, or the room left. The server knows the console by the name you gave it at sign-in and by an id drawn at random for that server alone. Keeping a history of the console and counting your games in the rankings are lines of their own: *Choose* leaves out what you do not want.

Then Pulka sends it once a day at most, and after a change; never by itself while a game is open. **Sharing with the server** (*Connections*, or *Services* on the server's page) shows what is on, and stops one thing or all of it: what you turn off is erased from the server. Signing out, deleting the server or changing its address erases all of it there too, and keeps your encrypted backups. When the server cannot be reached then, Pulka says so: remove this console from your account there, and what it shared goes with it.

A server can **require** some of this, and **propose** other lines. Before it gives a sign-in code, one screen then shows what is asked: the required lines are locked, the proposed ones start on, and nothing leaves until you choose. Refuse, and nothing is sent, not even the refusal, and no code is asked for. A server you were already signed in to that starts to require something says so (*This server now asks for more*), at once or from the date it gives. Until you agree, its *Catalogue* says *Waiting for your agreement*; after a refusal, Pulka no longer calls it and says *No longer used*, without counting it as a failure. **See what it asks for**, on the *Catalogue*, brings the question back at any time. Turning a required line off later warns you first. A version of Pulka from before this cannot sign in to a server that requires something. A download, cheats, saves, a request or a homebrew asked of such a server says the same, and leads to that screen: once you agree, what you asked goes on. The server's messages, *My account* and *Encrypted backups* stay within reach: they say what the server waits for and lead to the same screen. A download stays in the queue meanwhile, or takes the file from another of your servers that has it, and no screen comes up by itself for it.

## Games sent to this console

From your account on the server, or from another app that is allowed to, you can send a game to this console instead of looking for it here. **Games sent here**, which opens from the bell, from the first list of *Home* or from *Connections*, shows what arrived: each game with its cover, who sent it, its size with its updates and add-ons, and the room left on the SD card. It can start on Atlas too, from a game's page: [the Bridge's guide](https://bridge.lantern.boreale.dev/send/?utm_source=github&utm_medium=docs) goes through the steps, from Atlas to the console.

- **Download** adds it to the *Downloads*, like any game of the *Catalogue*.
- **No thanks** refuses it: it leaves the list.
- Without enough room, the game says how much is missing: make some, or refuse it.

**When a game is sent here** (below the games, or **Games sent here** on the server's page) is chosen server by server, for this console alone: **Ask me first**, as it is from the start; **Download it at once**, but for a game that needs your answer, one made for a newer system say; or **Take none**, which also refuses the ones that wait. With an age limit on the account, Pulka always asks first.

Pulka looks when it starts, then every minute while it is open. The server learns what becomes of each game sent, and nothing else: seen, downloading, installed, refused, or failed and why. An answer given while the server cannot be reached is kept on the SD card and told later; a download cut short goes on from where it stopped. A console that signed in before Pulka could receive games signs in again once: the bell offers it.

## One wishlist with your account

On a server that has it, your wishlist in Pulka and the one of your account become one: a game you wish for on the server's page, on Atlas or on another console shows here, and the other way round. Pulka asks first, for each server, on the bell and in *Connections*:

- **Have one list**: both lists are put together, then a game added or removed on one side is on the other too.
- **Keep it on this console**: nothing is sent and nothing is read.

**Your account's wishlist**, which opens from the last tile of *Home*'s **Your wishlist** or from *Connections*, shows all of it, the games your servers have first; Ⓐ opens a game, Ⓧ takes it off. A game on no server yet stays there, and the bell says so once a server has it.

Only the games you wish for are sent, never what is installed. What you change while the server cannot be reached is kept on the SD card and told later. **Stop sharing it** leaves each side its games; **Stop, and delete it from the server** also ends it for your other devices. When the list was deleted on the server, this console keeps its own and asks before sending it again. A console that signed in before Pulka knew of this signs in again once: the bell offers it.

## What a server offers

The catalogue is the server's sections and its games, with their sizes and versions, and its message of the day. When the server keeps title sheets, Pulka asks for those of the first 300 games: their publisher, date, genres and icon fill what Nlib API does not know (a game it has no page for, or no network), and the icon shows in *Downloads*. The game's page also uses the sheet's wide picture as its banner, its short text as its introduction (Nlib API's replaces it when it has one), its age ratings and, when the server says so, the version's name next to its number and the room the game takes once installed. A server offers more or less than that, and Pulka shows what it offers. Once its catalogue is read, its **Server** pill in the *Catalogue* has up to three more lines, and a game's sheet up to two (in the *Catalogue*, and in the *Library* for a game of that server):

A game's page also shows what the server's sheet says beyond that, when it has it: the critics' and players' scores, how popular it is (with this week's rise), the games most like it that the server can give you, the other stores it is sold on, its long description and screenshots when Nlib API has none, and who each text and picture comes from. A Wikipedia summary always shows its credit: the licence (CC BY-SA 4.0) and the page. Ⓐ on a store or a source shows its address as a QR code for a phone; nothing is opened or sent otherwise. The sheet is read again each time a page opens.

- **Cheats**: the server's cheats, by game and build. **Install** writes a build's file where Atmosphère looks for it, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Install every build** writes them all, and Atmosphère loads the one that matches the game's version. A build's codes can be shown, and a file removed.
- **Save backups**: a user's saves (chosen first when the console has several) and the server's copies of them. **Back up this save now** sends the game's save, with a note to tell it apart; **Put back on this console** replaces the save with a copy. The save it replaces is kept on the SD card first, in `sd:/config/boreale/pulka/saves/<title id>/`, and put back if anything goes wrong. A game must have been played once on the console to have a save to put one in. Nothing is written before that copy has been read back, and what was written is read back too. A save can't be put back on a Switch 2 (writing one isn't proven there), nor over an open game.
- **Requests**: the games you asked the server for, and how each stands: *Waiting*, *On the server now* or *Declined*. When the people who run the server say why they declined one, their words follow; press the line to read them in full. **Ask for a game** finds one by its name in the title databases, or by its title id.

What a person may do depends on the scopes the server gave this console when it paired.

## Homebrew

Beside the servers', the Catalogue lists the homebrew of Bivouac and of the sources you add: see [Homebrew sources](homebrew-sources.md).

The *Catalogue* lists the homebrew a server offers for the console (SPEC § 8) when its *Show* pill says *Homebrew*: its name, version and author, and whether the console has it or an update. The *Library* shows, with the same pill, the homebrew the console has, and *Home* gets a tile with how many have an update (also counted in Home's badge). **Install** fetches the package whole, checks its size and SHA-256 against what the server announced, then writes it where the Switch profile says: a single `.nro` at `sd:/switch/<id>/<id>.nro`, an overlay in `sd:/switch/.overlays/`, an archive unpacked into its own folder. Every file of an archive is checked against the package's manifest before any is moved into place. A package that writes outside its own folders (under `sd:/atmosphere/`, for example) shows each path first and installs only if you agree. An **update** of a single file reuses what the copy on the SD card already holds: when the package offers a chunk index (SPEC § 22), only the chunks that differ are downloaded, each checked, and the whole file is checked at the end (a server without an index, or an index that does not match, gives the whole file as before). When the server offers peers (SPEC § 19), the console first asks, once a minute at most, the other paired consoles of the network whether one already holds the package: what a peer gives is checked chunk by chunk and as a whole like any download, with a grant that names this one file and nothing of the server's credentials, and a peer that does not hold it or fails is passed by (see below for the other way round). When the install is over, the message says where the package came from: the peer that gave it, or how little of it an update had to download. An **update** also removes the files the new version no longer ships; **Remove** deletes what the homebrew wrote and the folders it left empty. A **port** (an engine rebuilt to run a game, SPEC § 8.6) needs files from your own copy of the game: the port's menu has **Check game data**, which looks for each required file where the entry says (under `sd:/switch/<port>/`, say), reads it, and tells which are missing, each with where to find it in your copy, or whether a file was only found and not verified. Nothing of the game is ever downloaded. An entry whose data folder lies outside the places the Switch profile allows for ports is not listed. What is installed is kept in `sd:/config/boreale/pulka/homebrew.json`. With *Downloads › Share homebrew with the network* on (it is off until you turn it on), this console also gives the homebrew files it installed whole from a server to the other paired consoles of the same private network (SPEC § 19.4): it answers their searches for peers, and serves a file only to a request that carries a short-lived grant from the server it names, for that file alone, and only to addresses of your own network, one download at a time. It never serves a save, a key, a game or a setting. What it holds is listed in `sd:/config/boreale/pulka/peers.json`.

**Trusting another console.** When another console of your network has the file you install, Pulka asks before it takes anything from it (SPEC § 19.6): **Refuse** (the default, and what B does: the file comes from the server), **Trust once** (this install only) or **Always trust (pin)** (from now on, without asking). It shows the fingerprint of the certificate the other console answers with: compare it with *This console's fingerprint*, in *Connections › Exchange with other consoles* on that console. A pinned console that shows another certificate, or that no longer encrypts its connection, is asked about again, with the reason. One that does not say who it is can be trusted once, never pinned. The pinned consoles are in *Connections › Exchange with other consoles › Trusted consoles*, where you can forget one. A console that shares its files does it over HTTPS, with a key made on that console and kept sealed on its SD card, so its fingerprint stays the same.

**Parental controls.** When the console's parental controls restrict communicating with others, Pulka refuses this exchange both ways: it answers no search from another console, gives it nothing, looks for none itself and takes nothing from one, a pinned console included. *Connections › Exchange with other consoles* and the end of an install say so. The exchange works again by itself while the restrictions are lifted with the console's PIN, or once this one is turned off. If the parental controls cannot be read, the exchange is refused too. Your own library server is not another person: installs from it, its saves and its search on the network do not change. Pulka only reads this setting: it never changes it and never asks for the PIN.

**Made for Switch 1 or Switch 2.** Both consoles take `.nro` files, and one made for the other console may not run. Before it downloads a homebrew, from the server or from another console, Pulka reads the start of its program: the Switch 2 toolkit marks what it builds there. On a Switch 1, a homebrew marked for Switch 2 is refused. On a Switch 2, one that is not marked for it is warned about, and you can install it anyway. When the server lists the same homebrew (same name, same author) for your console too, Pulka offers that one instead. The programs inside an archive are checked once it is downloaded, before any file is put in place. When nothing tells which console it is for, Pulka says so and does not guess. On a Switch 2, the homebrew a server lists for the Switch 1 alone are hidden: *Preferences › Show Switch 1 homebrew* shows them again, last in the list, under *Listed for Switch 1 only*, with the same warning. Those already on the SD card stay listed. On a Switch 1, what is listed for the Switch 2 alone is not shown.

**Newer firmware needed.** A server's homebrew may state the oldest firmware it runs on. When your console's is older, Pulka says so before it downloads it, with what the entry says of it: you can cancel, or install anyway. Nothing is hidden or refused, and Pulka downloads no firmware. A server may give one minimum for all the consoles it serves, so it can be stricter than your console needs. A server only says this for homebrew that comes from a source, such as Bivouac, not for a GitHub repository it follows.

**A package for a newer system.** When the server says that a package needs a newer system than the console's, Pulka says so before the download, with both versions, and you can download it anyway. It refuses only when the package itself states that version. A version it cannot read is ignored.

## Downloads

A package is installed as it arrives: the installer asks the server for the ranges it needs, each a signed request of the SDK's client, so the install goes on while the package downloads and takes no room beyond itself. The contents are checked by the installer as it reads them, and each piece of the file before that when the server lists their fingerprints; the whole file's SHA-256 is checked only for a package fetched ahead, which the client writes to the SD card (a download cut short resumes where it stopped, the file hashed again first) and which is installed from that file once whole.

## When a server is full

A server can serve so many downloads at once that each would crawl. It may then have the consoles wait for their turn (SPEC § 25), and yours has a place in the line. The *Downloads* show it: the rank, about how long, and that it starts by itself. Nothing to watch: when the turn comes, the download starts, or goes on from where it stopped, before the others.

- What comes from another server does not wait, and when another of your servers has the same file and room for it, Pulka takes it there at once. It looks again every two minutes while you wait.
- **Go first** uses a *fast pass*, when the server gives some: this console goes ahead of the others, once. Pulka asks before, and says how many are left this week.
- The place is the console's, for all it waits for there. It is kept a quarter of an hour when the console sleeps, Pulka is closed or the download is paused. When the turn comes, the server holds it for a minute.
- A download removed gives the place back when nothing else waits for that server.

## A server in maintenance

The person who runs a server can put it in maintenance for a while (SPEC § 4.4). Nothing is broken then: Pulka says *In maintenance*, until when if the server gives an hour, and the words its operator left. The *Catalogue* stays as it was last read. What you ask for meanwhile waits in the *Downloads* with those under way, and all of it goes on by itself, from where it stopped, once the server is back. When another of your servers has the same file, Pulka takes it from there, and what comes from the other servers does not wait. A maintenance planned ahead is told in the server's menu and in the notifications, with a reminder a quarter of an hour before. **Try again** asks the server at once.

## Certificates

Every connection is HTTPS with its certificate verified; no setting turns the check off.

- A server with a certificate from a known authority (Let's Encrypt, say) is trusted as it is.
- A server **on your network** with a certificate of its own: pairing shows the fingerprint of its key, next to the code. Compare it with the one the server shows; once paired, the server is trusted with that key alone (pinned).
- Reinstalled, or given a new certificate, the server shows another key: Pulka refuses it. Choose **My account** on the server's page, then **Sign out**, then sign in again after comparing the new key.

## Where the servers are kept

`sd:/config/boreale/servers.json`: each server's name, addresses and `uid`. Its credentials are in `lantern.json`, by that `uid`.

The servers are every Boréale app's on the console: one added, signed in to, changed or deleted in Pulka is so in PlayGuard too, and the other way round, with a single access per server that has the rights of both apps. The server therefore lists the console once, as *Boréale* and four characters unless you name it. What you agree to send stays each app's own. Signing out from one app signs both out. An app not yet updated keeps its own list until it is.

Back to the [README](../README.md).
