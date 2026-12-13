"""
Fuzz-testing style stochastic test for bit read and write operations with configurable parameters.
Tests can be configured to perform reads or writes of random data from a single bit stream
in given number of sequential operations,
in chunks of randomly-chosen size in the given range.
"""

import os
import random
from dataclasses import dataclass, field
from typing import Sequence

from bit_stream import BitStreamMode, LibBitStream

from . import select, shift

TESTS_PER_GENERATION_CONFIG = 1000


@dataclass
class TestGenerationConfig:
    operation: BitStreamMode
    same_stream_operations_counts: Sequence[int]
    operation_size_selection_ranges: Sequence[tuple[int, int]]


TEST_GENERATION_CONFIGS = (
    TestGenerationConfig(
        operation=BitStreamMode.READ,
        same_stream_operations_counts=(1, 2, 3, 4, 5, 6, 7, 8),
        operation_size_selection_ranges=((1, 8), (8, 9), (1, 32)),
    ),
    TestGenerationConfig(
        operation=BitStreamMode.WRITE,
        same_stream_operations_counts=(1, 2, 3, 4, 5, 6, 7, 8),
        operation_size_selection_ranges=((1, 8), (8, 9), (1, 32)),
    ),
    TestGenerationConfig(
        operation=BitStreamMode.WRITE,
        same_stream_operations_counts=(
            1,
            2,
            3,
        ),
        operation_size_selection_ranges=((1, 8), (9, 20)),
    ),
)


@dataclass
class AllTestRunsContext:
    lib: LibBitStream

    backing_memfd: int = field(init=False, default_factory=lambda: os.memfd_create(""))

    def reset_file(self):
        os.lseek(self.backing_memfd, 0, os.SEEK_SET)
        os.ftruncate(self.backing_memfd, 0)

    def __del__(self):
        os.close(self.backing_memfd)

    def prepare_random_bits(self, count: int) -> tuple[int, bytes]:
        assert count > 0
        self.reset_file()
        bytes_ = select(
            random.randbytes(count // 8 + (1 if count % 8 > 0 else 0)),
            n_bits=count,
        )
        with os.fdopen(self.backing_memfd, mode="wb", closefd=False) as file:
            file.write(bytes_)
        os.lseek(self.backing_memfd, 0, os.SEEK_SET)
        return os.dup(self.backing_memfd), bytes_

    def prepare_write(self, count: int) -> tuple[int, bytes]:
        assert count > 0
        self.reset_file()
        return os.dup(self.backing_memfd), select(
            random.randbytes(count // 8 + (1 if count % 8 > 0 else 0)),
            n_bits=count,
        )


def test_operation(
    context: AllTestRunsContext,
    operation: BitStreamMode,
    operation_sizes: Sequence[int],
):
    match operation:
        case BitStreamMode.READ:
            test_operation_read(context, operation_sizes)
        case _:
            test_operation_write(context, operation_sizes)


def test_operation_read(
    context: AllTestRunsContext,
    operation_sizes: Sequence[int],
):
    total_size = sum(operation_sizes)
    fd, expect_bytes = context.prepare_random_bits(total_size)
    next_expect_bytes = expect_bytes
    try:
        with context.lib.fdopen(fd, BitStreamMode.READ) as in_stream:
            print(f"Testing read of {", ".join(map(str, operation_sizes))} bits")
            for operation_size in operation_sizes:
                read_bytes = in_stream.read(operation_size)
                assert read_bytes == select(
                    next_expect_bytes, operation_size
                ), f"{read_bytes.hex()} != {next_expect_bytes.hex()}"
                next_expect_bytes = shift(next_expect_bytes, operation_size)
    except Exception as error:
        print(
            f"Read sizes: '{" ".join(map(str, operation_sizes))}'",
        )
        print("Original data:", expect_bytes.hex())
        raise error


def test_operation_write(
    context: AllTestRunsContext,
    operation_sizes: Sequence[int],
):
    total_size = sum(operation_sizes)
    fd, expect_bytes = context.prepare_write(total_size)
    next_write = expect_bytes
    try:
        with context.lib.fdopen(fd, BitStreamMode.WRITE) as out_stream:
            for operation_size in operation_sizes:
                out_stream.write(next_write, operation_size)
                next_write = shift(next_write, operation_size)
        with os.fdopen(context.backing_memfd, mode="rb", closefd=False) as file:
            os.lseek(context.backing_memfd, 0, os.SEEK_SET)
            read_bytes = file.read()
        assert read_bytes == expect_bytes, f"{read_bytes.hex()} != {expect_bytes.hex()}"
    except Exception as error:
        print(
            f"Write sizes: '{" ".join(map(str, operation_sizes))}'",
        )
        print("Original data:", expect_bytes.hex())
        raise error


def test(lib: LibBitStream):
    context = AllTestRunsContext(lib)
    for generation_config in TEST_GENERATION_CONFIGS:
        for run in range(TESTS_PER_GENERATION_CONFIG):
            for (
                same_stream_operations_count
            ) in generation_config.same_stream_operations_counts:
                for (
                    operation_size_selection_range
                ) in generation_config.operation_size_selection_ranges:
                    operation_sizes = tuple(
                        random.randint(*operation_size_selection_range)
                        for _ in range(same_stream_operations_count)
                    )
                    print(
                        f"Start testing {generation_config.operation.name}: {operation_sizes}"
                    )
                    test_operation(
                        context, generation_config.operation, operation_sizes
                    )
