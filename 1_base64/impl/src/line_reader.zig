const std = @import("std");

const NEWLINE_SYM = '\n';

fn bufferNextFromReader(
    buffer: []u8,
    reader: *std.Io.Reader,
    count: usize,
) !usize {
    const moved_count = buffer.len - count;
    if (moved_count < buffer.len) {
        @memmove(
            buffer[0..moved_count],
            buffer[count..],
        );
        return try reader.readSliceShort(buffer[moved_count..]);
    } else {
        return try reader.readSliceShort(buffer);
    }
}

pub const LineReader = struct {
    reader: *std.Io.Reader,
    buffer: []u8,
    in_buffer: usize = 0,
    did_read: bool = false,
    reader_eos: bool = false,

    pub fn next(self: *@This()) !?[]u8 {
        return if (self.did_read) {
            const next_line = try self.shiftInNextLineStart() orelse return null;
            const next_line_no_newline = if (std.mem.findScalar(u8, next_line, NEWLINE_SYM)) |newline_pos|
                next_line[0..newline_pos]
            else
                next_line;
            return next_line_no_newline;
        } else {
            const read = try self.reader.readSliceShort(self.buffer);
            if (read == 0) {
                return null;
            }
            self.did_read = true;
            self.in_buffer = read;
            if (std.mem.findScalar(u8, self.buffer[0..read], NEWLINE_SYM)) |newline_pos| {
                const read_out = newline_pos;
                return self.buffer[0..read_out];
            }
            return self.buffer[0..read];
        };
    }

    fn shiftInNextLineStart(self: *@This()) !?[]u8 {
        var in_buffer = self.in_buffer;
        while (in_buffer > 0) {
            if (std.mem.findScalar(u8, self.buffer[0..in_buffer], NEWLINE_SYM)) |newline_pos| {
                const shift_out = newline_pos + 1;
                const read = try self.bufferShiftOut(shift_out);
                in_buffer = in_buffer + read - shift_out;
                self.in_buffer = in_buffer;
                return self.buffer[0..in_buffer];
            } else {
                in_buffer = try self.bufferShiftOut(self.buffer.len);
                continue;
            }
        }
        return null;
    }

    fn bufferShiftOut(self: *@This(), count: usize) !usize {
        if (self.reader_eos) {
            return 0;
        }
        const read = try bufferNextFromReader(self.buffer, self.reader, count);
        if (read < count)
            self.reader_eos = true;
        return read;
    }
};
