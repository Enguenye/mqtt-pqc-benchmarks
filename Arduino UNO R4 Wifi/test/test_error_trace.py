import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from generate_error_trace import trace_headers


class ErrorTraceTests(unittest.TestCase):
    def test_error_alias_and_cleanup(self):
        trace, untrace = trace_headers("    BAD_FUNC_ARG = -173, /* comment */\n")
        self.assertIn("#define BAD_FUNC_ARG WC_ERR_TRACE(BAD_FUNC_ARG)", trace)
        self.assertIn("#define CONST_NUM_ERR_BAD_FUNC_ARG (-173)", trace)
        self.assertIn("#undef BAD_FUNC_ARG", untrace)
        self.assertIn("#undef CONST_NUM_ERR_BAD_FUNC_ARG", untrace)

    def test_limits_positive_codes_and_non_enum_text_excluded(self):
        text = "\n".join("    " + row for row in (
            "MIN_CODE_E = -1999,", "MAX_CODE_E = -96,",
            "WC_SPAN1_FIRST_E = -97,", "WOLFSSL_LAST_E = -500,",
            "SUCCESS = 1,", "// FAKE = -42,", "MEMORY_E = -125,"))
        trace, _ = trace_headers(text)
        self.assertEqual(trace.count("CONST_NUM_ERR_"), 1)
        self.assertIn("CONST_NUM_ERR_MEMORY_E", trace)

    def test_real_headers_cover_both_error_domains(self):
        source = Path(__file__).resolve().parents[2] / "wolfssl"
        text = "\n".join((source / name).read_text() for name in
                         ("wolfssl/wolfcrypt/error-crypt.h", "wolfssl/error-ssl.h"))
        trace, _ = trace_headers(text)
        for name in ("BAD_FUNC_ARG", "MEMORY_E", "PEER_KEY_ERROR", "WANT_READ"):
            self.assertIn(f"CONST_NUM_ERR_{name}", trace)
