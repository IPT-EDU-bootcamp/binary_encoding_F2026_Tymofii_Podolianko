const std = @import("std");
const configuration = @import("configuration");

const ALPHABET = @import("./coding.zig").ALPHABET;
const PAD_SYM = @import("./coding.zig").PAD_SYM;

const BLOCK_SIZE = blk: {
    if (configuration.LINE_LENGTH % 4 != 0) {
        @compileError("configure LINE_LENGTH to be a multiple of 4");
    }
    break :blk (configuration.LINE_LENGTH / 4) * 3;
};

pub fn encodeStream(reader: *std.Io.Reader, writer: *std.Io.Writer) !void {
    var buffer: [BLOCK_SIZE]u8 = undefined;
    var read: usize = try reader.readSliceShort(&buffer);

    while (read > 0) : (read = try reader.readSliceShort(&buffer)) {
        const rest = (read % 3);
        const n_blocks = read / 3;
        var encoded_block: [4]u8 = undefined;
        for (0..n_blocks) |block_idx| {
            const x1: u8 = buffer[block_idx * 3];
            const x2: u8 = buffer[block_idx * 3 + 1];
            const x3: u8 = buffer[block_idx * 3 + 2];

            const y1 = x1 >> 2;
            const y2 = ((x1 & 0b11) << 4) | (x2 >> 4);
            const y3 = ((x2 & 0b11_11) << 2) | (x3 >> 6);
            const y4 = (x3 & 0b11_11_11);

            encoded_block[0] = ALPHABET[y1];
            encoded_block[1] = ALPHABET[y2];
            encoded_block[2] = ALPHABET[y3];
            encoded_block[3] = ALPHABET[y4];
            try writer.writeAll(&encoded_block);
        }

        if (rest > 0) {
            const x1: u8 = buffer[n_blocks * 3];
            const x2: u8 = buffer[n_blocks * 3 + 1];
            encoded_block[0] = ALPHABET[x1 >> 2];
            encoded_block[1] = if (rest < 2)
                ALPHABET[(x1 & 0b11) << 4]
            else
                ALPHABET[((x1 & 0b11) << 4) | (x2 >> 4)];
            encoded_block[2] = if (rest == 1)
                PAD_SYM
            else
                ALPHABET[((x2 & 0b11_11) << 2)];
            encoded_block[3] = PAD_SYM;
            try writer.writeAll(&encoded_block);
        }
        try writer.writeByte('\n');
    }
    try writer.flush();
}
