#!/usr/bin/env python3
# ================================================================================================
# Readability.py | C++ readability checks and token-preserving formatting.
# ================================================================================================

"""Check or format authored C++ whitespace without changing executable tokens.

The scanner understands comments, quoted literals, and raw strings. Documentation and declaration
checks for named definitions are conservative source heuristics; human review establishes comment accuracy.
"""

from __future__ import annotations

# ================================================================================================
# Imports & Globals
# ================================================================================================

import argparse
import bisect
import dataclasses
import pathlib
import re
import subprocess
import sys

# ================================================================================================
# Constants & Types
# ================================================================================================

ROOT = pathlib.Path(__file__).resolve().parents[1]  # Repository containing the maintained source files.
CLANG = pathlib.Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\bin\clang-format.exe")  # Default formatter.
TOKEN = re.compile(
    r'(?P<comment>//[^\n]*|/\*[\s\S]*?\*/)'
    r'|(?P<literal>(?:u8|u|U|L)?R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\([\s\S]*?\)(?P=delimiter)"'
    r'|(?:u8|u|U|L)?"(?:\\[\s\S]|[^"\\])*"|(?:u8|u|U|L)?\'(?:\\[\s\S]|[^\'\\])*\')'
    r'|(?P<word>[A-Za-z_]\w*|\d[\w.\']*)'
    r'|(?P<operator><=>|>>=|<<=|->\*|\.\.\.|::|->|\+\+|--|&&|\|\||==|!=|<=|>=|<<|>>|\+=|-=|\*=|/=|%=|&=|\|=|\^=|##|[^\s])'
)
CONTROL = {"if", "for", "while", "switch", "catch", "sizeof", "alignof", "decltype", "static_assert"}  # Non-function parentheses.


@dataclasses.dataclass(frozen=True)
class Token:
    """
    ################################################################################################
    @class       Token
    @brief      Immutable token spelling and source coordinates used by preservation checks.
    @details    Carries exact text, character offsets, zero-based line number, and lexer category.
    ################################################################################################
    """

    text: str  # Exact spelling used for executable-token comparison.
    start: int  # Character offset at the start of the token.
    end: int  # Exclusive character offset at the end of the token.
    line: int  # Zero-based source line used for spacing edits.
    kind: str  # Lexer category, including opaque comments and literals.


# ================================================================================================
# Lexical Analysis & Definition Discovery
# ================================================================================================


def tokens(source: str, comments: bool = False) -> list[Token]:
    """
    ################################################################################################
    @fn          tokens
    @brief      Scan C++ comments, quoted literals, words, and operators without rewriting their text.
    @details    Returns source-order tokens. Multiline raw strings remain one opaque literal.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.
    @param[in]  comments   Include comment tokens when true; otherwise return executable tokens only.

    @return     list[Token]: Requested source-order tokens with original spellings and locations.
    ################################################################################################
    """

    result = []  # Tokens included in the requested source view.
    newlines = [match.start() for match in re.finditer("\n", source)]  # Ordered line boundaries for efficient source locations.

    for match in TOKEN.finditer(source):
        kind = "comment" if match.group("comment") else "literal" if match.group("literal") else "code"  # Opaque-token classification.

        if kind != "comment" or comments:
            result.append(Token(match.group(), match.start(), match.end(), bisect.bisect_left(newlines, match.start()), kind))

    return result


def fingerprint(source: str) -> list[str]:
    """
    ################################################################################################
    @fn          fingerprint
    @brief      Build the exact non-comment token sequence used to detect executable changes.
    @details    Whitespace and comments are excluded; complete literal spellings remain significant.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.

    @return     list[str]: Exact executable token spellings, including literal contents.
    ################################################################################################
    """

    return [token.text for token in tokens(source)]


