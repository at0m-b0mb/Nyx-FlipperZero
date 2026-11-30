
#!/usr/bin/env python3
"""Replace em dashes with a spaced hyphen and en dashes with " to ".

House style: no em dashes anywhere, prose or comments. Idempotent, so a second
run rewrites nothing. The [^\\S\\n]* around each codepoint collapses the spaces
too, which is what stops an already spaced range becoming a double space.
"""
import re
import subprocess

TARGETS = (".md", ".html", ".c", ".h", ".yml")
EM = re.compile(r"[^\S\n]*\u2014[^\S\n]*")
EN = re.compile(r"[^\S\n]*\u2013[^\S\n]*")


def sweep(text):
    return EM.sub(" - ", EN.sub(" to ", text))


def main():
    files = [
        path
        for path in subprocess.run(
            ["git", "ls-files"], capture_output=True, text=True, check=True
        ).stdout.split()
        if path.endswith(TARGETS)
    ]
    changed = 0
    for path in files:
        with open(path, encoding="utf-8") as handle:
            before = handle.read()
        after = sweep(before)
        if after == before:
            continue
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(after)
        changed += 1
        print(f"rewrote {path}")
    print(f"{changed} of {len(files)} files changed")


if __name__ == "__main__":
    main()
