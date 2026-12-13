#!/usr/bin/env python3
import ctypes.util
from pathlib import Path
from typing import Protocol

from bit_stream import BitStreamMode, LibBitStream
from argparse import ArgumentParser

LIBBIT_STREAM_FALLBACK_PATH = Path("./libbit_stream.so")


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


class WriteArgs(Protocol):
    path: str
    bits: str
    sizes: list[int]
    hex: bool


class ReadArgs(Protocol):
    path: str
    count: list[int]


class App:
    def __init__(self):
        lib_name = "bit_stream"
        lib_path = (
            ctypes.util.find_library(lib_name)
            or str(LIBBIT_STREAM_FALLBACK_PATH.resolve())
            if LIBBIT_STREAM_FALLBACK_PATH.exists()
            else None
        )
        if lib_path is None:
            raise RuntimeError(f"Shared library '{lib_name}' not found")
        self.lib: LibBitStream = LibBitStream(lib_path)

    def run(self):
        argparser = ArgumentParser()
        subparsers = argparser.add_subparsers(required=True)

        write_parser = subparsers.add_parser("write")
        write_parser.add_argument("path", type=str)
        write_parser.add_argument("bits", type=str)
        write_parser.add_argument(
            "-s", "--sizes", required=False, default=None, type=int, nargs="+"
        )
        write_parser.add_argument("-H", "--hex", action="store_true")
        write_parser.set_defaults(func=self.write)

        read_parser = subparsers.add_parser("read")
        read_parser.add_argument("path", type=str)
        read_parser.add_argument("count", type=int, nargs="+")
        read_parser.set_defaults(func=self.read)

        args = argparser.parse_args()
        args.func(args)

    def write(self, args: WriteArgs):
        bit_string = args.bits.replace("_", "")
        if args.hex:
            bits_bytes = bytes.fromhex(bit_string)
            bit_string_length = len(bits_bytes * 8)
        else:
            bit_string_length = len(bit_string)
            bits_bytes = int(bit_string[::-1], 2).to_bytes(
                length=(
                    bit_string_length // 8 + (1 if bit_string_length % 8 > 0 else 0)
                ),
                byteorder="little",
            )
        with self.lib.open(args.path, BitStreamMode.WRITE) as out_stream:
            if (sizes := args.sizes) is not None:
                next_bytes = bits_bytes
                for size in sizes:
                    out_stream.write(
                        next_bytes,
                        size,
                    )
                    print(
                        f"Writing: [{size}]",
                        "".join(
                            map(lambda byte: "{:08b}".format(byte)[::-1], next_bytes)
                        )[:size],
                    )
                    next_bytes = shift(next_bytes, size)
            else:
                out_stream.write(
                    bits_bytes,
                    bit_string_length,
                )

    def read(self, args: ReadArgs):
        with self.lib.open(args.path, BitStreamMode.READ) as in_stream:
            for count in args.count:
                bits = in_stream.read(count)
                print(
                    f"{bits.hex()} ({"".join(map(lambda byte: "{:08b}".format(byte)[::-1], bits))[:count]})"
                )
                print(in_stream.cbit_stream.bitpos)


if __name__ == "__main__":
    app = App()
    app.run()
