#!/usr/bin/env python3
# ================================================================================================
# TestReadability.py | Regression verification for the readability tooling.
# ================================================================================================

"""Verify that readability tooling preserves C++ syntax-sensitive source text."""
# ================================================================================================
# Imports & Globals
# ================================================================================================

import pathlib
import tempfile
import unittest
from unittest import mock

import Readability


# ================================================================================================
# Regression Tests
# ================================================================================================


class ReadabilityTest(unittest.TestCase):
    """
    ################################################################################################
    @class       ReadabilityTest
    @brief      Regression coverage for literal preservation, spacing, and documentation checks.
    @details    Uses in-memory C++ fixtures; the formatter integration case requires installed clang-format.
    ################################################################################################
    """


    def test_opaque_literals(self):
        """
        ################################################################################################
        @fn          test_opaque_literals
        @brief      Keep braces, comment markers, and blank lines inside literals unchanged.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'auto text = LR"tag(first {\n\n\n  // literal }\n{\n\nlast)tag";\n'
        result = Readability.spacing(source)  # Formatting must leave raw literal bytes unchanged.

        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))
        self.assertIn('first {\n\n\n  // literal }\n{\n\nlast', result)


    def test_connected_syntax(self):
        """
        ################################################################################################
        @fn          test_connected_syntax
        @brief      Keep else/catch and lambda closing syntax connected and token-equivalent.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = (
            'void example()\n{\n    if (ready) {\n        run();\n    } else {\n        stop();\n    }\n'
            '    invoke([]() {\n        run();\n    });\n}\n'
        )
        result = Readability.spacing(source)  # Supplemental spacing around connected control blocks.

        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))
        self.assertIn('} else {', result)
        self.assertIn('});', result)


    def test_definition_spacing(self):
        """
        ################################################################################################
        @fn          test_definition_spacing
        @brief      Use two genuinely empty lines between named function definitions.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'void first()\n{\n}\nvoid second()\n{\n}\n'

        self.assertIn('}\n\n\nvoid second', Readability.spacing(source))


    def test_standalone_opening_brace_has_no_blank_line(self):
        """
        ################################################################################################
        @fn          test_standalone_opening_brace_has_no_blank_line
        @brief      Standalone opening braces must have no following blank line, including before headers.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'namespace demo\n{\n\n\n/** @struct Item */\nstruct Item\n{\n    int value;\n};\n}\n'
        result = Readability.spacing(source)  # Opening and closing braces have independent spacing rules.

        self.assertIn('namespace demo\n{\n/** @struct', result)
        self.assertIn('struct Item\n{\n    int value;', result)
        self.assertNotIn('{\n\n', result)
        self.assertEqual(result, Readability.spacing(result))
        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))


    def test_opening_brace_with_trailing_comment(self):
        """
        ################################################################################################
        @fn          test_opening_brace_with_trailing_comment
        @brief      A trailing descriptor must not hide an opening block from the spacing rule.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'void example()\n{\n\n    for (auto item : items) { /* Current item */\n\n\n        use(item);\n    }\n}\n'
        result = Readability.spacing(source)  # Trailing comments are absent from significant code tokens.

        self.assertIn('{ /* Current item */\n\n        use(item);', result)
        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))


    def test_consecutive_closing_braces(self):
        """
        ################################################################################################
        @fn          test_consecutive_closing_braces
        @brief      Remove empty lines only between adjacent standalone closing braces.
        @details    Keep separation after the final brace and retain intervening comments.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'namespace demo\n{\nvoid first()\n{\n    if (ready) {\n        run();\n    }\n\n}\n\n\n}\nvoid next()\n{\n}\n'
        result = Readability.spacing(source)  # Adjacent closers form one uninterrupted closing sequence.

        self.assertIn('    }\n}\n}\n\n\nvoid next', result)
        self.assertEqual(result, Readability.spacing(result))
        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))

        commented = 'void run()\n{\n    if (ready) {\n        work();\n    }\n\n    // Retain this explanation.\n}\n'
        self.assertIn('}\n\n    // Retain', Readability.spacing(commented))


    def test_inventory_during_unstaged_moves(self):
        """
        ################################################################################################
        @fn          test_inventory_during_unstaged_moves
        @brief      Check moved source once while ignoring its deleted tracked path.
        @details    Simulate Git listing both the old location and the new untracked file.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)  # Isolated repository inventory; never edits application source.
            moved = root / 'App' / 'Workspace' / 'Moved.cpp'  # Existing destination of an unstaged move.

            moved.parent.mkdir(parents=True)
            moved.write_text('int example;\n', encoding='utf-8')

            inventory = 'App/Moved.cpp\nApp/Workspace/Moved.cpp\nApp/Workspace/Moved.cpp\n'

            with mock.patch.object(Readability, 'ROOT', root):
                with mock.patch.object(Readability.subprocess, 'check_output', return_value=inventory):
                    self.assertEqual(Readability.authored_cpp(), [moved])


    def test_idempotence(self):
        """
        ################################################################################################
        @fn          test_idempotence
        @brief      Repeated supplemental formatting must produce identical output.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'namespace demo\n{\nstruct Item\n{\n int value;\n};\nvoid run()\n{\n if (ready) {\n  work();\n }\n return;\n}\n}\n'
        result = Readability.spacing(source)  # First-pass result used as the next input.

        self.assertEqual(result, Readability.spacing(result))


    def test_lambda_is_not_named_function(self):
        """
        ################################################################################################
        @fn          test_lambda_is_not_named_function
        @brief      Do not infer documentation headers from callback or initializer braces.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'void outer() { auto callback = [this](int value) { run(value); }; auto item = make(Item{}); }'
        names = [(kind, name) for kind, name, first, last in Readability.definitions(source)]  # Named definitions only.

        self.assertEqual(names, [('function', 'outer')])


    def test_macro_continuation(self):
        """
        ################################################################################################
        @fn          test_macro_continuation
        @brief      Keep physical continuation lines intact in a multiline macro.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = '#define RUN() \\\n    if (ready) { \\\n        work(); \\\n    }\n'

        self.assertEqual(source, Readability.spacing(source))


    def test_comments_are_not_executable(self):
        """
        ################################################################################################
        @fn          test_comments_are_not_executable
        @brief      Ignore documentation edits while retaining exact literal and operator spellings.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        self.assertEqual(Readability.fingerprint('int count = 1; // old'), Readability.fingerprint('int count = 1; /* new */'))
        self.assertNotEqual(Readability.fingerprint('auto text = L"a b";'), Readability.fingerprint('auto text = L"ab";'))


    def test_missing_definition_documentation(self):
        """
        ################################################################################################
        @fn          test_missing_definition_documentation
        @brief      Report a named function without borrowing an earlier function's header.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = '/** @file sample.cpp */\n/** @fn first() */\nvoid first() {}\nvoid second() {}\n'
        findings = Readability.documentation_findings(source)  # Missing tag on the second definition.

        self.assertEqual(len(findings), 1)
        self.assertIn('second', findings[0])


    def test_named_namespace_documentation(self):
        """
        ################################################################################################
        @fn          test_named_namespace_documentation
        @brief      Require a namespace header on a named scope.
        @details    A named scope accepts @namespace and does not borrow an unrelated section tag.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = '/** @file sample.h */\nnamespace demo::ui {}\n'
        findings = Readability.documentation_findings(source)  # Missing namespace documentation.

        self.assertEqual(len(findings), 1)
        self.assertIn('missing @namespace', findings[0])
        documented = source.replace('namespace demo', '/** @namespace demo::ui */\nnamespace demo')

        self.assertEqual(Readability.documentation_findings(documented), [])


    def test_anonymous_namespace_and_alias_documentation(self):
        """
        ################################################################################################
        @fn          test_anonymous_namespace_and_alias_documentation
        @brief      Require an anonymous-scope section header without treating aliases as scopes.
        @details    Namespace aliases and using directives do not require namespace section banners.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = '/** @file sample.cpp */\nnamespace {}\n'

        self.assertIn('missing @name', Readability.documentation_findings(source)[0])
        documented = source.replace('namespace', '/** @name File-local helpers */\nnamespace')

        self.assertEqual(Readability.documentation_findings(documented), [])
        alias = '/** @file sample.cpp */\nnamespace fs = std::filesystem;\nusing namespace demo;\n'

        self.assertEqual(Readability.documentation_findings(alias), [])


    def test_type_documentation_tag(self):
        """
        ################################################################################################
        @fn          test_type_documentation_tag
        @brief      Require a type tag rather than accepting a function tag on a structure.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = '/** @file sample.h */\n/** @fn Item */\nstruct Item { int value; };\n'

        self.assertIn('missing @struct', Readability.documentation_findings(source)[0])


    @unittest.skipUnless(Readability.CLANG.is_file(), 'The installed clang-format is required for integration coverage.')
    def test_formatter_alignment_converges(self):
        """
        ################################################################################################
        @fn          test_formatter_alignment_converges
        @brief      Clang alignment and declaration spacing must stabilize within one invocation.
        @details    Checks the expected invariant with assertions; no normal user workspace is modified.

        @return     None: Assertion failures are reported by the unittest runner.
        ################################################################################################
        """

        source = 'void example() { int count = 1; consume(count); int longerName = 2; consume(longerName); }\n'
        filename = Readability.ROOT / 'App' / 'ReadabilityExample.cpp'  # Virtual path selects the repository style.
        result = Readability.formatted(source, filename, Readability.CLANG)  # Complete formatting pipeline.

        self.assertEqual(result, Readability.formatted(result, filename, Readability.CLANG))
        self.assertEqual(Readability.fingerprint(source), Readability.fingerprint(result))


# ================================================================================================
# Entry Point
# ================================================================================================

if __name__ == '__main__':
    unittest.main()
