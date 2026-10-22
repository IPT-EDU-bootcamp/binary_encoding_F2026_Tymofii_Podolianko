"""
Common test entrypoint.
"""

from bit_stream import LibBitStream

from . import resolve_libbit_stream_path
from .test_fuzzy import test as test_fuzzy
from .test_two_read_all_bitpos import test as test_two_read_all_bitpos

lib = LibBitStream(resolve_libbit_stream_path())

for test in (test_two_read_all_bitpos, test_fuzzy):
    try:
        test(lib)
    except Exception as error:
        print(f"Test {test.__qualname__} failed:", error)
