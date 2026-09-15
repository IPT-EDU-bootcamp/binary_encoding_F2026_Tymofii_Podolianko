const std = @import("std");
const configuration = @import("configuration");

const ALPHABET = @import("./coding.zig").ALPHABET;
const PAD_SYM = @import("./coding.zig").PAD_SYM;
const COMMENT_SYM = @import("./coding.zig").COMMENT_SYM;
const LINE_LENGTH = configuration.LINE_LENGTH;
const INVERSE = @import("./coding.zig").INVERSE;

const WARNING_EXTRA_DATA = "Extra data after message; ignoring";
const ERROR_INCORRECT_INPUT_SYMBOL = "Incorrect input symbol"; // locatable
const ERROR_INCORRECT_LINE_LENGTH = "Incorrect line length";
const ERROR_INCORRECT_PADDING = "Incorrect padding usage"; // locatable
const TEXT_LINE = "line";
const TEXT_COLUMN = "col";
const TEMPLATE_LINE = TEXT_LINE ++ " {d}" ++ ": ";
const TEMPLATE_LINE_COL = TEXT_LINE ++ " {d}" ++ ", " ++ TEXT_COLUMN ++ " {d}: ";

const ERROR_TEMPLATE_INCORRECT_INPUT_SYMBOL = TEMPLATE_LINE_COL ++ ERROR_INCORRECT_INPUT_SYMBOL ++ " ('{c}')";
const ERROR_TEMPLATE_INCORRECT_LINE_LENGTH = TEMPLATE_LINE ++ ERROR_INCORRECT_LINE_LENGTH ++ " ({d})";
const ERROR_TEMPLATE_INCORRECT_PADDING = TEMPLATE_LINE_COL ++ ERROR_INCORRECT_PADDING;

const LineReader = @import("./line_reader.zig").LineReader;

const DecoderError = error{
    IncorrectInputSymbol,
    IncorrectInputLength,
    IncorrectPadding,
};

const DecoderOptions = struct {
    enforce_line_length: bool = false,
};

pub fn decodeStream(reader: *std.Io.Reader, writer: *std.Io.Writer, options: DecoderOptions) !void {
    var buffer: [LINE_LENGTH + 1]u8 = undefined;
    var line_start_reader = LineReader{
        .buffer = &buffer,
        .reader = reader,
    };

    var lineno: usize = 1;
    var message_end = false;
    while (try line_start_reader.next()) |line| : (lineno += 1) {
        if (line.len == 0) {
            continue;
        }
        if (line[0] == COMMENT_SYM) {
            continue;
        }
        if (message_end) {
            std.debug.print(WARNING_EXTRA_DATA ++ "\n", .{});
            return;
        }

        const unpadded_line = unpadded(line);
        if (unpadded_line.len < line.len) {
            message_end = true;
            if (unpadded_line.len % 4 == 0) {
                std.debug.print(ERROR_TEMPLATE_INCORRECT_PADDING ++ "\n", .{ lineno, unpadded_line.len });
                return error.IncorrectPaddingUsage;
            }
        }

        if (options.enforce_line_length and !message_end and line.len < LINE_LENGTH) {
            std.debug.print(ERROR_TEMPLATE_INCORRECT_LINE_LENGTH ++ "\n", .{ lineno, line.len });
            return error.IncorrectLineLength;
        }

        decodeLineWithErrorInfo(unpadded_line, writer, .{ .lineno = lineno }) catch |err| {
            switch (err) {
                DecoderError.IncorrectInputLength => {
                    std.debug.print(ERROR_TEMPLATE_INCORRECT_LINE_LENGTH ++ "\n", .{ lineno, line.len });
                    return if (options.enforce_line_length) error.IncorrectLineLength else DecoderError.IncorrectInputLength;
                },
                else => return err,
            }
        };
    }
}

fn unpadded(data: []const u8) []const u8 {
    if (data.len >= 1) {
        var len = data.len;
        if (data[len - 1] == PAD_SYM) len -= 1;
        if (len > 0 and data[len - 1] == PAD_SYM) len -= 1;
        return data[0..len];
    }
    return data;
}

fn decodeLineWithErrorInfo(
    line: []const u8,
    writer: *std.Io.Writer,
    context: struct { lineno: usize },
) !void {
    if (try decodeSliceToStream(line, writer)) |decoding_error_info| {
        switch (decoding_error_info) {
            .IncorrectInputSymbol => |info| {
                const col = info.offset + 1;
                switch (info.sym) {
                    PAD_SYM => {
                        std.debug.print(
                            ERROR_TEMPLATE_INCORRECT_PADDING ++ "\n",
                            .{ context.lineno, col },
                        );
                        return DecoderError.IncorrectPadding;
                    },
                    else => std.debug.print(
                        ERROR_TEMPLATE_INCORRECT_INPUT_SYMBOL ++ "\n",
                        .{ context.lineno, col, info.sym },
                    ),
                }
            },
            .IncorrectPadding => |info| {
                const col = info.offset + 1;
                std.debug.print(
                    ERROR_TEMPLATE_INCORRECT_PADDING ++ "\n",
                    .{ context.lineno, col },
                );
            },
            else => {},
        }
        return @errorFromInt(@intFromEnum(decoding_error_info));
    }
}

