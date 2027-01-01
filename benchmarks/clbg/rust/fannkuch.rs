fn main() {
    let n: usize = std::env::var("CLBG_N").ok().and_then(|v| v.parse().ok()).unwrap_or(10);
    if n < 2 {
        println!("0\nPfannkuchen({n}) = 0");
        return;
    }
    let mut p: Vec<usize> = (0..n).collect();
    let mut work = p.clone();
    let mut counts = vec![0usize; n];
    let (mut checksum, mut longest, mut sign) = (0i64, 0i64, 1i64);
    let mut active = n;
    loop {
        while active > 1 {
            counts[active - 1] = active;
            active -= 1;
        }
        work.copy_from_slice(&p);
        let mut flips = 0i64;
        while work[0] != 0 {
            let k = work[0];
            work[..=k].reverse();
            flips += 1;
        }
        longest = longest.max(flips);
        checksum += sign * flips;
        sign = -sign;
        loop {
            if active == n {
                println!("{checksum}\nPfannkuchen({n}) = {longest}");
                return;
            }
            let first = p[0];
            for i in 0..active { p[i] = p[i + 1]; }
            p[active] = first;
            counts[active] -= 1;
            if counts[active] > 0 { break; }
            active += 1;
        }
    }
}
