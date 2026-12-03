/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root.
 *
 * Nakłada łatkę IC-705 DOOM na oficjalny plik firmware Icom 705E140.dat -- w całości
 * w przeglądarce (albo w node), bez wysyłania czegokolwiek.  Format kontenera według
 * otwartych narzędzi SQ6EMM (MIT, github.com/sq6emm/ic705-ic9700-ic905-bring-your-own-firmware):
 *   0x00..0x63  nagłówek (bez zmian)
 *   0x64        obszar 0x9C0000 B, szyfr z kluczem zależnym od poprzedniego bajtu jawnego
 *   +0x9C0000   MD5 obszaru (16 B), dalej ogon bez zmian
 *   w obszarze: bootloader 64 KB, u32 dł. strumienia, u32 dł. obrazu, strumień LZSS,
 *               0xFF do 0x262000, od 0x262000 obrazy innych układów (bez zmian).
 * Kompresor jest wierną kopią encode_main.py (to samo wejście -> ten sam plik bajt w bajt). */
(function (root) {
  'use strict';
  const MAIN_START = 0x64, MAIN_STORED = 0x9C0000, BOOT_LEN = 0x10000, KEY = 0x19;
  const SUBPAYLOADS_AT = 0x262000, RING = 4096, RING_START = 0xFEE, MIN_MATCH = 3, MAX_MATCH = 18;
  const MAX_DIST = RING - MAX_MATCH;

  /* ---------- MD5 (RFC 1321) ---------- */
  function md5(data) {
    const K = new Int32Array(64), S = [7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21];
    for (let i = 0; i < 64; i++) K[i] = Math.floor(Math.abs(Math.sin(i + 1)) * 4294967296) | 0;
    const n = data.length, total = ((n + 8) >>> 6) + 1, buf = new Uint8Array(total * 64);
    buf.set(data); buf[n] = 0x80;
    const bits = n * 8, dv = new DataView(buf.buffer);
    dv.setUint32(total * 64 - 8, bits >>> 0, true);
    dv.setUint32(total * 64 - 4, Math.floor(bits / 4294967296), true);
    let a0 = 0x67452301 | 0, b0 = 0xefcdab89 | 0, c0 = 0x98badcfe | 0, d0 = 0x10325476 | 0;
    const M = new Int32Array(16);
    for (let blk = 0; blk < total; blk++) {
      for (let j = 0; j < 16; j++) M[j] = dv.getInt32(blk * 64 + j * 4, true);
      let A = a0, B = b0, C = c0, D = d0;
      for (let i = 0; i < 64; i++) {
        let F, g;
        if (i < 16) { F = (B & C) | (~B & D); g = i; }
        else if (i < 32) { F = (D & B) | (~D & C); g = (5 * i + 1) & 15; }
        else if (i < 48) { F = B ^ C ^ D; g = (3 * i + 5) & 15; }
        else { F = C ^ (B | ~D); g = (7 * i) & 15; }
        const s = S[(i >> 4) * 4 + (i & 3)];
        F = (F + A + K[i] + M[g]) | 0;
        A = D; D = C; C = B; B = (B + ((F << s) | (F >>> (32 - s)))) | 0;
      }
      a0 = (a0 + A) | 0; b0 = (b0 + B) | 0; c0 = (c0 + C) | 0; d0 = (d0 + D) | 0;
    }
    const out = new Uint8Array(16), ov = new DataView(out.buffer);
    ov.setInt32(0, a0, true); ov.setInt32(4, b0, true); ov.setInt32(8, c0, true); ov.setInt32(12, d0, true);
    return out;
  }

  /* ---------- szyfr obszaru ---------- */
  function decodeBootReverse(stored) {
    const dec = new Uint8Array(BOOT_LEN);
    let last = 0xFF;
    for (let i = BOOT_LEN - 1; i >= 0; i--) {
      dec[i] = last;
      last = ((stored[i] ^ last) - (MAIN_START + i) + KEY) & 255;
    }
    return { boot: dec, prev: last };
  }
  function decodeDomain(stored, prev) {
    const out = new Uint8Array(stored.length);
    for (let i = 0; i < stored.length; i++) {
      prev = stored[i] ^ ((prev + MAIN_START + i - KEY) & 255);
      out[i] = prev;
    }
    return out;
  }
  function encipher(plain, prev) {
    const out = new Uint8Array(plain.length);
    for (let i = 0; i < plain.length; i++) {
      out[i] = plain[i] ^ ((prev + MAIN_START + i - KEY) & 255);
      prev = plain[i];
    }
    return out;
  }

  /* ---------- LZSS ---------- */
  function lzssDecode(comp, expected) {
    const ring = new Uint8Array(RING), out = new Uint8Array(expected);
    let cursor = RING_START, pos = 0, flags = 0, o = 0;
    while (o < expected) {
      flags >>>= 1;
      if (!(flags & 0x100)) { if (pos >= comp.length) throw new Error('LZSS: truncated'); flags = comp[pos++] | 0xFF00; }
      if (flags & 1) {
        if (pos >= comp.length) throw new Error('LZSS: truncated');
        const b = comp[pos++]; out[o++] = b; ring[cursor] = b; cursor = (cursor + 1) & 4095;
      } else {
        if (pos + 1 >= comp.length) throw new Error('LZSS: truncated');
        const lo = comp[pos], hi = comp[pos + 1]; pos += 2;
        const index = lo | ((hi & 0xF0) << 4), size = (hi & 15) + 3;
        for (let j = 0; j < size && o < expected; j++) {
          const b = ring[(index + j) & 4095]; out[o++] = b; ring[cursor] = b; cursor = (cursor + 1) & 4095;
        }
      }
    }
    return out;
  }
  /* Wierna kopia encode_main.lzss_encode (zachłanny, bez nakładających się dopasowań,
   * wspólny licznik max_chain).  Listy pozycji per 3-bajtowy klucz: kubełki z łańcuchem
   * "poprzednia pozycja", pozycje o innym kluczu w tym samym kubełku pomijane. */
  function lzssEncode(data, progress) {
    const n = data.length, HB = 1 << 20;
    const head = new Int32Array(HB).fill(-1), prevp = new Int32Array(n).fill(-1);
    const out = new Uint8Array(n + (n >> 3) + 16);
    let op = 0, flagPos = -1, flags = 0, nflags = 0, chunk = new Uint8Array(16), cl = 0;
    let maxChain = 64, pos = 0, nextReport = 0;
    const hash = (p) => (((data[p] << 16) | (data[p + 1] << 8) | data[p + 2]) * 2654435761 >>> 12) & (HB - 1);
    const flush = () => {
      if (nflags) { out[op++] = flags & 0xFF; out.set(chunk.subarray(0, cl), op); op += cl; flags = 0; nflags = 0; cl = 0; }
    };
    while (pos < n) {
      let bestLen = 0, bestSrc = -1;
      if (pos + MIN_MATCH <= n) {
        const lo = pos - MAX_DIST, k0 = data[pos], k1 = data[pos + 1], k2 = data[pos + 2];
        for (let src = head[hash(pos)]; src >= 0; src = prevp[src]) {
          if (data[src] !== k0 || data[src + 1] !== k1 || data[src + 2] !== k2) continue;
          if (src < lo) break;
          const limit = Math.min(MAX_MATCH, n - pos, pos - src);
          if (limit <= bestLen) continue;
          let ln = 0;
          while (ln < limit && data[src + ln] === data[pos + ln]) ln++;
          if (ln > bestLen) { bestLen = ln; bestSrc = src; if (ln === MAX_MATCH) break; }
          maxChain--;
          if (maxChain <= 0) { maxChain = 64; break; }
        }
      }
      let take;
      if (bestLen >= MIN_MATCH) {
        const index = (RING_START + bestSrc) & (RING - 1);
        chunk[cl++] = index & 0xFF; chunk[cl++] = ((index >> 4) & 0xF0) | (bestLen - MIN_MATCH);
        take = bestLen;
      } else {
        flags |= 1 << nflags; chunk[cl++] = data[pos]; take = 1;
      }
      if (++nflags === 8) flush();
      for (let k = 0; k < take; k++) {
        const p = pos + k;
        if (p + MIN_MATCH <= n) { const h = hash(p); prevp[p] = head[h]; head[h] = p; }
      }
      pos += take;
      if (progress && pos >= nextReport) { progress(pos / n); nextReport = pos + (1 << 18); }
    }
    flush();
    return out.slice(0, op);
  }

  /* ---------- ZIP z witryny Icom (jeden plik .dat) ---------- */
  async function unzipDat(zip) {
    const dv = new DataView(zip.buffer, zip.byteOffset, zip.byteLength);
    let e = zip.length - 22;
    while (e >= 0 && dv.getUint32(e, true) !== 0x06054b50) e--;
    if (e < 0) throw new Error('to nie jest plik ZIP / not a ZIP file');
    let cd = dv.getUint32(e + 16, true);
    const count = dv.getUint16(e + 10, true);
    for (let i = 0; i < count; i++) {
      const method = dv.getUint16(cd + 10, true), csize = dv.getUint32(cd + 20, true);
      const nlen = dv.getUint16(cd + 28, true), xlen = dv.getUint16(cd + 30, true), clen = dv.getUint16(cd + 32, true);
      const lho = dv.getUint32(cd + 42, true);
      const name = new TextDecoder().decode(zip.subarray(cd + 46, cd + 46 + nlen));
      if (/\.dat$/i.test(name)) {
        const off = lho + 30 + dv.getUint16(lho + 26, true) + dv.getUint16(lho + 28, true);
        const raw = zip.subarray(off, off + csize);
        if (method === 0) return raw.slice();
        if (method !== 8) throw new Error('nieobsługiwana kompresja ZIP / unsupported ZIP method');
        const ds = new DecompressionStream('deflate-raw');
        const buf = await new Response(new Blob([raw]).stream().pipeThrough(ds)).arrayBuffer();
        return new Uint8Array(buf);
      }
      cd += 46 + nlen + xlen + clen;
    }
    throw new Error('w ZIP nie ma pliku .dat / no .dat file in the ZIP');
  }

  const hex = (u8) => Array.from(u8, (b) => b.toString(16).padStart(2, '0')).join('');
  async function sha256(u8) {
    const c = (root.crypto && root.crypto.subtle) ? root.crypto.subtle : require('crypto').webcrypto.subtle;
    return hex(new Uint8Array(await c.digest('SHA-256', u8)));
  }
  function b64(s) {
    if (typeof atob === 'function') { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return u; }
    return new Uint8Array(Buffer.from(s, 'base64'));
  }

  function decodeContainer(dat) {
    if (dat[0] !== 0x44 || dat[1] !== 0 || dat[2] !== 0x77 || dat[3] !== 0x55) throw new Error('to nie jest plik firmware IC-705');
    const dv = new DataView(dat.buffer, dat.byteOffset, dat.byteLength);
    if (dv.getUint32(0x38, true) !== MAIN_STORED) throw new Error('nieznany układ pliku firmware');
    const stored = dat.subarray(MAIN_START, MAIN_START + MAIN_STORED);
    const dig = dat.subarray(MAIN_START + MAIN_STORED, MAIN_START + MAIN_STORED + 16);
    if (hex(md5(stored)) !== hex(dig)) throw new Error('suma MD5 w pliku się nie zgadza (plik uszkodzony?)');
    const { boot, prev } = decodeBootReverse(stored);
    const plain = decodeDomain(stored, prev);
    for (let i = 0; i < BOOT_LEN; i++) if (plain[i] !== boot[i]) throw new Error('błąd dekodowania bootloadera');
    const pv = new DataView(plain.buffer);
    const sl = pv.getUint32(BOOT_LEN, true), il = pv.getUint32(BOOT_LEN + 4, true);
    const image = lzssDecode(plain.subarray(BOOT_LEN + 8, BOOT_LEN + 8 + sl), il);
    return { boot, prev, plain, image };
  }

  /* Główna funkcja: plik użytkownika (DAT albo ZIP) + łatka -> nowy DAT. */
  async function build(input, patch, log) {
    log = log || (() => {});
    let dat = input;
    if (dat[0] === 0x50 && dat[1] === 0x4B) { log('rozpakowuję ZIP / unzipping'); dat = await unzipDat(dat); }
    const sha = await sha256(dat);
    if (sha !== patch.input.sha256)
      throw new Error('To nie jest oryginalny plik ' + patch.input.file + ' (Icom E1.40). / Not the original ' + patch.input.file + '.\nSHA-256: ' + sha);
    log('oryginalny plik Icom E1.40 / original Icom E1.40 file: OK');
    const c = decodeContainer(dat);
    if (c.image.length !== patch.input.image_len) throw new Error('nieoczekiwana długość obrazu');
    log('obraz procesora głównego / main image: ' + c.image.length + ' B');
    const add = b64(patch.append_b64);
    if (await sha256(add) !== patch.append_sha256) throw new Error('łatka uszkodzona / patch damaged');
    const img = new Uint8Array(c.image.length + add.length);
    img.set(c.image); img.set(add, patch.append_at - patch.base);
    const iv = new DataView(img.buffer);
    for (const w of patch.words) iv.setUint32(w.addr - patch.base, w.word >>> 0, true);
    log('łatka nałożona / patch applied (' + add.length + ' B + ' + patch.words.length + ' zaczepy)');
    log('kompresuję / compressing...');
    const stream = lzssEncode(img, (f) => log('kompresja / compressing ' + Math.round(f * 100) + '%', true));
    const bodyLen = BOOT_LEN + 8 + stream.length;
    if (bodyLen > SUBPAYLOADS_AT) throw new Error('obraz za duży');
    const plain = new Uint8Array(MAIN_STORED);
    plain.set(c.boot);
    const pv = new DataView(plain.buffer);
    pv.setUint32(BOOT_LEN, stream.length, true); pv.setUint32(BOOT_LEN + 4, img.length, true);
    plain.set(stream, BOOT_LEN + 8);
    plain.fill(0xFF, bodyLen, SUBPAYLOADS_AT);
    plain.set(c.plain.subarray(SUBPAYLOADS_AT), SUBPAYLOADS_AT);
    const stored = encipher(plain, c.prev);
    const out = new Uint8Array(dat.length);
    out.set(dat.subarray(0, MAIN_START));
    out.set(stored, MAIN_START);
    out.set(md5(stored), MAIN_START + MAIN_STORED);
    out.set(dat.subarray(MAIN_START + MAIN_STORED + 16), MAIN_START + MAIN_STORED + 16);
    log('sprawdzam wynik / verifying...');
    const back = decodeContainer(out).image;
    if (back.length !== img.length || back.some((b, i) => b !== img[i])) throw new Error('kontrola wyniku nie przeszła / verification failed');
    const osha = await sha256(out);
    log('gotowe / done. SHA-256: ' + osha);
    return { dat: out, sha256: osha };
  }

  const api = { build, md5, lzssEncode, lzssDecode, decodeContainer };
  if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.IC705Patcher = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
