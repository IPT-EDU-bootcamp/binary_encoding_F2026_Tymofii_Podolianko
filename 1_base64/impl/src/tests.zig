const std = @import("std");
const decoder = @import("decoder.zig");
const encoder = @import("encoder.zig");

test "some valid input must encode and decode without errors or data corruption" {
    const cases = [_][]const u8{
        "\xaa",
        "\x55",
        "\xaa\x55",
        "\x55\x55\xaa",
        "\x55\xaa\xff\x55",
        "a" ** 76,
        "a" ** 77,
        "\xff\x55" ** 50 ++ "\xff\x55",
        "\xff\x55" ** 50 ++ "\xff\x55\xff",
        "\xff\x55" ** 50 ++ "\xff\x55\xff\x55",
        "a" ** 150,
    };

    for (cases) |case| {
        var reader = std.Io.Reader.fixed(case);
        var encoded_writer = std.Io.Writer.Allocating.init(std.testing.allocator);

        defer encoded_writer.deinit();
        try encoder.encodeStream(&reader, &encoded_writer.writer);

        var decoded_writer = std.Io.Writer.Allocating.init(std.testing.allocator);
        defer decoded_writer.deinit();

        var encoded_reader = std.Io.Reader.fixed(encoded_writer.written());
        try decoder.decodeStream(&encoded_reader, &decoded_writer.writer, .{});
        try std.testing.expectEqualSlices(
            u8,
            case,
            decoded_writer.written(),
        );
    }

    var allocating_writer = std.Io.Writer.Allocating.init(std.testing.allocator);
    defer allocating_writer.deinit();
}