def definitions(source: str) -> list[tuple[str, str, int, int]]:
    """
    ################################################################################################
    @fn          definitions
    @brief      Locate named definitions and their matching closing braces conservatively.
    @details    Distinguishes named functions and types from common control blocks and lambda captures.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.

    @return     list[tuple[str, str, int, int]]: Kind, name, first line, and closing line.
    ################################################################################################
    """

    sequence = tokens(source)  # Source tokens with comments removed but literals retained.
    stack = []  # Open braces with their kind, name, and opening-token index.
    pairs = {}  # Matching parentheses used to distinguish functions from control blocks.
    parentheses = []  # Parenthesis indexes awaiting their closing token.
    result = []  # Named blocks and their declaration/closing line numbers.

    for index, token in enumerate(sequence):
        if token.text == "(":
            parentheses.append(index)
        elif token.text == ")" and parentheses:
            pairs[index] = parentheses.pop()
        elif token.text == "{":
            start = index - 1  # Beginning of the declaration or expression before this brace.

            while start >= 0 and sequence[start].text not in {";", "{", "}"}:
                start -= 1

            prefix = sequence[start + 1:index]  # Candidate block header, excluding its brace.
            words = [part.text for part in prefix]  # Header token spellings for structural classification.
            kind, name, line = "block", "", token.line  # Default for a non-definition brace.
            type_keyword = next((word for word in ("namespace", "struct", "enum", "class") if word in words), None)  # Possible named type.

            if type_keyword and "=" not in words:
                offset = words.index(type_keyword) + 1  # First token after the type/namespace keyword.

                if type_keyword == "enum" and offset < len(words) and words[offset] == "class":
                    offset += 1

                kind = type_keyword
                name = words[offset] if offset < len(words) else "anonymous"
                line = prefix[words.index(type_keyword)].line
            else:
                closing = index - 1  # A function body follows its parameter list or trailing qualifiers.

                while closing > start and sequence[closing].text in {"const", "noexcept", "override", "final", "&", "&&"}:
                    closing -= 1

                if closing <= start or sequence[closing].text != ")":
                    closing = None

                if closing is not None and closing in pairs:
                    opening = pairs[closing]  # Corresponding opening parameter parenthesis.
                    before = sequence[opening - 1].text if opening else ""  # Possible function name.
                    signature = sequence[start + 1:opening]  # Prefix that can contain lambda capture brackets.

                    if (
                        before not in CONTROL
                        and re.fullmatch(r"[A-Za-z_]\w*", before)
                        and not any(part.text in {"[", "]", "="} for part in signature)
                    ):
                        kind, name = "function", before
                        line = prefix[0].line if prefix else token.line

            stack.append((kind, name, line, index))
        elif token.text == "}" and stack:
            kind, name, line, opening = stack.pop()  # Completed block awaiting optional documentation checks.

            if kind != "block":
                result.append((kind, name, line, token.line))

    return result


# ================================================================================================
# Source Formatting
# ================================================================================================


