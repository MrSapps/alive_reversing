#!/usr/bin/env python3
"""bot_layout.py: where the bot's sources (Source/relive_lib/Bot) may lie, and which rules a file is under. Used by core_guard.py, numbers_guard.py and nc/facts_guard.py.
old_code.txt lists what is left of the bot before this one: it may only shrink, and its numbers may only fall. Every other file is the core's and under all of the rules, a new
one too, wherever it lies. exoddus_only.txt lists what only Exoddus needs, which has a limit of its own."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDERS = {
    "World", "World/Ae", "World/Ao", "World/Build", "World/Enemies", "World/Moves", "World/Read",  # what is there
    "Moves",  # how a body gets along
    "Planner",  # facts, goals, the search
    "Actions", "Actions/Use", "Actions/Items", "Actions/Mudokons", "Actions/Sligs", "Actions/Glukkons",  # what can be done, by what it is about
    "Actions/Slogs", "Actions/Scrabs", "Actions/Paramites", "Actions/Fleeches", "Actions/Elum",  # one for each creature, none for several
    "Ask",  # a try in the real game, rewound
    "Run",  # the loop
}


def read_list(name):
    with open(os.path.join(HERE, name)) as f:
        return {line.strip() for line in f if line.strip() and not line.startswith("#")}


class Layout:
    def __init__(self, root):
        self.lib = os.path.join(root, "relive_lib")
        self.old, self.exoddus = read_list("old_code.txt"), read_list("exoddus_only.txt")
        self.files = sorted(os.path.relpath(os.path.join(d, f), self.lib).replace(os.sep, "/")
                            for d, _, fs in os.walk(os.path.join(self.lib, "Bot")) for f in fs if f.endswith((".cpp", ".hpp", ".inc")))
        sources = [f for f in self.files if not f.endswith(".inc")]
        self.core = [f for f in sources if f not in self.old]
        self.of_old = [f for f in sources if f in self.old]

    def faults(self):
        bad = [f"{f}: not in a folder of the agreed layout (bot_layout.py)" for f in self.files if os.path.dirname(f)[len("Bot/"):] not in FOLDERS]
        bad += [f"{name} lists {f}, which is not there: take the line out" for name, listed in (("old_code.txt", self.old), ("exoddus_only.txt", self.exoddus)) for f in sorted(listed - set(self.files))]
        if len(self.core) < 100:
            bad.append(f"only {len(self.core)} files of the core found: nothing was checked")
        return bad
