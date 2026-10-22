"""
Test and supporting code for bit_stream library testing.
"""

import ctypes.util
from pathlib import Path

LIB_NAME = "bit_stream"
LIBBIT_STREAM_FALLBACK_PATH = Path("./libbit_stream.so")


def resolve_libbit_stream_path() -> str:
    lib_name = LIB_NAME
    lib_path = (
        ctypes.util.find_library(lib_name) or str(LIBBIT_STREAM_FALLBACK_PATH.resolve())
        if LIBBIT_STREAM_FALLBACK_PATH.exists()
        else None
    )
    if lib_path is None:
        raise RuntimeError(f"Shared library '{lib_name}' not found")
    return lib_path


def shift(bytes_: bytes, amount: int):
    if amount >= 8:
        bytes_ = bytes_[amount // 8 :]
        amount %= 8
    assert 0 <= amount <= 7
    if amount == 0:
        return bytes_
    carry = 0
    bytes_ = bytearray(bytes_)
    for i in range(len(bytes_) - 1, -1, -1):
        byte = bytes_[i]
        bytes_[i] = carry | (byte >> amount)
        carry = (byte & (1 << amount) - 1) << (8 - amount)
    return bytes(bytes_)


def select(bytes_: bytes, n_bits: int):
    if n_bits % 8 == 0:
        return bytes_[: n_bits // 8]
    byte_idx = n_bits // 8
    return bytes_[:byte_idx] + bytes([bytes_[byte_idx] & ((1 << n_bits % 8) - 1)])


def bit_sequence_string(bytes_: bytes, count: int) -> str:
    return "".join(map(lambda byte: "{:08b}".format(byte)[::-1], bytes_))[:count]
