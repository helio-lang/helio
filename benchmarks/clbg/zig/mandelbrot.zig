const std = @import("std");
extern "c" fn getenv([*:0]const u8) ?[*:0]const u8;
extern "c" fn strtoull([*:0]const u8, ?*?[*]u8, c_int) u64;
fn inputN(default: usize) usize {
    const value = getenv("CLBG_N") orelse return default;
    return @intCast(strtoull(value, null, 10));
}
extern "c" fn write(fd: c_int, buf: [*]const u8, count: usize) isize;
fn writeAll(data: []const u8) !void {
    var pos: usize = 0;
    while (pos < data.len) {
        const n = write(1, data[pos..].ptr, data.len - pos);
        if (n <= 0) return error.WriteFailed;
        pos += @intCast(n);
    }
}
pub fn main() !void {
    @setFloatMode(.strict);
    const n = inputN(4000);
    const image = try std.heap.c_allocator.alloc(u8, ((n + 7) / 8) * n);
    defer std.heap.c_allocator.free(image);
    const scale: f64 = 2.0 / @as(f64, @floatFromInt(n));
    var pos: usize = 0;
    for (0..n) |y| {
        const ci = @as(f64, @floatFromInt(y)) * scale - 1.0;
        var byte: u8 = 0;
        var bits: usize = 0;
        for (0..n) |x| {
            const cr = @as(f64, @floatFromInt(x)) * scale - 1.5;
            var zr: f64 = 0;
            var zi: f64 = 0;
            var tr: f64 = 0;
            var ti: f64 = 0;
            var step: usize = 0;
            while (step < 50 and tr + ti <= 4.0) : (step += 1) {
                zi = 2.0 * zr * zi + ci;
                zr = tr - ti + cr;
                tr = zr * zr;
                ti = zi * zi;
            }
            byte <<= 1;
            if (tr + ti <= 4.0) byte |= 1;
            bits += 1;
            if (bits == 8) {
                image[pos] = byte;
                pos += 1;
                byte = 0;
                bits = 0;
            }
        }
        if (bits != 0) {
            image[pos] = byte << @intCast(8 - bits);
            pos += 1;
        }
    }
    var header: [80]u8 = undefined;
    const text = try std.fmt.bufPrint(&header, "P4\n{d} {d}\n", .{n,n});
    try writeAll(text);
    try writeAll(image);
}
