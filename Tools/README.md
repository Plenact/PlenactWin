# Readability tooling

`Readability.py` maintains the C++ whitespace rules in the
[Plenact readability standard](../Doc/Readability-Standard.md).
It requires Python 3.10+ and an installed clang-format; no Python dependencies are needed.

From the repository root:

```powershell
python .\Tools\Readability.py
python .\Tools\Readability.py --format
python -m unittest discover -s Tools -p 'Test*.py'
```

The default command is read-only and returns a nonzero exit status for findings.
`--format` writes formatting changes while retaining each file's UTF-8 BOM and newline convention.
To select a different formatter installation, pass `--clang-format "C:\path\to\clang-format.exe"`.
Use the same formatter version when comparing results across machines.

The tool inventories tracked and untracked maintained C++ files under App and Test through Git.
It excludes generated bindings and package/build trees. Comments and string literals are lexed
separately. Raw-string contents and preprocessor continuation lines are protected; exact non-comment
token spellings must remain identical. Formatting iterates to stability because inserted blank
lines affect clang-format's alignment groups. Nonconvergence or a token change stops the operation.
The command is file-by-file, so review earlier edits if a later file reports an error.

The documentation check flags missing file headers, namespace section headers, and headers on
recognized named definitions,
and obsolete function tags. Definition detection is deliberately conservative. Declaration and
parameter coverage, prose accuracy, contracts, units, and meaningful section organization require
human review. The formatter does not generate comments or change other file formats.

`TestReadability.py` exercises literals, connected control syntax, macro continuations, definition
spacing, idempotence, callback classification, and namespace/alias documentation boundaries. Application verification remains:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
```

For a broad readability change, also compare C++ tokens against the pre-change source, parse
PowerShell with its native parser, and compare XML/JSON trees and configuration values. Build the
standalone launcher when its source changes. Keep frozen fixtures, generated release artifacts,
restored packages, binary media, attribution, and licenses outside the formatting pass.
