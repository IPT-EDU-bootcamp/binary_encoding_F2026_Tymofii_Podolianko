const std = @import("std");
const zargs = @import("zargs");
const configuration = @import("configuration");
const encoder = @import("./encoder.zig");
const decoder = @import("./decoder.zig");

const ProgramMode = enum { decode, encode, info };

pub fn main(init: std.process.Init) !void {
    var argument_parser = zargs.newArgumentParser(
        .{
            .arguments = &.{
                zargs.Argument(ProgramMode){
                    .name = "mode",
                    .interrupts_parsing = true,
                },
            },
        },
    );
    const arguments = init.minimal.args;
    var arguments_iterator = arguments.iterate();
    _ = arguments_iterator.skip();
    const args = try argument_parser.parse_args(&arguments_iterator);

    const io = init.io;
    switch (args.mode) {
        .encode => try subcommandEncode(init.gpa, io, &arguments_iterator),
        .decode => try subcommandDecode(init.gpa, io, &arguments_iterator),
        .info => try subcommandInfo(init.gpa, io, &arguments_iterator),
    }
}

fn subcommandEncode(allocator: std.mem.Allocator, io: std.Io, arguments_iterator: *std.process.Args.Iterator) !void {
    var argument_parser = zargs.newArgumentParser(
        .{
            .arguments = &.{
                zargs.Argument([]const u8){
                    .name = "input-file",
                },
                zargs.Argument(?[]const u8){
                    .name = "output-file",
                },
            },
        },
    );
    const args = try argument_parser.parse_args(arguments_iterator);

    const input_file_path: []const u8 = args.@"input-file";
    const output_file_path: struct { value: []const u8, allocated: bool = false } = if (args.@"output-file") |output_file_path|
        .{
            .value = (output_file_path),
        }
    else
        .{
            .value = try std.fmt.allocPrint(
                allocator,
                "{s}{s}",
                .{ input_file_path, configuration.FILENAME_EXTENSION },
            ),
            .allocated = true,
        };
    defer if (output_file_path.allocated) allocator.free(output_file_path.value) else {};

    const input_file = try std.Io.Dir.cwd().openFile(io, input_file_path, .{ .mode = .read_only });
    defer input_file.close(io);

    var input_file_reader = input_file.reader(io, &.{});

    var output_file = try std.Io.Dir.cwd().createFile(io, output_file_path.value, .{
        .read = false,
        .truncate = true,
    });
    defer output_file.close(io);

    var output_file_writer = output_file.writer(io, &.{});

    try encoder.encodeStream(&input_file_reader.interface, &output_file_writer.interface);
}

fn subcommandDecode(_: std.mem.Allocator, io: std.Io, arguments_iterator: *std.process.Args.Iterator) !void {
    var argument_parser = zargs.newArgumentParser(
        .{
            .arguments = &.{
                zargs.Argument([]const u8){
                    .name = "input-file",
                },
                zargs.Argument([]const u8){
                    .name = "output-file",
                },
            },
        },
    );
    const args = try argument_parser.parse_args(arguments_iterator);

    const input_file_path: []const u8 = args.@"input-file";
    const output_file_path: []const u8 = args.@"output-file";

    const input_file = try std.Io.Dir.cwd().openFile(io, input_file_path, .{ .mode = .read_only });
    defer input_file.close(io);

    var input_file_reader = input_file.reader(io, &.{});

    var output_file = try std.Io.Dir.cwd().createFile(io, output_file_path, .{
        .read = false,
        .truncate = true,
    });
    defer output_file.close(io);

    var output_file_writer = output_file.writer(io, &.{});

    try decoder.decodeStream(
        &input_file_reader.interface,
        &output_file_writer.interface,
        .{ .enforce_line_length = true },
    );
    try output_file_writer.interface.flush();
}

fn subcommandInfo(_: std.mem.Allocator, _: std.Io, arguments_iterator: *std.process.Args.Iterator) !void {
    const coding = @import("coding.zig");
    const print = std.debug.print;

    var argument_parser = zargs.newArgumentParser(
        .{
            .arguments = &.{
                zargs.Argument(bool){ .name = "tables", .default = false },
            },
        },
    );
    const args = try argument_parser.parse_args(arguments_iterator);
    const print_tables: bool = args.tables;

    print("ALPHABET=\"{s}\"\n", .{coding.ALPHABET});
    print("PADDING_SYM=\"{c}\"\n", .{coding.PAD_SYM});
    print("INVERSE_MAPPING=\"{any}\"\n", .{coding.INVERSE.mapping});
    print("INVERSE_MAPPING_BIAS=\"{d}\"\n", .{coding.INVERSE.bias});
    print("INVERSE_MAPPING_INVALID=\"{d}\"\n", .{coding.INVERSE.invalid});
    print("FILENAME_EXTENSION=\"{s}\"\n", .{configuration.FILENAME_EXTENSION});
    print("LINE_LENGTH=\"{d}\"\n", .{configuration.LINE_LENGTH});

    if (print_tables) {
        print(
            \\Alphabet Table
            \\==============
            \\
        , .{});

        const columns = 4;
        const rows = coding.ALPHABET.len / columns;

        for (0..columns) |_| {
            print("Value Encoding\t", .{});
        }
        print("\n", .{});
        for (0..rows) |row| {
            for (0..columns) |col| {
                const value = col * rows + row;
                if (value < coding.ALPHABET.len) {
                    const sym = coding.ALPHABET[value];
                    print("{d:>5} {c:<10}", .{ value, sym });
                }
            }
            print("\n", .{});
        }
    }

    if (print_tables) {
        print(
            \\Decoding Table
            \\==============
            \\
        , .{});

        const columns = 4;
        const rows = coding.INVERSE.mapping.len / columns;

        for (0..columns) |_| {
            print("{s:>5} {s:<8}\t", .{ "Symbl", "Decoded" });
        }
        print("\n", .{});
        for (0..rows) |row| {
            for (0..columns) |col| {
                const sym_biased = col * rows + row;
                if (sym_biased < coding.INVERSE.mapping.len) {
                    const value = coding.INVERSE.mapping[sym_biased];
                    var value_repr: [3]u8 = undefined;
                    const value_repr_len = std.fmt.printInt(&value_repr, value, 10, .lower, .{});
                    print(
                        "{c:>5} {s:<10}",
                        .{
                            @as(u8, @truncate((sym_biased + coding.INVERSE.bias))),
                            if (value != coding.INVERSE.invalid) value_repr[0..value_repr_len] else "INVALID",
                        },
                    );
                }
            }
            print("\n", .{});
        }
    }
}

test {
    _ = encoder;
    _ = decoder;
    _ = @import("tests.zig");
}
