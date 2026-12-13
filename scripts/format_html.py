#!/usr/bin/env python3
"""Format project-owned HTML, CSS and inline JavaScript without rewriting vendor scripts."""

from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HTML_PATH = ROOT / "silk.html"
STYLE_RE = re.compile(r"(<style\\b[^>]*>)(.*?)(</style\\s*>)", re.IGNORECASE | re.DOTALL)
SCRIPT_RE = re.compile(r"(<script\\b[^>]*>)(.*?)(</script\\s*>)", re.IGNORECASE | re.DOTALL)
APP_SCRIPT_INDICES = {1, 2, 3}  # textile setup, scene/application logic, interaction logic


def run_formatter(command: list[str], source: str) -> str:
    result = subprocess.run(
        command,
        cwd=ROOT,
        input=source,
        text=True,
        encoding="utf-8",
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or f"formatter failed: {' '.join(command)}")
    return result.stdout


def format_html(source: str) -> str:
    return run_formatter(
        [
            "prettier",
            "--parser",
            "html",
            "--stdin-filepath",
            "silk.html",
            "--embedded-language-formatting",
            "off",
            "--html-whitespace-sensitivity",
            "strict",
            "--tab-width",
            "4",
            "--use-tabs",
        ],
        source,
    )


def format_css(source: str) -> str:
    def replace(match: re.Match[str]) -> str:
        body = run_formatter(
            [
                "prettier",
                "--parser",
                "css",
                "--stdin-filepath",
                "silk.css",
                "--tab-width",
                "4",
                "--use-tabs",
            ],
            match.group(2),
        )
        return match.group(1) + body + match.group(3)

    return STYLE_RE.sub(replace, source, count=1)


def format_app_scripts(source: str) -> str:
    index = -1

    def replace(match: re.Match[str]) -> str:
        nonlocal index
        index += 1
        body = match.group(2)
        if index not in APP_SCRIPT_INDICES:
            return match.group(0)

        formatted = run_formatter(
            [
                "clang-format",
                "--style=file",
                "--assume-filename=scripts/inline-app.js",
            ],
            body,
        )
        return match.group(1) + formatted + match.group(3)

    return SCRIPT_RE.sub(replace, source)


def validate_app_scripts(source: str) -> None:
    index = -1
    with tempfile.TemporaryDirectory(prefix="silk-inline-js-") as temp_dir:
        for match in SCRIPT_RE.finditer(source):
            index += 1
            if index not in APP_SCRIPT_INDICES:
                continue
            path = Path(temp_dir) / f"inline-{index}.js"
            path.write_text(match.group(2), encoding="utf-8", newline="\n")
            result = subprocess.run(
                ["node", "--check", str(path)],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
            if result.returncode != 0:
                raise RuntimeError(result.stderr.strip() or f"JavaScript syntax check failed: {path.name}")


def main() -> int:
    check_only = "--check" in sys.argv[1:]
    original_bytes = HTML_PATH.read_bytes()
    original = original_bytes.decode("utf-8")
    newline = "\r\n" if b"\r\n" in original_bytes else "\n"
    normalized = original.replace("\r\n", "\n").replace("\r", "\n")

    formatted = format_html(normalized)
    formatted = format_css(formatted)
    formatted = format_app_scripts(formatted)
    validate_app_scripts(formatted)

    if check_only:
        if formatted != normalized:
            print("silk.html is not consistently formatted.", file=sys.stderr)
            return 1
        print("silk.html formatting and inline JavaScript syntax: OK")
        return 0

    if formatted != normalized:
        HTML_PATH.write_bytes(formatted.replace("\n", newline).encode("utf-8"))
        print("Formatted silk.html (project scripts; vendor and injected scripts preserved).")
    else:
        print("silk.html is already formatted.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"format_html.py: {error}", file=sys.stderr)
        raise SystemExit(1)
