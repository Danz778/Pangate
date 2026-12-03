#!/usr/bin/env python3
"""Merge new AiPlayerbot.* keys from playerbots.conf.dist into a live playerbots.conf.

The live .conf is the file the worldserver actually reads (a copy of the .dist
taken at install time, often with local value changes). When the .dist gains new
keys, copying the whole file over the live one would lose those local values.

This tool only ever *adds* keys that are missing from the .conf, using the value
from the .dist. Existing keys and their values are never modified, and comments
of the live .conf are left alone. Keys that exist in the .conf but not in the
.dist are reported (for manual cleanup) but never removed.

Usage:
    python3 merge_playerbots_conf.py --conf /home/pangate/MOP_SERVER/playerbots.conf
    python3 merge_playerbots_conf.py --conf playerbots.conf --dry-run
    python3 merge_playerbots_conf.py --conf playerbots.conf \
        --dist /path/to/Pangate/modules/mod_playerbots/config/playerbots.conf.dist

--dry-run only prints what would be added; it writes nothing.

A timestamped backup (playerbots.conf.bak.YYYYmmdd-HHMMSS) is always written
before the .conf is touched.

Exit codes: 0 = success, 1 = error.
"""

import argparse
import re
import shutil
import sys
import time
from pathlib import Path

KEY_RE = re.compile(r"^\s*([A-Za-z0-9_.]+)\s*=\s*(.*?)\s*$")
SECTION_RE = re.compile(r"^\s*\[([^\]]+)\]\s*$")
COMMENT_RE = re.compile(r"^\s*[#;]")

DEFAULT_SECTION = "playerbots"


def parse(lines):
    """Return (keys, duplicates, sections).

    keys:     ordered dict key -> (1-based line number, stripped raw line)
    duplicate: list of (key, 1-based line number) for repeated keys
    sections: list of (name, 1-based line number)
    """
    keys = {}
    duplicates = []
    sections = []

    for number, line in enumerate(lines, 1):
        if COMMENT_RE.match(line):
            continue

        section = SECTION_RE.match(line)
        if section:
            sections.append((section.group(1), number))
            continue

        match = KEY_RE.match(line)
        if not match:
            continue

        key = match.group(1)
        if key in keys:
            duplicates.append((key, number))
        else:
            keys[key] = (number, line.rstrip("\r\n"))

    return keys, duplicates, sections


def read_text(path):
    # The .dist contains non-ASCII characters (e.g. a Cyrillic Questie prefix),
    # so decode as UTF-8 but never fail on a stray byte.
    return path.read_bytes().decode("utf-8", errors="surrogateescape")


def insertion_index(lines, sections):
    """Index (0-based) in lines where missing keys should be inserted.

    Missing keys belong at the end of the [playerbots] section. That is the end
    of the file when playerbots is the last section; otherwise just before the
    next section header that follows it.
    """
    if not sections:
        return None

    playerbots_lines = [number for name, number in sections if name == DEFAULT_SECTION]
    if not playerbots_lines:
        return None

    if sections[-1][1] != playerbots_lines[-1]:
        # Another section follows [playerbots]: insert before its header.
        after = [number for name, number in sections if number > playerbots_lines[-1]]
        return after[0] - 1

    return len(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--conf", required=True, type=Path,
                        help="live playerbots.conf to update")
    parser.add_argument("--dist", type=Path,
                        default=Path(__file__).resolve().parent / "playerbots.conf.dist",
                        help="playerbots.conf.dist with the new keys (default: next to this script)")
    parser.add_argument("--dry-run", action="store_true",
                        help="only print the missing keys, do not write")
    args = parser.parse_args()

    if not args.conf.is_file():
        print(f"error: live config not found: {args.conf}", file=sys.stderr)
        return 1
    if not args.dist.is_file():
        print(f"error: dist config not found: {args.dist}", file=sys.stderr)
        return 1

    conf_raw = args.conf.read_bytes()
    conf_text = conf_raw.decode("utf-8", errors="surrogateescape")
    conf_lines = conf_text.splitlines()
    dist_text = read_text(args.dist)

    conf_keys, conf_dups, conf_sections = parse(conf_lines)
    dist_keys, dist_dups, _ = parse(dist_text.splitlines())

    # dist_keys maps key -> (line number, raw "key = value" line); the raw line is
    # copied verbatim so the .dist value formatting is kept.
    missing = [(key, raw) for key, (_, raw) in dist_keys.items() if key not in conf_keys]
    orphans = [key for key in conf_keys if key not in dist_keys]

    print(f"conf : {args.conf}  ({len(conf_keys)} keys, {len(conf_sections)} section(s))")
    print(f"dist : {args.dist}  ({len(dist_keys)} keys)")
    print(f"mode : {'dry-run (nothing is written)' if args.dry_run else 'write'}")

    if conf_dups:
        print("\nWARNING: duplicate keys in the live conf (Boost ini_parser refuses the whole file;")
        print("         remove all but one copy of each and restart the server):")
        for key, number in conf_dups:
            print(f"  line {number}: {key}")

    if dist_dups:
        print("\nWARNING: duplicate keys in the .dist (please report this):")
        for key, number in dist_dups:
            print(f"  line {number}: {key}")

    if orphans:
        print(f"\nkeys in the conf but not in the dist ({len(orphans)}, reported only, not touched):")
        for key in orphans:
            print(f"  {key}")

    if not missing:
        print("\nnothing to add: the live conf already has every key from the dist.")
        return 1 if conf_dups else 0

    print(f"\nmissing keys to add ({len(missing)}):")
    for key, raw in missing:
        print(f"  {raw}")

    if args.dry_run:
        return 1 if conf_dups else 0

    insert_at = insertion_index(conf_lines, conf_sections)
    if insert_at is None:
        print(f"\nerror: section [{DEFAULT_SECTION}] not found in the live conf; nothing written.",
              file=sys.stderr)
        return 1

    stamp = time.strftime("%Y%m%d-%H%M%S")
    backup = args.conf.with_name(args.conf.name + f".bak.{stamp}")
    shutil.copy2(args.conf, backup)

    header = [
        "",
        f"# --- keys added from {args.dist.name} on {time.strftime('%Y-%m-%d')} "
        f"(existing values were kept) ---",
    ]
    block = header + [raw for _, raw in missing] + [""]

    new_lines = conf_lines[:insert_at] + block + conf_lines[insert_at:]
    newline = "\r\n" if b"\r\n" in conf_raw else "\n"
    args.conf.write_bytes((newline.join(new_lines) + newline).encode("utf-8", errors="surrogateescape"))

    print(f"\nbackup written: {backup}")
    print(f"added {len(missing)} key(s) to {args.conf}")
    return 1 if conf_dups else 0


if __name__ == "__main__":
    sys.exit(main())
