#!/usr/bin/env python3
# Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
"""tools/carry_agent.py: which agent the .nro carries, and what it says it is.
Runs without the network and without devkitPro (a made-up boreale-link)."""
import datetime
import hashlib
import json
import os
import subprocess
import tempfile
import unittest
from unittest import mock

import carry_agent as ca

NSP = b"PFS0 a made-up agent"


def manifest(**changes):
    m = {"schema": 1, "name": "boreale-link", "version": "0.4.0", "protocol": 1, "protocols": {"relay": 1, "ipc": 3},
         "sha256": hashlib.sha256(NSP).hexdigest()}
    m.update(changes)
    return json.dumps(m).encode()


class CarryAgent(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.link = os.path.join(tmp.name, "boreale-link")
        self.dest = os.path.join(tmp.name, "carried", "agent")
        files = {".release-please-manifest.json": '{".": "0.4.0"}', "source/bl_relay.h": "#define BL_RELAY_PROTOCOL 1\n",
                 "modules/playguard/sync/agent_ipc.h": "#define AGENT_PROTOCOL 3\n",
                 "agent/Makefile": "all:\n\tmkdir -p out\n\tprintf '%s %s %s' '$(AGENT_BUILD)' '$(AGENT_SOURCE)' '$(AGENT_CHANNEL)' > out/boreale-link.nsp\n"}
        for name, text in files.items():
            path = os.path.join(self.link, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
        for args in (["init", "-q"], ["add", "."],
                     ["-c", "user.name=t", "-c", "user.email=t@example.org", "-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null",
                      "commit", "-q", "-m", "x"]):
            subprocess.run(["git", "-C", self.link, *args], check=True)
        self.commit = ca.git(self.link, "rev-parse", "HEAD")

    def carry(self, released, fetched=None, env=None):
        with mock.patch.object(ca, "LINK", self.link), mock.patch.object(ca, "is_release", return_value=released), \
             mock.patch.object(ca, "fetch", side_effect=lambda url: fetched[url.rsplit("/", 1)[1]]), \
             mock.patch.dict(os.environ, {"CARRY_RELEASE_ONLY": "0", **(env or {})}):
            ca.main(self.dest)
        with open(os.path.join(self.dest, "version.txt"), encoding="utf-8") as f:
            note = dict(line.split("=", 1) for line in f.read().splitlines())
        with open(os.path.join(self.dest, "exefs.nsp"), "rb") as f:
            nsp = f.read()
        self.assertEqual(note["sha256"], hashlib.sha256(nsp).hexdigest())
        self.assertEqual((note["source"], note["commit"]), ("boreale-link", self.commit))
        self.assertRegex(note["date"], r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$")
        self.assertEqual(datetime.datetime.fromisoformat(note["date"]).timestamp(), int(ca.git(self.link, "show", "-s", "--format=%ct", "HEAD")))
        return note, nsp

    def test_a_commit_says_it_is_one(self):
        for released in (False, None):   # not a tag, or nobody to ask
            note, nsp = self.carry(released)
            self.assertEqual(note["channel"], "main")
            self.assertEqual(nsp.decode(), f"0.4.0-main+{self.commit[:7]} boreale-link main")

    def test_a_changed_checkout_is_not_main(self):
        with open(os.path.join(self.link, "source/bl_relay.h"), "a", encoding="utf-8") as f:
            f.write("// tried\n")
        self.assertEqual(self.carry(False)[0]["channel"], "commit")

    def test_a_release_is_the_published_file(self):
        note, nsp = self.carry(True, {"boreale-link.nsp": NSP, "boreale-link.json": manifest()}, {"CARRY_RELEASE_ONLY": "1"})
        self.assertEqual((note["version"], note["channel"], nsp), ("0.4.0", "release", NSP))

    def test_a_release_that_does_not_fit_is_refused(self):
        for bad in (manifest(sha256="0" * 64), manifest(version="0.5.0"), manifest(protocols={"relay": 2, "ipc": 3}), manifest(name="other")):
            with self.assertRaises(ValueError):
                self.carry(True, {"boreale-link.nsp": NSP, "boreale-link.json": bad})
            self.assertFalse(os.path.exists(self.dest))

    def test_a_release_of_the_app_takes_no_commit(self):
        for released in (False, None):
            with self.assertRaises(SystemExit):
                self.carry(released, env={"CARRY_RELEASE_ONLY": "1"})

    def test_the_library_of_the_cards_is_at_its_pin(self):
        folder = os.path.join(os.path.dirname(self.link), "notify")
        self.assertEqual(ca.fetch_notify(self.link, folder, "unused"), "")   # an agent that names none
        ref = os.path.join(self.link, "agent", "NOTIFY_REF")
        with open(ref, "w", encoding="utf-8") as f:
            f.write(self.commit + "\n")
        # Any repository with that commit stands for the library.
        self.assertEqual(ca.fetch_notify(self.link, folder, self.link), folder)
        self.assertEqual(ca.git(folder, "rev-parse", "HEAD"), self.commit)
        self.assertEqual(ca.fetch_notify(self.link, folder, "unused"), folder)   # already there
        with open(ref, "w", encoding="utf-8") as f:
            f.write("main\n")
        with self.assertRaises(ValueError):
            ca.fetch_notify(self.link, folder, self.link)

    def test_the_tag_of_a_release(self):
        light = "aaa\trefs/tags/v0.4.0\n"
        self.assertEqual(ca.tag_commit(light, "0.4.0"), "aaa")
        self.assertEqual(ca.tag_commit(light + "bbb\trefs/tags/v0.4.0^{}\n", "0.4.0"), "bbb")
        self.assertEqual(ca.tag_commit(light, "0.5.0"), "")


if __name__ == "__main__":
    unittest.main()