const DecodingErrorInfo = union(enum(@Int(.unsigned, @bitSizeOf(anyerror)))) {
    IncorrectInputSymbol: struct {
        offset: usize,
        sym: u8,
    } = @intFromError(DecoderError.IncorrectInputSymbol),
    IncorrectPadding: struct {
        offset: usize,
    } = @intFromError(DecoderError.IncorrectPadding),
    IncorrectInputLength: void = @intFromError(DecoderError.IncorrectInputLength),
};

pub fn decodeSliceToStream(buffer: []const u8, writer: *std.Io.Writer) !?DecodingErrorInfo {
    const blocks = buffer.len / 4;
    for (0..blocks) |block_idx| {
        var bytes_buffer: [3]u8 = undefined;
        inline for (0..4) |block_sym_idx| {
            const offset = block_idx * 4 + block_sym_idx;
            const sym = buffer[offset];
            const value: u8 = @intCast(decodeSymbol(sym) catch {
                return .{ .IncorrectInputSymbol = .{ .sym = sym, .offset = offset } };
            });
            switch (block_sym_idx) {
                // |765432 10|7654 3210|76 543210|
                // |543210|54 3210|5432 10|543210|
                0 => bytes_buffer[0] = value << 2,
                1 => {
                    bytes_buffer[0] |= value >> 4;
                    bytes_buffer[1] = (value & 0b00_11_11) << 4;
                },
                2 => {
                    bytes_buffer[1] |= (value >> 2);
                    bytes_buffer[2] = (value & 0b00_00_11) << 6;
                },
                3 => bytes_buffer[2] |= value,
                else => {},
            }
        }
        try writer.writeAll(&bytes_buffer);
    }

    // b1 b2 b3 -> B1   B2    B3    B4 ;
    // b1 b2    -> B1   B2    B'3   =  ; B'3 == xxxx00
    // b1       -> B1   B'2   =     =  ; B'2 == xx0000

    const partial = buffer.len % 4;
    if (partial > 0) {
        var bytes_buffer: [3]u8 = undefined;
        const offset = blocks * 4;
        const syms = buffer[offset .. offset + partial];

        if (partial > 1) {
            const sym_1 = syms[0];
            const val_1: u8 = decodeSymbol(sym_1) catch {
                return .{ .IncorrectInputSymbol = .{ .sym = sym_1, .offset = offset } };
            };
            const sym_2 = syms[1];
            const val_2: u8 = decodeSymbol(sym_2) catch {
                return .{ .IncorrectInputSymbol = .{ .sym = sym_2, .offset = offset } };
            };

            bytes_buffer[0] = val_1 << 2;
            bytes_buffer[0] |= val_2 >> 4;
            bytes_buffer[1] = val_2 << 4;

            if (partial > 2) {
                const sym_3 = syms[2];
                const val_3: u8 = blk: {
                    err: {
                        const value = decodeSymbol(sym_3) catch break :err;
                        if (value & 0b000011 == 0)
                            break :blk value;
                    }
                    return .{ .IncorrectInputSymbol = .{ .sym = sym_3, .offset = offset } };
                };
                bytes_buffer[1] |= val_3 >> 2;
            } else {
                if (val_2 & 0b001111 != 0)
                    return .{ .IncorrectInputSymbol = .{ .sym = sym_2, .offset = offset } };
            }

            try writer.writeAll(bytes_buffer[0 .. partial - 1]);
        } else return .{ .IncorrectInputLength = {} };
    }
    return null;
}

fn decodeSymbol(sym: u8) !u6 {
    if (sym >= INVERSE.bias) {
        const shifted = sym - INVERSE.bias;
        if (shifted < INVERSE.mapping.len) {
            const mapped = INVERSE.mapping[sym - INVERSE.bias];
            if (mapped != INVERSE.invalid) {
                return @truncate(mapped);
            }
        }
    }
    return DecoderError.IncorrectInputSymbol;
}

test "symbols in alphabet can be decoded; others lead to error" {
    for (0..std.math.maxInt(u8) + 1) |sym_| {
        const sym: u8 = @truncate(sym_);
        if (std.mem.findScalar(u8, ALPHABET, sym)) |_| {
            _ = try decodeSymbol(sym);
        } else {
            try std.testing.expectError(DecoderError.IncorrectInputSymbol, decodeSymbol(sym));
        }
    }
}
