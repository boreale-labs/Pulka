# Home Assistant and the Boréale agent

Pulka can tell [Home Assistant](https://www.home-assistant.io/) what it is doing: the downloads left, the one in progress, the SD card's free space. It does it through the **Boréale agent**, a small program that runs in the background on the console and keeps one connection to your MQTT broker for every Boréale homebrew (PlayGuard and Pulka today). Each homebrew adds its own information and orders to it; the agent publishes the console's own by itself.

You need an MQTT broker (the Mosquitto add-on of Home Assistant will do), the [Boréale integration](https://github.com/boreale-labs/boreale-ha) in Home Assistant, and Atmosphère on the console (the agent is a sysmodule; a Switch 2 is [different](#on-a-switch-2)).

## What shows up in Home Assistant

- **From the agent alone**, with no homebrew open: the console's hardware, power, network and storage, whether it is online and when it was last seen, and the notifications of the Boréale homebrews.
- **With Pulka**: *Pulka downloads left*, *Pulka download progress*, *Pulka last installed*, *Pulka SD card free space*, *Pulka downloading* and *Pulka download problem*, and the buttons *Pause Pulka downloads* and *Resume Pulka downloads*. They appear while Pulka is open and go unavailable when it closes. The buttons pause the queue and take it up again. The game being downloaded, and why the last one failed, go with them for the integration to show. A download cut short that Pulka tries again by itself counts as left, not as failed, until it gives up.
- **With PlayGuard**: the parental controls, the play time, the games and the orders from Home Assistant, as its own documentation says.

## Set it up from Pulka

1. **Connections › Home Assistant › Connection to the broker**: turn on *Connect to the broker* and give the broker's address and port, *Secure connection (TLS)* if it uses one, and the user and the password it expects. These settings are shared: PlayGuard and the agent read the same file (`sd:/config/boreale/link.conf`), so you set them once.
2. **Connections › Components**, then **Boréale agent** again: choose **Install**. Pulka carries a copy of the agent, puts it on the SD card, starts it and checks that it answers; if the new one does not answer, the previous one is put back. **Start with the console** keeps it running after a restart.
3. In Home Assistant, add the Boréale integration: it finds the console on the broker by itself.

The same page later offers **Update** when a newer agent is out, **Stop now** or **Start now**, **Go back to the previous version** and **Remove**. Stopping or updating makes the agent leave the broker cleanly, so Home Assistant sees the console go offline instead of waiting for a timeout.

## On a Switch 2

The Switch 2 build of Pulka is a development build (`make switch2`, see [building](contributing/build.md)), and this path has **never run on a console**. There is no sysmodule there: the agent is a kaiHEN plugin, carried by Pulka and by PlayGuard alike. *Connections › Home Assistant › Boréale agent* installs, starts, stops, updates and removes it; kaiHEN **starts it at its launch**, which *Start with kaiHEN* on that screen turns off (an agent installed before keeps not starting by itself until it is turned on). If the console freezes at kaiHEN's launch, delete the `kaihen/plugins/boreale-link/` folder from the SD card, or put an empty `flags/manual.flag` file back in it. PlayGuard is not needed. Both apps use the same plugin, and a newer copy is never replaced by an older one (PlayGuard does not yet keep that rule when it updates the plugin). The same screen says which kaiHEN fork and release the console has (the diagnostic report says it too). The console needs **kaiHEN 1.0.0 or later**: under an older one, the screen says so, or asks for a restart when the SD card is already up to date. Pulka runs all the same. The connection to the broker and *Publish Pulka's state* work as above.

## Which version of the agent

The agent has its own version numbers, apart from Pulka's. **Check now** and **Check every day**, on the screen before, ask GitHub for its releases; nothing is installed without you. Pulka only offers an agent it can talk to. **Versions and compatibility** lists the last ones and says when Pulka has to be updated first.

The agent that comes with a development build of Pulka may be made from a commit, not from a release: it is then shown as `main` and that commit. It is not updated by itself; once a newer release is out, **Go back to the releases** installs it.

## Publish Pulka's state

*Connections › Home Assistant › Publish Pulka's state (Boréale agent)* decides whether Pulka talks to the agent at all. Off, it stays silent: no downloads, no free space, no button, and its entities go unavailable. The agent and the other homebrews are not affected.

## Good to know

- What the agent and Pulka publish goes only to *your* broker.
- The broker's password is kept in `link.conf` on the SD card. Pulka seals it for this console once every homebrew listed on the card and the agent can open it (never on a Switch 2 for now); until then it stays in plain text. Another author's homebrew that reads the file itself no longer gets a sealed password. Use a user that can only reach this console's topics, and TLS when the broker allows it.
- An MQTT broker without TLS needs your agreement too: its password goes unencrypted, and whoever reads it can send orders. When the broker is on the Internet, each order is confirmed on the console. The agent must be up to date for that; Pulka says when it is too old.
- The agent is installed by Pulka or by PlayGuard, whichever you use first; both manage the same one.
