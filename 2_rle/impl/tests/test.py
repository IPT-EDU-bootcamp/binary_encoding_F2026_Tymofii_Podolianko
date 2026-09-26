#!/usr/bin/env python3

import itertools
import logging
import os
import random
import string
from functools import partial
from subprocess import run
from typing import Iterable

RLE_PATH = os.environ.get("RLE_PATH", "rle")
RUN_MAX_LENGTH = 129

logger = logging.getLogger(__name__)


class RLEError(Exception):
    pass


class RLE:
    def __init__(self, path: str):
        self.path = path

    def encode(self, data: bytes) -> bytes:
        completed = run(self.path, capture_output=True, input=data)
        if completed.returncode != 0:
            raise RLEError(completed.stderr.decode())
        return completed.stdout

    def decode(self, data: bytes) -> bytes:
        completed = run((self.path, "--decode"), capture_output=True, input=data)
        if completed.returncode != 0:
            raise RLEError(completed.stderr.decode().strip())
        return completed.stdout


def random_bytes(length: int) -> bytes:
    return random.randbytes(length)


def repeat_bytes(b: bytes, count: int):
    return b * count


LENGTHS_OF_INTEREST = (
    1,
    10,
    100,
    RUN_MAX_LENGTH - 1,
    RUN_MAX_LENGTH,
    RUN_MAX_LENGTH + 1,
    2 * RUN_MAX_LENGTH - 1,
    2 * RUN_MAX_LENGTH,
    2 * RUN_MAX_LENGTH + 1,
)


def generate_repeating_bytes(lengths: Iterable[int]):
    for length in lengths:
        yield b"A" * length


def generate_nonrepeating_bytes(lengths: Iterable[int]):
    for length in lengths:
        yield bytes(
            itertools.islice(itertools.cycle(string.ascii_letters.encode()), length)
        )


def test_repeat_encoding(rle: RLE):
    for data in generate_repeating_bytes(LENGTHS_OF_INTEREST):
        logger.info("Testing repeating of %d bytes", len(data))
        assert data == rle.decode(rle.encode(data))


def test_nonrepeating_encoding(rle: RLE):
    for data in generate_nonrepeating_bytes(LENGTHS_OF_INTEREST):
        logger.info("Testing sequences of %d different bytes", len(data))
        assert data == rle.decode(rle.encode(data))


MIXED_PATTERNS = ("RN", "RN", "RRNN", "NRNR", "RNNR", "NRRR")
MIXED_PATTERN_SPECIFIER = {
    "R": partial(generate_repeating_bytes, LENGTHS_OF_INTEREST),
    "N": partial(generate_nonrepeating_bytes, LENGTHS_OF_INTEREST),
}


def test_mixed(rle: RLE):
    for pattern, zip_object in map(
        lambda pattern: (
            pattern,
            zip(
                *map(
                    lambda specifier: MIXED_PATTERN_SPECIFIER[specifier](),
                    pattern,
                )
            ),
        ),
        MIXED_PATTERNS,
    ):
        for components in zip_object:
            data = b"".join(components)
            logger.info(
                "Testing mixed sequence of %d bytes (pattern %s)", len(data), pattern
            )
            assert data == rle.decode(rle.encode(data))


if __name__ == "__main__":
    from argparse import ArgumentParser

    argparser = ArgumentParser()
    argparser.add_argument("-v", "--verbose", action="count", default=0)
    args = argparser.parse_args()
    if verbosity_level := args.verbose:
        logging.basicConfig(
            level=(
                logging.DEBUG
                if verbosity_level >= 4
                else logging.ERROR - verbosity_level * 10
            )
        )

    rle = RLE(RLE_PATH)
    test_repeat_encoding(rle)
    test_nonrepeating_encoding(rle)
    test_mixed(rle)
