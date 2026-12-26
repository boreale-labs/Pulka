# Troubleshooting

What to do when a catalogue cannot be read, a server is not found, a download fails or a game installed does not start, and how to send a report.

## The catalogue cannot be read

*The catalogue could not be read*, with the reason:

- **the server does not answer**: check that it is on, and that this console is connected to the network.
- **Not signed in**: sign in from the question Pulka asks or from the server's profile. See [Pairing](servers.md#pairing).
- **your session was closed**: the server no longer accepts this console, because it was removed there or its access ran out. Sign in again when Pulka offers to.
- **refused (the server's key is not the one pinned)**: the server was reinstalled or given another certificate. Choose *This console › Sign out* in the server's profile, then sign in again after comparing the new key. See [Certificates](servers.md#certificates).
- **another server than the one that was paired**: the address now answers with another server; check it, or pair again.
- **the server does not speak Lantern**: the address is not a Lantern server's. A server of another kind needs a [bridge](https://github.com/boreale-labs/lantern-bridge).

**Read again**, under the catalogue, reads it from the server once more.

## No server found on the network

*Find on this network* lists the servers that answer a discovery request on UDP port 47115 (Lantern servers do). Nothing found:

- the server is off, or on another network than the console (a guest Wi-Fi, a different subnet);
- a firewall on the server's computer blocks UDP port 47115;
- the server does not answer discovery: add it by hand with *Add a server* and its `https://` address.

## A download fails

The package says why, with what to do: see [When a download stops](downloads.md#when-a-download-stops).

## A game installed does not start

- sys-patch or sigpatches are missing, or older than the console's firmware: update them.
- An update or an add-on needs a newer firmware than the console's.
- The base game is missing: an update or an add-on alone does not start. The game's page installs what is missing.

## Names or icons are missing

A game known only by its file name takes its name and icon from the title database: *Connections › Game information › Names and icons › Download*, then **Update now** from time to time. A source that fails says so under *Sources*, with the reason. An icon still missing comes from Nlib API when the console is online and *Icons and game pages from Nlib API* is on; a game it does not know is asked again only once Pulka restarts. A source whose version is a date more than 45 days old says *not updated for N days* on its line: it has stopped publishing, so games released since are missing its names (update does not help; Nlib API or the server's own names fill in).

## Sending a report

*Help and about › Help & diagnostics*:

- **Export a diagnostic report** saves one to the SD card, to attach to a bug report. It never contains the console's serial number. Nor the addresses of your servers: a mark stands for each (`<server-1>`, `<server-2>`…), in the journal you share too.
- **Send a report…** puts it in a secret gist of your GitHub account and shows its link with a QR code.
- With no network or account at all, the report can leave the console as photographs: in developer mode, *Show the diagnostic report*, then **R** shows it as QR codes (four to a page, the start of the log left out if they would be too many). Photograph every code, in any order, and run `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (needs `pip install zxing-cpp pillow zstandard`) to put the report back together; attach the file it writes to the bug report.

A crash is saved as a crash file, which the next start says and offers to send.

## The journal

*Help and about › Logs and reports* sets what Pulka writes down while it runs, in one file per start under `logs/sessions/` on the SD card:

- **Level recorded**: *Error*, *Warning* and *Info* (the default) are always offered. *Debug* (the steps, with their durations and codes) and *Verbose* (every exchange and value) appear with developer mode on; turning developer mode off brings the level back to *Info*. A bug report with Debug is far easier to read.
- **Size of a journal file** (256 KB to 2 MB) and **Older files kept** (1 to 10): a file that reaches its size is closed and a new one starts, the older ones beyond the number kept are deleted.
- **Reports kept**, **Delete reports after** and **Space for reports**: how many diagnostic reports and crash files stay, by number, age and size.
- **Open the app's journal** shows this start's lines as a terminal would: the time, a letter for the level (in a colour), the module, the text, the newest at the bottom. **ZL** chooses the level shown, **ZR** the module, **X** reads the lines again, the side panel searches, follows the newest lines live (and pauses), jumps to the next error, exports what is shown (as CSV, JSON, XLSX or PDF, in Pulka's `exports/` folder on the SD card) or shares it as a GitHub gist; **A** on a line shows it whole.

The journal never holds a password, a token or a link's query.

Back to the [README](../README.md).
