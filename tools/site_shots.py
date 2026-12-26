"""The app's screens the website shows (site/README.md): their names, the
parts of the console's 1280x720 screen they are cut to, the way to each in the
web simulator and the ones filmed in use. tools/site_screenshots.py
takes them, tools/build_site.py lays them out: one table, so that the size a
page announces is the picture's.

Each screen is a WebP per language, theme and cut:
<language>/<screen>-<light|dark>.webp and <language>/<screen>-phone-<light|dark>.webp;
a clip has its screen's name and cuts, in .mp4.
"""
THEMES = ("light", "dark")
WHOLE = (0, 0, 1280, 720)
# A screen: (its part shown, the part a phone shows, where the whole would be
# too small to read), each (x, y, width, height).
SCREENS = {
    "home": (WHOLE, (40, 440, 660, 216)),
    "catalogue": (WHOLE, (52, 176, 632, 440)),
    "game_sheet": (WHOLE, (44, 262, 632, 352)),
    "downloads": (WHOLE, (44, 104, 632, 552)),
    "paused": (WHOLE, (44, 104, 632, 552)),
    "saves": (WHOLE, (214, 408, 600, 236)),
    "library": (WHOLE, (52, 96, 632, 310)),
    "preferences": (WHOLE, (36, 76, 632, 552)),
    "sign_in": ((52, 86, 1176, 432), (64, 172, 740, 336)),
    "together": (WHOLE, (44, 88, 632, 408)),
    "away": (WHOLE, (52, 92, 632, 552)),
    "nearby": (WHOLE, (36, 40, 1208, 424)),
    "link": ((36, 0, 1208, 440), (52, 76, 760, 196)),
}
# The simulator's query that opens it on each screen, for whoever tries it
# (web/README.md, `rec=`). The waits are for the demo server's answer, then for
# each screen to come; a slow network, so that a download is still there.
# QUEUE: four games of the Catalogue asked for, then the Downloads (the third one is a package for another launcher).
QUEUE = "x.w3.right.x.w3.right*2.x.w3.right.x.w5.r"
# In KB/s for each server, for the picture: slow enough for the second one to be seen helping on a busy machine, which
# is otherwise what holds the download back. Whoever tries the screen waits less.
TOGETHER_SPEED = 40
# From the Catalogue to the Connections' "When a server doesn't answer", by Home and the menu: taking from the
# consoles nearby turned on, then the direct link, whose own line then comes under it.
TO_NEARBY = "b.w10.plus.w10.down*2.a.w10.down*2.a"
TAKE_AND_LINK = "down.a.w10.down*2.a"
TO_LINK = "down.a"
_NEARBY = f"tab=catalogue&mirrors=near&rec=w40.{TO_NEARBY}.w10.{TAKE_AND_LINK}"
# To the first game of the Catalogue's third row, wherever the focus is: it starts on a game or on a pill, by
# what the servers have answered.
PIXEL_PARADE = "up*6.down*3.left*5"
_QUEUED = f"speed=5&rec=w40.r.w5.r.w15.{QUEUE}"
LIVE = {
    "home": "rec=w20.down",
    "catalogue": "tab=catalogue",
    "game_sheet": "tab=catalogue&rec=w40.right.w5.a",
    "downloads": _QUEUED,
    "paused": f"{_QUEUED}.w60.x",
    "saves": "tab=catalogue&rec=w40.up.a.w15.down*12.up*4.a.w20.down*2.a",
    "library": "tab=library",
    "sign_in": "tab=catalogue&sign_in=pending&rec=w50.right.a",
    "nearby": _NEARBY,
    "link": f"{_NEARBY}.w10.{TO_LINK}",
    # A big package two servers have, each giving its part of it.
    "together": f"servers=together&speed=64&rec=w40.r.w5.r.w15.{PIXEL_PARADE}.w5.x.w5.r",
}
# The screens filmed too (site/assets/clips/), from the moment of their
# picture: how many seconds are recorded, what is pressed when, from when and
# how many times faster the clip plays them, and how long it stays on the last
# picture.
CLIPS = {
    # The downloads taken up again where they were, until the next one starts:
    # the wait on their slow network shortened.
    "paused": {"seconds": 16, "steps": [(1.2, "x")], "faster": (2, 3)},
    # The sign-in approved on the phone, and the console connected (its screen closes itself just after).
    "sign_in": {"seconds": 3.4, "steps": [], "hold": 1.5},
}


def size(screen, phone=False):
    """The width and height of a screen's picture."""
    return SCREENS[screen][1 if phone else 0][2:]


def played(screen, frames):
    """The clip's frames, [(when, picture)], at the pace it plays them."""
    clip = CLIPS[screen]
    start, times = clip.get("faster", (0, 1))
    frames = [(when if when < start else start + (when - start) / times, picture) for when, picture in frames]
    return frames + [(frames[-1][0] + clip["hold"], frames[-1][1])] if "hold" in clip else frames


def file(screen, theme, phone=False, clip=False):
    """A picture's name, or its clip's, in its language's folder."""
    return f"{screen}{'-phone' if phone else ''}-{theme}.{'mp4' if clip else 'webp'}"
