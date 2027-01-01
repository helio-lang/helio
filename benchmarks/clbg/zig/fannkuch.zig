const std = @import("std");
extern "c" fn getenv([*:0]const u8) ?[*:0]const u8;
extern "c" fn strtoull([*:0]const u8, ?*?[*]u8, c_int) u64;
fn inputN(default: usize) usize {
    const value = getenv("CLBG_N") orelse return default;
    return @intCast(strtoull(value, null, 10));
}
extern "c" fn printf([*:0]const u8, ...) c_int;
pub fn main() !void {
    const n = inputN(10);
    if (n < 2) {
        _ = printf("0\nPfannkuchen(%zu) = 0\n", n);
        return;
    }
    const alloc = std.heap.c_allocator;
    const p = try alloc.alloc(usize, n);
    defer alloc.free(p);
    const work = try alloc.alloc(usize, n);
    defer alloc.free(work);
    const counts = try alloc.alloc(usize, n);
    defer alloc.free(counts);
    for (p, 0..) |*v, i| v.* = i;
    var active = n;
    var checksum: i64 = 0;
    var longest: i64 = 0;
    var sign: i64 = 1;
    while (true) {
        while (active > 1) {
            counts[active - 1] = active;
            active -= 1;
        }
        @memcpy(work, p);
        var flips: i64 = 0;
        while (work[0] != 0) {
            const k = work[0];
            var l: usize = 0;
            var r: usize = k;
            while (l < r) : ({ l += 1; r -= 1; }) {
                const tmp = work[l];
                work[l] = work[r];
                work[r] = tmp;
            }
            flips += 1;
        }
        longest = @max(longest, flips);
        checksum += sign * flips;
        sign = -sign;
        while (true) {
            if (active == n) {
                _ = printf("%lld\nPfannkuchen(%zu) = %lld\n", checksum, n, longest);
                return;
            }
            const first = p[0];
            for (0..active) |i| p[i] = p[i + 1];
            p[active] = first;
            counts[active] -= 1;
            if (counts[active] > 0) break;
            active += 1;
        }
    }
}
