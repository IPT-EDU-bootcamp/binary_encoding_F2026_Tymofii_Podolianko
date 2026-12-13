"""Python wrappers for bit_stream."""

from contextlib import AbstractContextManager
import ctypes
from enum import IntEnum
from typing import Self


class BitStreamMode(IntEnum):
    READ = 0
    WRITE = 1


class CBitStream(ctypes.Structure):
    mode: int
    bitpos: int
    backend_read: int
    backend_write: int
    backend_close: int
    backend_ctx: int
    write_buffered: int
    buffer: int

    _fields_ = (
        ("mode", ctypes.c_uint8),
        ("bitpos", ctypes.c_uint8),
        ("backend_read", ctypes.c_voidp),
        ("backend_write", ctypes.c_voidp),
        ("backend_close", ctypes.c_voidp),
        ("backend_ctx", ctypes.c_voidp),
        ("write_buffered", ctypes.c_uint8),
        ("buffer", ctypes.c_uint8),
    )


class BitStreamError(Exception):
    pass


class LibBitStream:
    def __init__(self, path: str):
        clib = ctypes.cdll.LoadLibrary(path)

        clib.OpenBitStream.argtypes = (
            ctypes.POINTER(CBitStream),
            ctypes.c_char_p,
            ctypes.c_int,
        )
        clib.OpenBitStream.restype = ctypes.c_int

        clib.ReadBitSequence.argtypes = (
            ctypes.POINTER(CBitStream),
            ctypes.POINTER(ctypes.c_char),
            ctypes.c_size_t,
        )
        clib.ReadBitSequence.restype = ctypes.c_size_t

        clib.WriteBitSequence.argtypes = (
            ctypes.POINTER(CBitStream),
            ctypes.POINTER(ctypes.c_char),
            ctypes.c_size_t,
        )
        clib.WriteBitSequence.restype = ctypes.c_size_t

        clib.CloseBitStream.argtypes = (ctypes.POINTER(CBitStream),)
        clib.CloseBitStream.restype = ctypes.c_int

        clib.OpenFdBitStream.argtypes = (
            ctypes.POINTER(CBitStream),
            ctypes.c_int,
            ctypes.c_int,
        )
        clib.OpenFdBitStream.restype = ctypes.c_int

        self.clib = clib

    def open(self, path: str, mode: BitStreamMode) -> BitStream:
        cbit_stream = CBitStream()
        if (err := self.clib.OpenBitStream(cbit_stream, path.encode(), mode)) != 0:
            raise BitStreamError(err)

        return BitStream(self, cbit_stream)

    def fdopen(self, fd: int, mode: BitStreamMode):
        cbit_stream = CBitStream()
        if (err := self.clib.OpenFdBitStream(cbit_stream, fd, mode)) != 0:
            raise BitStreamError(err)
        return BitStream(self, cbit_stream)


class BitStream(AbstractContextManager):
    def __init__(self, lib: LibBitStream, cbit_stream: CBitStream):
        self.lib = lib
        self.cbit_stream = cbit_stream

    def read(self, count: int) -> bytes:
        buffer = bytes(count // 8 + (1 if count % 8 > 0 else 0))
        if (
            bits_read := self.lib.clib.ReadBitSequence(
                self.cbit_stream,
                buffer,
                count,
            )
        ) != count:
            raise BitStreamError(
                f"read {bits_read} ({"".join(map(lambda byte: "{:08b}".format(byte)[::-1], buffer))[:bits_read]}) bits while expected {count}"
            )
        return bytes(buffer)

    def write(self, bits: bytes, count: int):
        if (
            bits_written := self.lib.clib.WriteBitSequence(
                self.cbit_stream,
                bits,
                count,
            )
        ) != count:
            raise BitStreamError(f"wrote {bits_written} bits while expected {count}")

    def close(self) -> None:
        close_fn = self.lib.clib.CloseBitStream
        if (err := close_fn(self.cbit_stream)) != 0:
            raise BitStreamError(f"CloseBitStream returned {err}")
        self.cbit_stream = None

    @property
    def closed(self) -> bool:
        return self.cbit_stream is None

    def __del__(self):
        if not self.closed:
            self.close()

    def __enter__(self) -> Self:
        return super().__enter__()

    def __exit__(self, exc_type, exc, tb):
        if not self.closed:
            self.close()
