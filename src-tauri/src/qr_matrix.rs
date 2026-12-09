// Minimal, zero-dependency ISO 18004 QR Code encoder (Byte mode, ECC Level L, Versions 1..4, up to 78 bytes).

pub struct QrMatrix {
    pub size: usize,
    pub bits: String, // row-major '1' (dark) / '0' (light), length == size * size
}

const GF_POLY: u16 = 0x11D;

fn gf_mul(mut a: u8, mut b: u8) -> u8 {
    let mut res = 0u8;
    for _ in 0..8 {
        if (b & 1) != 0 {
            res ^= a;
        }
        let hi = (a & 0x80) != 0;
        a <<= 1;
        if hi {
            a ^= (GF_POLY & 0xFF) as u8;
        }
        b >>= 1;
    }
    res
}

fn rs_generator(degree: usize) -> Vec<u8> {
    let mut poly = vec![1u8];
    let mut root = 1u8;
    for _ in 0..degree {
        let mut next = vec![0u8; poly.len() + 1];
        for (i, &c) in poly.iter().enumerate() {
            next[i] ^= c;
            next[i + 1] ^= gf_mul(c, root);
        }
        poly = next;
        root = gf_mul(root, 2);
    }
    poly
}

fn rs_compute_ecc(data: &[u8], ec_len: usize) -> Vec<u8> {
    let gen = rs_generator(ec_len);
    let mut rem = vec![0u8; ec_len];
    for &byte in data {
        let factor = byte ^ rem[0];
        rem.rotate_left(1);
        rem[ec_len - 1] = 0;
        if factor != 0 {
            for i in 0..ec_len {
                rem[i] ^= gf_mul(gen[i + 1], factor);
            }
        }
    }
    rem
}

fn format_bits_ecc_l(mask: u8) -> u16 {
    // ECC Level L = 01
    let data = (0b01u16 << 3) | ((mask as u16) & 0b111);
    let mut rem = data << 10;
    for i in (10..15).rev() {
        if ((rem >> i) & 1) != 0 {
            rem ^= 0x537 << (i - 10);
        }
    }
    ((data << 10) | rem) ^ 0x5412
}

fn mask_bit(mask: u8, r: usize, c: usize) -> bool {
    match mask {
        0 => (r + c) % 2 == 0,
        1 => r % 2 == 0,
        2 => c % 3 == 0,
        3 => (r + c) % 3 == 0,
        4 => ((r / 2) + (c / 3)) % 2 == 0,
        5 => ((r * c) % 2) + ((r * c) % 3) == 0,
        6 => (((r * c) % 2) + ((r * c) % 3)) % 2 == 0,
        _ => (((r + c) % 2) + ((r * c) % 3)) % 2 == 0,
    }
}

fn place_finder(grid: &mut [Vec<bool>], is_fn: &mut [Vec<bool>], r0: isize, c0: isize) {
    let n = grid.len() as isize;
    for dr in -1..=7 {
        for dc in -1..=7 {
            let r = r0 + dr;
            let c = c0 + dc;
            if r < 0 || c < 0 || r >= n || c >= n {
                continue;
            }
            let dark = dr >= 0
                && dr <= 6
                && dc >= 0
                && dc <= 6
                && (dr == 0
                    || dr == 6
                    || dc == 0
                    || dc == 6
                    || (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4));
            grid[r as usize][c as usize] = dark;
            is_fn[r as usize][c as usize] = true;
        }
    }
}

fn place_alignment(grid: &mut [Vec<bool>], is_fn: &mut [Vec<bool>], cr: usize, cc: usize) {
    for dr in -2isize..=2 {
        for dc in -2isize..=2 {
            let r = (cr as isize + dr) as usize;
            let c = (cc as isize + dc) as usize;
            let dist = dr.abs().max(dc.abs());
            grid[r][c] = dist == 2 || dist == 0;
            is_fn[r][c] = true;
        }
    }
}

