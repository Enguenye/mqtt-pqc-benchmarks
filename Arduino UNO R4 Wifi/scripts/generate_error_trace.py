"""Windows equivalent of wolfSSL's support/gen-debug-trace-error-codes.sh.

Generate into the project build directory, never the shared wolfSSL checkout.
"""
import re


def trace_headers(text):
    trace = ["#ifndef WOLFSSL_DEBUG_TRACE_ERROR_CODES_H",
             "#define WOLFSSL_DEBUG_TRACE_ERROR_CODES_H"]
    untrace = ["#ifdef WOLFSSL_DEBUG_TRACE_ERROR_CODES_H",
               "#undef WOLFSSL_DEBUG_TRACE_ERROR_CODES_H"]
    for name, value in re.findall(
            r"^\s+([A-Z][A-Z0-9_]+)\s*=\s*(-[0-9]+)(?=[,\s]|$)", text, re.M):
        if name in ("MIN_CODE_E", "MAX_CODE_E") or re.fullmatch(
                r"WC.*(?:MIN_CODE_E|MAX_CODE_E|_FIRST_E|_LAST_E)|"
                r"WOLFSSL.*(?:_FIRST_E|_LAST_E)", name):
            continue
        trace.extend([f"#define {name} WC_ERR_TRACE({name})",
                      f"#define CONST_NUM_ERR_{name} ({value})"])
        untrace.extend([f"#undef {name}", f"#undef CONST_NUM_ERR_{name}"])
    return "\n".join(trace + ["#endif", ""]), "\n".join(untrace + ["#endif", ""])


def generate(source, output):
    text = "\n".join((source / name).read_text() for name in
                     ("wolfssl/wolfcrypt/error-crypt.h", "wolfssl/error-ssl.h"))
    trace, untrace = trace_headers(text)
    target = output / "wolfssl"
    target.mkdir(parents=True, exist_ok=True)
    (target / "debug-trace-error-codes.h").write_text(trace)
    (target / "debug-untrace-error-codes.h").write_text(untrace)