def spacing(source: str) -> str:
    """
    ################################################################################################
    @fn          spacing
    @brief      Apply supplemental empty-line rules at source boundaries.
    @details    Protects multiline literals and preprocessor continuations while separating definitions and code stages.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.

    @return     str: Formatted source ending in one newline; protected literal content is unchanged.
    ################################################################################################
    """

    lines = source.splitlines()  # Source lines to edit only at token boundaries.
    sequence = tokens(source, comments=True)  # Includes documentation locations for attached headers.
    protected = set()  # Lines inside multiline literals must retain exact whitespace.

    for token in sequence:
        if token.kind == "literal" and "\n" in token.text:
            protected.update(range(token.line, token.line + token.text.count("\n") + 1))

    continuation = False  # Preprocessor continuations must retain their physical line boundaries.

    for index, line in enumerate(lines):
        if continuation or line.lstrip().startswith("#"):
            protected.add(index)
            continuation = line.rstrip().endswith("\\")

    before = {}  # Required empty-line counts before existing source lines.
    after = {}  # Required empty-line counts after completed source lines.

    for kind, name, first, last in definitions(source):
        if kind in {"function", "class", "struct", "enum", "namespace"}:
            header = first  # Documentation and banners remain attached to their declaration.
            cursor = first - 1  # Scan contiguous comments above the declaration.

            while cursor >= 0 and (not lines[cursor].strip() or lines[cursor].lstrip().startswith(("//", "/*", "*", "*/"))):
                if lines[cursor].strip():
                    header = cursor

                cursor -= 1

            if header > 0:
                before[header] = 2

            after[last] = 2

    code_lines = {}  # Significant spellings per physical line, excluding comments/literal interiors.

    for token in tokens(source):
        code_lines.setdefault(token.line, []).append(token.text)

    for line, words in code_lines.items():
        if line in protected:
            continue

        stripped = "".join(words)  # Only inspect standalone completed closing-block lines.

        if stripped in {"}", "};", "});", "});;"}:
            after[line] = max(after.get(line, 0), 1)

        if words and words[0] == "namespace" and line > 0:
            before[line] = max(before.get(line, 0), 1)
    # Separate control flow and final results from their preparation without splitting connected syntax.

    for line, words in code_lines.items():
        if line in protected or not words or words[0] not in {"if", "for", "while", "switch", "try", "return", "throw"}:
            continue

        previous = line - 1  # Keep an explanatory comment attached to its following statement.
        header = line

        while previous >= 0 and lines[previous].lstrip().startswith(("//", "/*", "*")):
            header = previous
            previous -= 1

        if previous >= 0 and lines[previous].strip() and not lines[previous].rstrip().endswith(("{", ":", "\\")):
            if not (words[0] == "while" and lines[previous].strip() == "}"):
                before[header] = max(before.get(header, 0), 1)
    # Recognize simple declarations; complex initializers remain under clang-format's control.

    declaration = re.compile(
        r"^\s*(?:(?:const|constexpr|static|inline)\s+)*"
        r"(?:auto|bool|int|double|float|std::[\w:]+(?:<[^;=]+>)?|[A-Z][\w:]*(?:<[^;=]+>)?)"
        r"(?:\s+const)?\s*[*&]*\s+\w+\s*[=;{,\[]"
    )
    previous_line = None  # Last significant source line, excluding standalone comments.

    for line, words in code_lines.items():
        if line in protected:
            previous_line = None

            continue

        if previous_line is not None and words[0] not in {"}", ";", ","}:
            previous = lines[previous_line]  # A completed declaration group separates from its use.

            if (
                previous.rstrip().endswith((";", "*/"))
                and declaration.match(previous)
                and ";" in code_lines[previous_line]
                and not declaration.match(lines[line])
            ):
                header = line  # Preserve the following operation's adjacent explanatory comments.

                while header > previous_line + 1 and lines[header - 1].lstrip().startswith(("//", "/*", "*")):
                    header -= 1

                before[header] = max(before.get(header, 0), 1)

        previous_line = line

    output = []  # Formatted lines; protected raw strings bypass blank-line normalization.
    pending = 0  # Requested separation following the preceding nonempty source line.
    after_opening = False  # Block openings override section spacing.
    standalone_opening = False  # A brace on its own line supplies its own visual separation.

    for index, line in enumerate(lines):
        if index in protected:
            output.append(line)
            pending = 0
            after_opening = False

            continue

        text = line.rstrip()  # Remove whitespace-only indentation outside literals.

        if not text:
            if after_opening:
                continue

            pending = min(2, max(pending, 1 + (len(output) > 0 and output[-1] == "")))

            if output and output[-1] != "":
                output.append("")
            elif output and (len(output) < 2 or output[-2] != ""):
                output.append("")

            continue

        requested = (0 if standalone_opening else 1) if after_opening else max(pending, before.get(index, 0))  # Opening-brace spacing takes priority.

        if text.strip() == "}" and output:
            previous = next((line for line in reversed(output) if line), "")  # Last nonempty output line.

            if previous.strip() == "}":
                while output and not output[-1]:
                    output.pop()

                requested = 0  # Nested closing braces stay together; separation follows the last brace.


        if output:
            existing = 0  # Current empty lines already present before this source line.

            for previous in reversed(output):
                if previous:
                    break

                existing += 1

            output.extend([""] * max(0, requested - existing))

        output.append(text)
        words = code_lines.get(index, [])  # Ignore trailing comments when recognizing an opening brace.
        after_opening = bool(words and words[-1] == "{")
        standalone_opening = after_opening and text.strip() == "{"
        pending = after.get(index, 0)

    while output and output[-1] == "":
        output.pop()

    return "\n".join(output) + "\n"


def authored_cpp() -> list[pathlib.Path]:
    """
    ################################################################################################
    @fn          authored_cpp
    @brief      Inventory maintained C++ through Git without traversing generated build trees.
    @details    Includes tracked and untracked App/Test source; excludes restored packages and generated bindings.

    @return     list[pathlib.Path]: Sorted, deduplicated maintained C++ source paths.
    ################################################################################################
    """

    tracked = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard"],
        cwd=ROOT,
        text=True,
        encoding="utf-8",
    ).splitlines()  # Git inventory, including maintained source not yet staged.

    return sorted({
        ROOT / name
        for name in tracked
        if pathlib.Path(name).suffix in {".c", ".cpp", ".h", ".hpp"}
        and name.startswith(("App/", "Test/"))
        and (ROOT / name).is_file()
        and not any(part in name.split("/") for part in ("packages", "x64", "Generated Files"))
    })


