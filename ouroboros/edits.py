"""A second way for the model to change files: small search-and-replace blocks instead of whole files.

Whole-file replies are simple, but a long file costs the whole file in output tokens on every attempt, and a reply
that runs out of room changes nothing. An edit block names a few lines and what replaces them:

    FILE: src/heap.cpp
    <<<<<<< SEARCH
    lines copied from the current file
    =======
    the lines that replace them
    >>>>>>> REPLACE

One FILE line may be followed by several blocks. A FILE line followed by a plain fenced block still means "this is the
whole file", so the model can create a file or rewrite a short one.

Nothing here calls a model. Matching is exact first, then forgiving about trailing spaces, then about indentation.
"""
from __future__ import annotations

import re
from pathlib import Path

FILE_LINE_RE = re.compile(r"^[#*\s]*FILE:\s*[`*]*(?P<path>[\w./+\-]+)[`*]*[ \t]*$", re.M)
BLOCK_RE = re.compile(
    r"^<{5,9}[ \t]*SEARCH[ \t]*\n(?P<search>.*?)^={5,9}[ \t]*\n(?P<replace>.*?)^>{5,9}[ \t]*REPLACE[ \t]*$",
    re.M | re.S,
)
OPEN_RE = re.compile(r"^<{5,9}[ \t]*SEARCH[ \t]*$", re.M)
WHOLE_RE = re.compile(r"\A\s*```[^\n]*\n(?P<body>.*?)\n```[ \t]*$", re.M | re.S)


def parse_edits(text: str) -> tuple[list[dict], str]:
    """Read edit blocks and whole-file blocks from a reply. Returns the edits in order, and an error when there
    are none. A block the reply did not finish is skipped, the same way an unfinished whole file is."""
    marks = list(FILE_LINE_RE.finditer(text))
    edits: list[dict] = []
    for index, mark in enumerate(marks):
        path = mark.group("path").strip().lstrip("./")
        end = marks[index + 1].start() if index + 1 < len(marks) else len(text)
        section = text[mark.end():end]
        blocks = list(BLOCK_RE.finditer(section))
        for block in blocks:
            edits.append({"path": path, "kind": "replace", "search": block.group("search"),
                          "replace": block.group("replace")})
        if not blocks:
            whole = WHOLE_RE.search(section)
            if whole and not OPEN_RE.search(whole.group("body")):
                edits.append({"path": path, "kind": "whole", "content": whole.group("body") + "\n"})
    if not edits:
        return [], "no edit blocks found"
    return edits, ""


def _find_lines(haystack: list[str], needle: list[str], key) -> int:
    """First index where every needle line equals the haystack line under `key`, or -1."""
    if not needle:
        return -1
    wanted = [key(line) for line in needle]
    first = wanted[0]
    for start in range(len(haystack) - len(needle) + 1):
        if key(haystack[start]) != first:
            continue
        if all(key(haystack[start + offset]) == wanted[offset] for offset in range(1, len(needle))):
            return start
    return -1


def _indent(line: str) -> str:
    return line[:len(line) - len(line.lstrip())]


def _reindent(replace: list[str], searched: list[str], found: list[str]) -> list[str]:
    """Shift the replacement by the same indentation the file has and the SEARCH text lacks, or the reverse."""
    pairs = [(s, f) for s, f in zip(searched, found) if s.strip()]
    if not pairs:
        return replace
    want, have = _indent(pairs[0][0]), _indent(pairs[0][1])
    if have.startswith(want):
        extra = have[len(want):]
        return [extra + line if line.strip() else line for line in replace]
    if want.startswith(have):
        drop = want[len(have):]
        return [line[len(drop):] if line.startswith(drop) else line for line in replace]
    return replace


def replace_once(content: str, search: str, replace: str) -> str | None:
    """Return the content with the first match of `search` replaced, or None when it does not appear."""
    if not search.strip():
        return None
    if search in content:
        return content.replace(search, replace, 1)
    lines = content.split("\n")
    wanted = search.strip("\n").split("\n")
    new = replace.strip("\n").split("\n") if replace.strip("\n") else []
    if not any(line.strip() for line in wanted):
        return None
    start = _find_lines(lines, wanted, str.rstrip)
    if start < 0:
        start = _find_lines(lines, wanted, str.strip)
        if start >= 0:
            new = _reindent(new, wanted, lines[start:start + len(wanted)])
    if start < 0:
        return None
    return "\n".join(lines[:start] + new + lines[start + len(wanted):])


def apply_edits(edits: list[dict], work: Path, editable: tuple[str, ...]) -> tuple[list[str], list[str], list[str]]:
    """Apply edits in order. Returns the files that changed, the paths refused, and one line per edit that failed."""
    changed: list[str] = []
    rejected: list[str] = []
    failed: list[str] = []
    for edit in edits:
        path = edit["path"]
        if path not in editable:
            if path not in rejected:
                rejected.append(path)
            continue
        target = work / path
        before = target.read_text(encoding="utf-8", errors="replace") if target.exists() else None
        if edit["kind"] == "whole":
            after = edit["content"]
        elif before is None:
            if edit["search"].strip():
                failed.append(f"{path}: the file does not exist, so there is nothing to search in")
                continue
            after = edit["replace"]
        else:
            after = replace_once(before, edit["search"], edit["replace"])
            if after is None:
                head = next((line.strip() for line in edit["search"].split("\n") if line.strip()), "(empty)")
                failed.append(f"{path}: SEARCH text not found, starting at: {head[:100]}")
                continue
        if after != before:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(after, encoding="utf-8")
            if path not in changed:
                changed.append(path)
    return changed, rejected, failed