fn write_format_bits(grid: &mut [Vec<bool>], is_fn: &mut [Vec<bool>], fmt: u16) {
    let n = grid.len();
    let bit = |i: usize| ((fmt >> i) & 1) != 0;
    // Around top-left finder
    for i in 0..=5 {
        grid[8][i] = bit(14 - i);
        is_fn[8][i] = true;
    }
    grid[8][7] = bit(8);
    is_fn[8][7] = true;
    grid[8][8] = bit(7);
    is_fn[8][8] = true;
    grid[7][8] = bit(6);
    is_fn[7][8] = true;
    for i in 0..=5 {
        grid[5 - i][8] = bit(5 - i);
        is_fn[5 - i][8] = true;
    }
    // Split along bottom-left & top-right
    for i in 0..7 {
        grid[n - 1 - i][8] = bit(14 - i);
        is_fn[n - 1 - i][8] = true;
    }
    for i in 0..8 {
        grid[8][n - 8 + i] = bit(7 - i);
        is_fn[8][n - 8 + i] = true;
    }
}

fn penalty_score(grid: &[Vec<bool>]) -> usize {
    let n = grid.len();
    let mut score = 0usize;
    // Rule 1: adjacent runs >= 5
    for r in 0..n {
        let mut run = 1usize;
        for c in 1..n {
            if grid[r][c] == grid[r][c - 1] {
                run += 1;
            } else {
                if run >= 5 {
                    score += run - 2;
                }
                run = 1;
            }
        }
        if run >= 5 {
            score += run - 2;
        }
    }
    for c in 0..n {
        let mut run = 1usize;
        for r in 1..n {
            if grid[r][c] == grid[r - 1][c] {
                run += 1;
            } else {
                if run >= 5 {
                    score += run - 2;
                }
                run = 1;
            }
        }
        if run >= 5 {
            score += run - 2;
        }
    }
    // Rule 2: 2x2 blocks
    for r in 0..(n - 1) {
        for c in 0..(n - 1) {
            let v = grid[r][c];
            if grid[r][c + 1] == v && grid[r + 1][c] == v && grid[r + 1][c + 1] == v {
                score += 3;
            }
        }
    }
    // Rule 4: dark ratio balance
    let dark: usize = grid.iter().flatten().filter(|&&b| b).count();
    let pct = (dark * 100) / (n * n);
    let diff = pct.abs_diff(50);
    score += (diff / 5) * 10;
    score
}

