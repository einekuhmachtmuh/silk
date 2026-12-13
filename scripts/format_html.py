#!/usr/bin/env python3
"""Format the complete inline HTML source while preserving its runtime behavior."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HTML_PATH = ROOT / "silk.html"
STYLE_RE = re.compile(r"(<style\b[^>]*>)(.*?)(</style\s*>)", re.IGNORECASE | re.DOTALL)
SCRIPT_RE = re.compile(r"(<script\b[^>]*>)(.*?)(</script\s*>)", re.IGNORECASE | re.DOTALL)
GLSL_SIGNAL = re.compile(
    r"(?m)^\s*(?:#(?:include|define|ifdef|ifndef|endif|pragma)\b|"
    r"precision\s+(?:lowp|mediump|highp)\b|uniform\s+\w+|"
    r"varying\s+\w+|attribute\s+\w+|void\s+main\s*\(|"
    r"(?:gl_Position|gl_FragColor)\s*=)"
)


def run_formatter(command: list[str], source: str) -> str:
    if sys.platform == "win32" and command[0].lower().endswith((".cmd", ".bat")):
        command = ["cmd.exe", "/d", "/s", "/c", subprocess.list2cmdline(command)]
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


def prettier_command() -> list[str]:
    script = os.environ.get("PRETTIER_JS")
    if script:
        node = shutil.which("node.exe") or shutil.which("node") or "node"
        return [node, script]
    executable = shutil.which("prettier.cmd") or shutil.which("prettier")
    if executable is None:
        raise RuntimeError("Prettier was not found. Install it or set PRETTIER_JS.")
    return [executable]


def format_html(source: str) -> str:
    preserved: dict[str, str] = {}

    def hide(pattern: re.Pattern[str], value: str) -> str:
        def replace(match: re.Match[str]) -> str:
            # Empty external script/style elements are normalized by Prettier.
            # Replacing an empty body with a marker leaves formatter whitespace
            # behind after restoration and breaks idempotence.
            if not match.group(2).strip():
                return match.group(0)

            marker = f"SILK_PRESERVED_BLOCK_{len(preserved):04d}_END"
            preserved[marker] = match.group(2)
            return match.group(1) + marker + match.group(3)

        return pattern.sub(replace, value)

    # HTML formatters may re-indent raw-text elements on every pass. Keep
    # script and style bodies opaque while formatting the surrounding markup.
    source = hide(SCRIPT_RE, source)
    source = hide(STYLE_RE, source)
    formatted = run_formatter(
        [
            *prettier_command(),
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

    for marker, body in preserved.items():
        if formatted.count(marker) != 1:
            raise RuntimeError(f"HTML formatter altered a preserved raw-text marker: {marker}")
        formatted = formatted.replace(marker, body, 1)

    return formatted


def format_css(source: str) -> str:
    def replace(match: re.Match[str]) -> str:
        body = run_formatter(
            [
                *prettier_command(),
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


def format_glsl_literals(source: str) -> str:
    # Three.js keeps its GLSL chunks in template literals. Format only literal
    # shader chunks; strings containing JavaScript interpolation are left intact.
    template = re.compile(r"\`((?:\\.|[^\`])*)\`", re.DOTALL)
    matches = list(template.finditer(source))
    for match in reversed(matches):
        shader = match.group(1)
        if "$" + "{" in shader or not GLSL_SIGNAL.search(shader):
            continue
        formatted = run_formatter(
            [
                "clang-format",
                "--style=file",
                "--assume-filename=shaders/inline.glsl.h",
            ],
            shader,
        ).rstrip("\n")
        source = source[: match.start(1)] + formatted + source[match.end(1) :]
    return source


def format_scripts(source: str) -> str:
    index = -1

    def replace(match: re.Match[str]) -> str:
        nonlocal index
        index += 1
        body = match.group(2)
        if not body.strip():
            return match.group(0)

        # The bundled Three.js distribution is third-party JavaScript. Use its
        # dedicated parser; clang-format 19 misparses one of its compact object
        # expressions and can emit JavaScript that no longer parses.
        if index == 0 or index == 4:
            body = run_formatter(
                [
                    *prettier_command(),
                    "--parser",
                    "babel",
                    "--tab-width",
                    "4",
                    "--use-tabs",
                ],
                body,
            )
        else:
            body = run_formatter(
                [
                    "clang-format",
                    "--style=file",
                    "--assume-filename=scripts/inline-app.js",
                ],
                body,
            )

        # Format literal GLSL after JavaScript. This order is important:
        # JavaScript formatters may re-indent template literals.
        body = format_glsl_literals(body)

        # Keep only the original presence/absence of boundary line breaks.
        # clang-format and Prettier differ in how many blank lines they emit
        # at script boundaries; normalizing them makes the operation idempotent.
        original = match.group(2)
        leading_newline = "\n" if original.startswith(("\n", "\r")) else ""
        trailing_newline = "\n" if original.endswith(("\n", "\r")) else ""
        body = body.strip("\r\n")
        body = leading_newline + body + trailing_newline
        return match.group(1) + body + match.group(3)

    return SCRIPT_RE.sub(replace, source)


def validate_scripts(source: str) -> None:
    with tempfile.TemporaryDirectory(prefix="silk-inline-js-") as temp_dir:
        for index, match in enumerate(SCRIPT_RE.finditer(source)):
            body = match.group(2)
            if not body.strip():
                continue
            path = Path(temp_dir) / f"inline-{index}.js"
            path.write_text(body, encoding="utf-8", newline="\n")
            result = subprocess.run(
                [shutil.which("node.exe") or shutil.which("node") or "node", "--check", str(path)],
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
    normalized = original.replace("\r\n", "\n").replace("\r", "\n")

    formatted = format_html(normalized)
    formatted = format_css(formatted)
    formatted = format_scripts(formatted)
    validate_scripts(formatted)

    if check_only:
        if formatted != normalized:
            offset = next((i for i, pair in enumerate(zip(formatted, normalized)) if pair[0] != pair[1]), min(len(formatted), len(normalized)))
            start = max(0, offset - 120)
            end = offset + 240
            print(f"silk.html is not consistently formatted near character {offset}.", file=sys.stderr)
            print("Expected:", repr(normalized[start:end]), file=sys.stderr)
            print("Produced:", repr(formatted[start:end]), file=sys.stderr)
            return 1
        print("silk.html HTML/CSS/JavaScript/GLSL formatting and JavaScript syntax: OK")
        return 0

    if formatted != normalized:
        # Repository policy is LF on every platform; avoid Windows CRLF being
        # interpreted as trailing whitespace by Git diff checks.
        HTML_PATH.write_bytes(formatted.encode("utf-8"))
        print("Formatted silk.html, including inline JavaScript and literal GLSL chunks.")
    else:
        print("silk.html is already formatted.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"format_html.py: {error}", file=sys.stderr)
        raise SystemExit(1)
