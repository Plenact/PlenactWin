# Plenact readability standard

**Established:** November 28, 2026  
**Scope:** Authored source, tests, build scripts, and UI/configuration files in PlenactWin  
**Status:** Initial adoption applied to maintained Windows sources, tests, build scripts, and UI/project configuration. Continue reviewing documentation accuracy as code evolves.

This standard makes code easier to read, review, share, and maintain. Vertical space, meaningful
comments, and consistent navigation through a file are part of the implementation's quality.
Formatting and documentation updates must preserve application behavior and stored data.

## 1. Scope and precedence

Apply these rules to maintained application and test code, including newly added files. Use each
language's legal syntax and established conventions rather than copying C++ punctuation into it.

Exclude generated code, generated bindings, restored packages, vendored third-party sources,
build outputs, binary assets, and frozen conformance fixtures. Preserve upstream attribution and
licenses. A style change must not alter executable logic, public interfaces, data schemas, fixture
values, or runtime text merely to accommodate comments.

The reference models are Justin's templates under `D:\Documents\Ref\Template\Style\Gcc` and
`D:\Documents\Ref\Template\Style\Work`, especially `source.cpp`, `source_cpp.h`, and
`style-cpp.h`. They demonstrate the intended presentation; their placeholder metadata, sample
logic, company names, and legal notices are not instructions to copy those values into Plenact.
This document records the project-specific decisions so contributors do not need those local paths.

## 2. Vertical spacing

Blank lines must be genuinely empty: no spaces, tabs, comment markers, or other text.

- Use **two blank lines** between complete function definitions, class/structure definitions, and
  major file sections. A definition's documentation banner belongs to that definition: place the
  two-line separation before its banner, not between the banner and the declaration.
- Put at least **one blank line before every namespace section**, including an anonymous namespace.
  Use two when it also begins a major file section or follows a completed definition.
- Put **no blank line after a standalone opening brace** (`{` on its own line). The brace
  already provides visual separation; the next declaration, comment, or statement follows directly.
- Keep **exactly one blank line after an opening brace that ends a code line**, such as
  `if (ready) {`. These opening-brace rules take priority over section/definition separation
  immediately inside a namespace or type.
- Put **one blank line after each completed block** inside a function before the next statement.
  Use two after a completed function, class, or structure as described above.
- Keep consecutive standalone closing-brace lines (`}` followed by `}`) adjacent with **no
  empty lines between them**. Apply the usual separation after the final brace; preserve any
  intervening comments or other statements.
- Separate declarations, preparation, checks, operations, and results with a blank line. Add
  spacing before control-flow groups and return paths where it makes the stages easier to follow.
- Expand nontrivial lambdas and callbacks. A callback containing declarations, checks, mutations,
  or several operations must not be compressed into one line.
- Keep independent statements on separate lines. Do not compress several declarations, setters,
  conditionals, or loops onto a single line to satisfy a column limit.
- Avoid leading/trailing blank lines in files and more than two consecutive blank lines.

Connected syntax remains connected: `} else {`, `} catch (...) {`, `} while (...);`, and `});`
finish or continue one construct. Apply the blank-line rule after the complete construct.
Initializer-list braces and JSON objects are not C++ statement blocks. Do not insert spacing that
breaks a macro continuation, string literal, preprocessor directive, or another language's syntax.

```cpp
    SYSTEMTIME localTime{};             /* Local date and time used for the activity record */

    GetLocalTime(&localTime);

    if (!isReady) {
        return;
    }

    std::wostringstream timestamp;      /* Builds the retained activity timestamp */

    // Format and save the record here.
```

## 3. Line layout and declarations

- Retain the repository's four-space indentation, space-based alignment, and 140-column C++ limit.
- Use approximately 100-column file and section banners, following the reference templates.
- Retain opening braces on separate lines for functions, classes, structures, and namespaces.
  Control statements follow the repository brace configuration.
- Align consecutive related assignments and trailing declaration comments when that improves
  scanning without producing long runs of padding or exceeding the column limit.
- Split variables into separate declarations when they have different meanings or need separate
  descriptors. Prefer one declaration per line, particularly for fields in structures/classes.
- Preserve line endings and encoding intentionally; remove trailing whitespace. Avoid unrelated
  encoding or whole-file line-ending churn during a focused change.

```cpp
    double availableHeight{};           /* Board content height in device-independent pixels */
    double maximumHeight{};             /* Maximum panel height permitted by the current viewport */
    bool   savePreference{};            /* Whether this completed interaction persists the chosen height */
```

## 4. File and section headers

