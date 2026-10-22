"""
This module implements a test which makes two reads from a stream.
First read is less than one byte to set the ``bitpos``.
Second reads is up to some length.
The data read back is asserted to be exactly what was written before.
"""

import os
import random
from dataclasses import dataclass
from itertools import product

from bit_stream import BitStream, BitStreamMode, LibBitStream
from . import select, shift

MAX_READ_LENGTH = 8 * 8


@dataclass
class LibBitStreamTest:
    lib: LibBitStream

    def conditioned_random_read_stream(
        self, fd: int, bitpos: int, length: int
    ) -> tuple[BitStream, bytes]:
        """Truncate write random data to ``fd``
        to create a stream with specified ``bitpos``
        and reading up to ``length`` bits.

        :returns: a tuple

            :0: the stream
            :1: the random data bits which are expected
        """
        assert 0 <= bitpos < 8

        os.lseek(fd, 0, os.SEEK_SET)
        os.ftruncate(fd, 0)

        write_length = length + bitpos
        data = random.randbytes(write_length // 8 + (1 if write_length % 8 > 0 else 0))
        print("Writing", data.hex())
        with self.lib.fdopen(os.dup(fd), BitStreamMode.WRITE) as out_stream:
            out_stream.write(data, write_length)

        os.lseek(fd, 0, os.SEEK_SET)
        in_stream = self.lib.fdopen(os.dup(fd), BitStreamMode.READ)
        if bitpos:
            read_data = in_stream.read(bitpos)
            print("Read", read_data)
            assert read_data == bytes([data[0] & (1 << bitpos) - 1]), (
                f"{read_data[0]:08b} != {data[0] & (1 << bitpos) - 1:08b}",
            )
        expect_data = select(shift(data, bitpos), length)
        print("Expect next", expect_data)
        return in_stream, expect_data


def test(lib: LibBitStream):
    test = LibBitStreamTest(lib)
    memfd = os.memfd_create("")
    for bitpos, length in product(
        range(8),  # bitpos
        range(1, MAX_READ_LENGTH + 1),  # read length
    ):
        print(f"Reading {length} bits from stream with bitpos={bitpos}")
        stream, data = test.conditioned_random_read_stream(memfd, bitpos, length)
        assert (
            stream.cbit_stream.bitpos == bitpos
        ), f"{stream.cbit_stream.bitpos} != {bitpos}"
        read_data = stream.read(length)
        assert read_data == data, f"0x{read_data.hex()} != 0x{data.hex()}"
