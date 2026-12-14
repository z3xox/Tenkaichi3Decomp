#!/usr/bin/env python3
"""Lines for a11y_<code>_own.txt that give the story mode's sagas and episodes their names.

The names are pictures in the game, not text, so the screen reader cannot read them from the disc: it says "Saga 3"
and "Episode 2" until the player's own file has a name for them. Write the names in a plain file, one per line:

    Saga 1 = Name of the first saga
    Saga 1, episode 1 = Name of its first episode
    Saga 2 = ...

(the numbers count from 1, in the order the game lists them; a line without a name after "=" is left out; '#' starts a
note), then:

    python3 port/tools/a11y_names.py names.txt >> a11y_es_own.txt

and put a11y_es_own.txt (for another language a11y_<code>_own.txt) beside the program. Run with --template to print a
names file with every saga and episode and no names (episodes of each saga: 3, 4, 7, 5, 16, 5, 4, 4).
"""
import sys

EPISODES = [3, 4, 7, 5, 16, 5, 4, 4]


def fnv(s):
    h = 0xCBF29CE484222325
    for b in s.encode("utf-8"):
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return "%016x" % h


def main(argv):
    if len(argv) == 2 and argv[1] == "--template":
        for saga, n in enumerate(EPISODES, 1):
            print("Saga %d = " % saga)
            for ep in range(1, n + 1):
                print("Saga %d, episode %d = " % (saga, ep))
        return 0
    if len(argv) != 2:
        print(__doc__)
        return 1
    with open(argv[1], encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            key, name = (x.strip() for x in line.split("=", 1))
            if name:
                print("# %s\n%s\t%s" % (key, fnv(key), name))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