Every maintained source file needs an appropriate file header describing its purpose and scope.
Use `@file`, `@brief`, and useful `@details` in C++ documentation. Include existing author, date,
revision, attribution, and legal information where applicable; do not invent historical dates,
claims of authorship, ownership, or assurances that no known issues exist.

```cpp
/**************************************************************************************************/
/** @file       Component.cpp
 *  @brief      One-sentence description of this component
 *  @details    Its responsibilities, important collaborators, and persistence or UI boundaries
 */
/**************************************************************************************************/
```

Use section banners for meaningful groupings, such as Includes, Definitions & Types, Variables,
Private Components, Function Declarations, and Function Definitions. Add subsections when useful.
Do not add empty sections simply because a reference template contains them.

## 5. Function, class, and structure documentation

**Use `@fn`, never `@fcn`, for function documentation.** Migrate existing function-header usages
as part of the adoption pass. Add one padding space after the shorter `@fn` tag so the
following header text stays in its original column. `@fn` is the agreed tag for compatibility with the editor's syntax
highlighting and Doxygen-style documentation conventions.

Document named functions and methods, constructors, and meaningful operators. Declarations in a
public interface should explain their contract; avoid duplicating a large implementation narrative
in both the declaration and definition. Document substantial callbacks at their registration point
when they carry important ownership, persistence, or interaction behavior.

```cpp
/**************************************************************************************************/
/** @fn         bool savePreference(double heightRatio)
 *  @brief      Persists the selected panel-height proportion
 *  @details    Describe actual persistence and failure behavior here.
 *
 *  @param[in]  heightRatio  Selected proportion of the available Board area
 *  @return     Whether the preference was saved
 */
/**************************************************************************************************/
```

Use `@class`, `@struct`, or `@enum` for the corresponding type; do not describe a type with `@fn`.
Explain what the type represents, who owns its data, and relevant invariants. Keep field-specific
explanations beside the fields.

```cpp
/**************************************************************************************************/
/** @struct     PanelPreference
 *  @brief      Retains the user's local panel-height choice
 *  @details    A zero ratio requests automatic content-fit sizing.
 */
/**************************************************************************************************/
struct PanelPreference
{
    double heightRatio{};              /* Saved fraction of the available Board area; zero selects automatic sizing */
};
```

Add `@param`, `@return`, `@pre`, `@post`, `@throws`, `@note`, or an explicit open issue where they
help explain the real contract. Include units, nullability, side effects, cancellation, threading,
and failure behavior when relevant. Do not add empty tags, placeholder `x` text, or a return-value
section to a function that has no return value. Preconditions and postconditions must match code.

### Namespace section headers

Place a compact documentation banner immediately above every maintained namespace block.
Use `@namespace` with the full qualified name for named scopes, and `@name` with a descriptive
anonymous-namespace label for file-local helper scopes. Include a brief purpose and useful
scope/ownership details, using the same banner width and aligned tag fields as function headers.
Preserve two blank lines before the banner and the agreed spacing inside the namespace.

```cpp
/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Desktop window declarations and shared state
 *  @details    Declares the window handlers and state used by Shell and feature implementations.
 */
/**************************************************************************************************/
namespace winrt::Plenact::implementation
{

    // Namespace contents.
}
```

An anonymous section can use `@name       Anonymous namespace (Component.cpp)` with a
file-specific description of its helpers. Do not add scope banners to `using namespace` imports
or namespace aliases such as `namespace fs = std::filesystem;`; keep aliases explained inline.
The C++ documentation check flags missing named and anonymous namespace headers; descriptions
and full-name accuracy still require human review. IDL namespace headers follow the same convention.

## 6. Declaration and definition descriptors

Provide a meaningful descriptor for **every authored variable declaration/definition**, including
local variables, fields, constants, static/global state, loop variables, and named compile-time
values. Add descriptors to `#define` values and explain feature switches and include guards where
their purpose is not already clear.

Prefer aligned trailing `/* ... */` comments for C++ variables and macros. Use a nearby explanatory
comment where a trailing comment would exceed the line limit or damage a multiline construct.
Document parameters with `@param`; explain captures and structured bindings beside their callback
or declaration rather than inserting comments that make the signature harder to read.

Descriptors explain the variable's **role**, units, ownership, lifetime, sentinel meaning, or
relationship to other data. They must add information beyond its type or repeat its name.

```cpp
    constexpr double maximumRatio = 0.85;   /* Leaves part of Day visible behind the panel */
    std::size_t      selectedIndex{};       /* Index in the currently displayed destination list */

    #define RESOURCE_ICON_ID 101            /* Main executable icon resource identifier */
```

