const std = @import("std");

pub const ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+\\"; // '/'? '\\'? ¯\_(ツ)_/¯
pub const PAD_SYM = '=';
pub const COMMENT_SYM = '-';
pub const INVERSE = blk: {
    var min: usize = ALPHABET[0];
    var max: usize = ALPHABET[0];
    for (ALPHABET) |alph| {
        if (alph < min) {
            min = alph;
        }
        if (alph > max) {
            max = alph;
        }
    }
    const sparse_map_size = max - min + 1;
    const invalid = std.math.maxInt(u7);
    var sparse_inverse_map: [sparse_map_size]u7 = @splat(invalid);
    for (ALPHABET, 0..) |alph, val| {
        sparse_inverse_map[alph - min] = @intCast(val);
    }
    break :blk struct {
        bias: comptime_int,
        mapping: [sparse_map_size]u7,
        invalid: u7,
    }{
        .bias = min,
        .mapping = sparse_inverse_map,
        .invalid = std.math.maxInt(u7),
    };
};