pub fn encode_qr_byte_l(text: &str) -> Option<QrMatrix> {
    let bytes = text.as_bytes();
    // (version, size, data_cw, ec_cw, align_center)
    const SPECS: &[(usize, usize, usize, usize, usize)] = &[
        (1, 21, 19, 7, 0),
        (2, 25, 34, 10, 18),
        (3, 29, 55, 15, 22),
        (4, 33, 80, 20, 26),
    ];
    let &(_ver, size, data_cw, ec_cw, align_c) = SPECS
        .iter()
        .find(|&&(_, _, dcw, _, _)| bytes.len() + 2 <= dcw)?;

    let mut bits_vec: Vec<bool> = Vec::with_capacity(data_cw * 8);
    let push_bits = |v: &mut Vec<bool>, val: u32, count: usize| {
        for i in (0..count).rev() {
            v.push(((val >> i) & 1) != 0);
        }
    };
    // Byte mode (0100) + 8-bit length + payload
    push_bits(&mut bits_vec, 0b0100, 4);
    push_bits(&mut bits_vec, bytes.len() as u32, 8);
    for &b in bytes {
        push_bits(&mut bits_vec, b as u32, 8);
    }
    let cap_bits = data_cw * 8;
    let term = (cap_bits - bits_vec.len()).min(4);
    push_bits(&mut bits_vec, 0, term);
    while bits_vec.len() % 8 != 0 {
        bits_vec.push(false);
    }
    let mut codewords = Vec::with_capacity(data_cw + ec_cw);
    for chunk in bits_vec.chunks(8) {
        let mut b = 0u8;
        for &bit in chunk {
            b = (b << 1) | (bit as u8);
        }
        codewords.push(b);
    }
    let mut pad_toggle = false;
    while codewords.len() < data_cw {
        codewords.push(if pad_toggle { 0x11 } else { 0xEC });
        pad_toggle = !pad_toggle;
    }
    let ecc = rs_compute_ecc(&codewords, ec_cw);
    codewords.extend_from_slice(&ecc);

    let mut base = vec![vec![false; size]; size];
    let mut is_fn = vec![vec![false; size]; size];

    place_finder(&mut base, &mut is_fn, 0, 0);
    place_finder(&mut base, &mut is_fn, 0, (size - 7) as isize);
    place_finder(&mut base, &mut is_fn, (size - 7) as isize, 0);

    for i in 8..(size - 8) {
        let dark = i % 2 == 0;
        base[6][i] = dark;
        is_fn[6][i] = true;
        base[i][6] = dark;
        is_fn[i][6] = true;
    }
    if align_c > 0 {
        place_alignment(&mut base, &mut is_fn, align_c, align_c);
    }
    // Dark module
    base[size - 8][8] = true;
    is_fn[size - 8][8] = true;
    // Reserve format areas before data placement
    write_format_bits(&mut base, &mut is_fn, 0);

    // Place codewords zig-zag
    let mut bit_idx = 0usize;
    let total_bits = codewords.len() * 8;
    let mut col = (size as isize) - 1;
    let mut upward = true;
    while col >= 0 {
        if col == 6 {
            col -= 1;
        }
        for step in 0..size {
            let r = if upward { size - 1 - step } else { step };
            for dx in 0..2 {
                let c = (col - dx) as usize;
                if is_fn[r][c] {
                    continue;
                }
                let dark = if bit_idx < total_bits {
                    let cw = codewords[bit_idx / 8];
                    let b = ((cw >> (7 - (bit_idx % 8))) & 1) != 0;
                    bit_idx += 1;
                    b
                } else {
                    false
                };
                base[r][c] = dark;
            }
        }
        upward = !upward;
        col -= 2;
    }

    // Pick lowest-penalty mask among 0..8
    let mut best_grid = base.clone();
    let mut best_score = usize::MAX;
    for mask in 0..8u8 {
        let mut cand = base.clone();
        for r in 0..size {
            for c in 0..size {
                if !is_fn[r][c] && mask_bit(mask, r, c) {
                    cand[r][c] = !cand[r][c];
                }
            }
        }
        let mut dummy_fn = is_fn.clone();
        write_format_bits(&mut cand, &mut dummy_fn, format_bits_ecc_l(mask));
        let sc = penalty_score(&cand);
        if sc < best_score {
            best_score = sc;
            best_grid = cand;
        }
    }

    let mut out = String::with_capacity(size * size);
    for row in &best_grid {
        for &dark in row {
            out.push(if dark { '1' } else { '0' });
        }
    }
    Some(QrMatrix { size, bits: out })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn encodes_lan_url_to_valid_qr_matrix() {
        let url = "http://192.168.1.42:58412/s/a1b2c3d4";
        let qr = encode_qr_byte_l(url).expect("should encode LAN URL");
        assert_eq!(qr.size, 29); // Version 3 (36 bytes > 32, <= 53)
        assert_eq!(qr.bits.len(), 29 * 29);
        // Top-left finder corners are dark
        assert_eq!(qr.bits.as_bytes()[0], b'1');
        assert_eq!(qr.bits.as_bytes()[6], b'1');
        // Dark module at (size - 8, 8)
        assert_eq!(qr.bits.as_bytes()[(29 - 8) * 29 + 8], b'1');
    }
}
