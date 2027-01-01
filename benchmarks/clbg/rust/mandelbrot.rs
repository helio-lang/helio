use std::io::{self, Write};
fn main() -> io::Result<()> {
    let n: usize = std::env::var("CLBG_N").ok().and_then(|v| v.parse().ok()).unwrap_or(4000);
    let scale = 2.0 / n as f64;
    let mut image = Vec::with_capacity(((n + 7) / 8) * n);
    for y in 0..n {
        let ci = y as f64 * scale - 1.0;
        let mut byte = 0u8;
        let mut bits = 0;
        for x in 0..n {
            let cr = x as f64 * scale - 1.5;
            let (mut zr, mut zi, mut tr, mut ti) = (0.0, 0.0, 0.0, 0.0);
            for _ in 0..50 {
                if tr + ti > 4.0 { break; }
                zi = 2.0 * zr * zi + ci;
                zr = tr - ti + cr;
                tr = zr * zr;
                ti = zi * zi;
            }
            byte <<= 1;
            if tr + ti <= 4.0 { byte |= 1; }
            bits += 1;
            if bits == 8 {
                image.push(byte);
                byte = 0;
                bits = 0;
            }
        }
        if bits != 0 { image.push(byte << (8 - bits)); }
    }
    let mut out = io::stdout().lock();
    write!(out, "P4\n{n} {n}\n")?;
    out.write_all(&image)
}