Avoid comments such as `/* Boolean */`, `/* Value */`, or `/* Counter */`. A loop descriptor can
instead explain that its index identifies an action in a particular checklist. Update comments
when behavior changes; stale explanatory text is a defect, not harmless decoration.

## 7. Language-specific application

| File kind | Application of the standard |
| --- | --- |
| C/C++ headers and sources | Doxygen-style headers, section banners, vertical block spacing, and declaration descriptors. |
| PowerShell and batch scripts | Native comment syntax, documented parameters and side effects, and separate preparation, execution, and failure-handling stages. Use `::` for standalone batch comments; keep these label-style comments outside parenthesized command blocks. |
| XAML and XML | Legal XML comments, readable attribute layout, and clear separation between meaningful UI/project groups. |
| JSON | Preserve valid JSON and the existing schema. Use whitespace for readability; put explanations in adjacent Markdown documentation rather than adding comments or metadata keys. |
| JSONC workspace/editor files | Comments are permitted only where the consuming format explicitly supports them. Preserve editor behavior. |
| Markdown | Clear headings, short connected paragraphs, separated examples/lists, and accurate links. |
| Other maintained languages | Follow the equivalent language-specific reference template while preserving syntax and runtime semantics. |

The presence of Swift, Python, or other templates does not expand this pass into another repository
or the iOS application automatically. Cross-client adoption can use this standard as a starting point.

## 8. Repeatability and tooling

The root `.clang-format` remains the C++ formatter configuration. Configure VS Code and other
editors to use that file. Keep the formatter version consistent with the project's Visual Studio
LLVM toolchain and review a formatting diff before accepting it.

The initial adoption sets `SeparateDefinitionBlocks: Always` and
`AllowShortLambdasOnASingleLine: None`. The standard-library Python tool
[`Tools/Readability.py`](../Tools/Readability.py) runs clang-format and supplemental lexical
spacing rules until the result is stable. It protects multiline literals and preprocessor
continuations and compares exact non-comment C++ token spellings before accepting its output.

From the repository root:

```powershell
# Read-only check of maintained C++ whitespace and mechanical documentation coverage.
python .\Tools\Readability.py

# Explicitly apply formatting; this does not generate or rewrite documentation prose.
python .\Tools\Readability.py --format

# Verify preservation boundaries in the formatter itself.
python -m unittest discover -s Tools -p 'Test*.py'
```

The default formatter path uses Visual Studio 2022 Community's installed LLVM tools. Supply
`--clang-format "C:\path\to\clang-format.exe"` when using another installation. Python 3.10+
is required; no Python packages need to be installed. Use the same clang-format version for
repeatable results across contributors.

**Enforced mechanically:** C++ formatter output, supplemental block/control-flow/declaration-group
spacing, missing `@file` and named-definition tags, and obsolete `@fcn` comment tags. Named-definition
detection is a conservative lexer heuristic, not a full compiler AST. The check covers maintained
C++ under App and Test, including new untracked source files; it excludes generated/package trees.

**Requires human review:** declaration/parameter/capture coverage, comment accuracy, units, ownership,
public-interface contracts, meaningful section boundaries, and other languages' presentation. The
tool does not claim to verify those semantic qualities or to implement a CI gate. Review long and
multiline declarations with their adjacent descriptors, as well as short trailing comments.

Run the check after formatting to verify idempotence. Syntax-aware native checks and builds remain
necessary: token comparison is a useful safeguard, not a proof of all preprocessor or runtime
behavior. See [`Tools/README.md`](../Tools/README.md) for tool scope and verification details.

## 9. Adoption and verification

Make the initial cleanup a dedicated readability/documentation change, separate from feature work.
Preserve uncommitted work and review any unexpected generated-file, dependency, schema, or asset diff.

Before completing the pass:

- Review spacing inside functions as well as between definitions.
- Confirm that function headers use `@fn` and type headers describe their proper kind.
- Review declaration descriptors and headers for accuracy, useful detail, and stale placeholders.
- Confirm genuinely empty blank lines, valid encodings, and an idempotent formatting/checking pass.
- Inspect the diff for unchanged executable tokens and unintended data/build-setting changes;
  account explicitly for any necessary formatter or checking-tool additions.
- Run `git diff --check`.
- Run the documented Debug build and model regression suite from the repository root:

  ```powershell
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
  ```

Build and tests supplement review; neither alone proves that a formatting change preserves all
behavior. Record what was checked and any remaining exceptions in the change description.

Use **Verification:** in commit messages and reports. Do not label these checks Validation.