def formatted(source: str, filename: pathlib.Path, clang: pathlib.Path) -> str:
    """
    ################################################################################################
    @fn          formatted
    @brief      Run clang-format and supplemental spacing until the candidate is stable.
    @details    Checks executable token spellings after each pass and rejects changes or nonconvergence.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.
    @param[in]  filename   Source path used to locate the repository clang-format configuration.
    @param[in]  clang      Installed clang-format executable invoked without modifying the source path.

    @return     str: Stable formatting with the same executable token spellings as the input.

    @raises     ValueError: Executable tokens change or formatting does not converge.
    @raises     subprocess.CalledProcessError: clang-format fails.
    ################################################################################################
    """

    value = source  # Current candidate, including supplemental separation from the previous pass.

    for attempt in range(5):
        result = subprocess.run(
            [str(clang), "--style=file", "--assume-filename=" + str(filename)],
            input=value,
            text=True,
            capture_output=True,
            encoding="utf-8",
            check=True,
        )  # Formatter output, before supplemental separation.

        candidate = spacing(result.stdout)  # Alignment can change once new blank lines separate groups.

        if fingerprint(source) != fingerprint(candidate):
            raise ValueError(f"Executable tokens changed while formatting {filename}")

        if candidate == value:
            return candidate

        value = candidate

    raise ValueError(f"Formatting did not reach a stable result for {filename}")


# ================================================================================================
# Documentation Checks
# ================================================================================================


def documentation_findings(source: str) -> list[str]:
    """
    ################################################################################################
    @fn          documentation_findings
    @brief      Report mechanically detectable omissions in C++ documentation.
    @details    Checks file, namespace, and recognized type/function headers; prose accuracy still requires human review.

    @param[in]  source     C++ source text; quoted literals and comments are interpreted by the scanner.

    @return     list[str]: Missing-header descriptions; an empty list means no mechanical findings.
    ################################################################################################
    """

    findings = []  # Mechanical documentation omissions; prose accuracy remains a human check.
    sequence = tokens(source, comments=True)  # Source-order comments and code for attached-header lookup.

    if not any(token.kind == "comment" and "@file" in token.text for token in sequence[:8]):
        findings.append("missing @file header")

    for kind, name, first, last in definitions(source):
        preceding = [token for token in sequence if token.line < first]  # Tokens preceding the declaration.
        attached = []  # Contiguous comments immediately preceding this named definition.

        for token in reversed(preceding):
            if token.kind != "comment":
                break

            attached.append(token.text)

        # Anonymous scopes use a section name; named scopes use the namespace documentation tag.
        if kind == "namespace" and name == "anonymous":
            tag = "@name"
        else:
            tag = "@fn" if kind == "function" else "@" + kind


        if not any(tag in comment for comment in attached):
            findings.append(f"line {first + 1}: missing {tag} header for {name}")

    return findings


# ================================================================================================
# CLI (argparse)
# ================================================================================================


def main() -> int:
    """
    ################################################################################################
    @fn          main
    @brief      Run the readability command in read-only or explicit formatting mode.
    @details    Parses command-line options, checks maintained source, reports findings, and optionally writes formatting.

    @return     int: Zero when no findings remain; nonzero when a check reports findings.

    @note       Default mode is read-only. --format preserves the existing BOM and newline style.
    ################################################################################################
    """

    parser = argparse.ArgumentParser(description=__doc__)  # Command-line contract.

    parser.add_argument("--format", action="store_true", help="Apply C++ formatting; default is a read-only check.")
    parser.add_argument("--clang-format", type=pathlib.Path, default=CLANG, help="Explicit clang-format executable.")
    arguments = parser.parse_args()  # Selected mode and formatter path.

    if not arguments.clang_format.is_file():
        parser.error("clang-format was not found; supply --clang-format.")

    failures = []  # Files that differ from the repeatable formatter or retain obsolete documentation tags.
    paths = authored_cpp()  # Exact maintained C++ scope for this invocation.

    for path in paths:
        raw = path.read_bytes()  # Preserve existing BOM and line-ending preference on writes.
        source = raw.decode("utf-8-sig").replace("\r\n", "\n")
        result = formatted(source, path, arguments.clang_format)  # Expected formatting, verified against source tokens.

        failures.extend(str(path.relative_to(ROOT)) + ": " + finding for finding in documentation_findings(source))
        obsolete = any("@fcn" in token.text for token in tokens(source, comments=True) if token.kind == "comment")  # Obsolete documentation.

        if arguments.format and source != result:
            ending = "\r\n" if b"\r\n" in raw else "\n"  # Existing physical line-ending style.

            path.write_bytes((b"\xef\xbb\xbf" if raw.startswith(b"\xef\xbb\xbf") else b"") + result.replace("\n", ending).encode("utf-8"))
        elif source != result:
            failures.append(str(path.relative_to(ROOT)) + ": formatting differs")

        if obsolete:
            failures.append(str(path.relative_to(ROOT)) + ": obsolete @fcn documentation tag")

    for failure in failures:
        print(failure)

    print(f"Readability: {len(paths)} authored C++ files checked; {len(failures)} findings.")
    print("Header/declaration coverage and comment accuracy also require the documented human review.")

    return bool(failures)


# ================================================================================================
# Entry Point
# ================================================================================================

if __name__ == "__main__":
    sys.exit(main())
