#!/usr/bin/env node
'use strict';
/*
 * fill.js - reconstructs what lies behind the detached pieces (the two hands and the four petals), so
 * render.cpp can move them as their own layers without exposing holes.
 *
 * Each region is the part's own pixels, a 2-pixel anti-aliased rim over anything behind it (lower label
 * or empty) and the faint halo of the part's colour found on the surroundings. It is filled from the
 * parts behind it only: coherence transport along the local strand / fold direction, blended with
 * bridging along streamlines from both sides of the hole so hair strands and satin folds run through.
 *
 *   node src/fill.js [outdir] [--preview] [--debug]      (cwd = WhiteDragon; default outdir build)
 * Writes <outdir>/fill (W*H premultiplied RGBA), fill-label (label continued) and fill-mask (region
 * index + 1, in the REGIONS order; render.cpp maps 1,2 to the hands and 3-6 to the petals).
 * Deterministic; about 6 s. --preview writes before / filled / displaced-part crops for review.
 */
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

// ------------------------------------------------------------------ regions
const REGIONS = [
  { name: 'R_hand', label: 82, rim: 2, halo: 12, exclude: [], reveal: { rot: -12, pivot: [1450, 750], t: [10, -60] } },
  { name: 'L_hand', label: 70, rim: 2, halo: 12, exclude: [], reveal: { rot: 18, pivot: [681, 1366], t: [-20, -40] } },
  { name: 'P1', label: 108, rim: 2, halo: 12, exclude: [], reveal: { t: [-40, -30] } },
  { name: 'P2', label: 109, rim: 2, halo: 12, exclude: [], reveal: { t: [-40, -30] } },
  { name: 'P3', label: 110, rim: 2, halo: 12, exclude: [], reveal: { t: [-40, -30] } },
  { name: 'P4', label: 111, rim: 2, halo: 12, exclude: [], reveal: { t: [-40, -30] } },
];

const P = {
  margin: 48,      // crop margin around the unknown area
  sigma: 1.5,      // structure tensor pre-smoothing
  rho: 8,          // structure tensor integration
  kappa: 15,       // coherence regulariser (gradient energy units)
  eps: 5,          // coherence-transport neighbourhood radius
  mu: 20,          // coherence-transport anisotropy
  srcBoost: 2,     // weight of original pixels vs already-filled ones in CT
  step: 0.5,       // streamline step
  overshoot: 1.0,  // sample this far beyond the hole edge
  cohLo: 0.08, cohHi: 0.30,
  haloPos: 1.0,    // halo test: colour units per pixel of distance
  haloRatio: 0.8,  // halo test: part-likeness threshold
};

// ------------------------------------------------------------------ utils
function gaussKernel(s) {
  const r = Math.max(1, Math.ceil(3 * s)); const k = new Float64Array(2 * r + 1); let sum = 0;
  for (let i = -r; i <= r; i++) { k[i + r] = Math.exp(-i * i / (2 * s * s)); sum += k[i + r]; }
  for (let i = 0; i < k.length; i++) k[i] /= sum; return { k, r };
}
// zero-padded separable gaussian blur
function blur(src, w, h, s) {
  const { k, r } = gaussKernel(s); const tmp = new Float32Array(w * h), out = new Float32Array(w * h);
  for (let y = 0; y < h; y++) { const row = y * w;
    for (let x = 0; x < w; x++) { let a = 0; const lo = Math.max(-r, -x), hi = Math.min(r, w - 1 - x);
      for (let i = lo; i <= hi; i++) a += k[i + r] * src[row + x + i]; tmp[row + x] = a; } }
  for (let y = 0; y < h; y++) { const lo = Math.max(-r, -y), hi = Math.min(r, h - 1 - y);
    for (let x = 0; x < w; x++) { let a = 0;
      for (let i = lo; i <= hi; i++) a += k[i + r] * tmp[(y + i) * w + x]; out[y * w + x] = a; } }
  return out;
}
function smoothstep(a, b, x) { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); }

// binary min-heap on (key, idx)
class Heap {
  constructor() { this.k = []; this.v = []; }
  get size() { return this.k.length; }
  push(key, val) { const K = this.k, V = this.v; let i = K.length; K.push(key); V.push(val);
    while (i > 0) { const p = (i - 1) >> 1; if (K[p] < key || (K[p] === key && V[p] <= val)) break;
      K[i] = K[p]; V[i] = V[p]; i = p; } K[i] = key; V[i] = val; }
  pop() { const K = this.k, V = this.v; const rk = K[0], rv = V[0]; const lk = K.pop(), lv = V.pop();
    if (K.length) { let i = 0; const n = K.length;
      for (;;) { let c = 2 * i + 1; if (c >= n) break; if (c + 1 < n && (K[c + 1] < K[c] || (K[c + 1] === K[c] && V[c + 1] < V[c]))) c++;
        if (K[c] > lk || (K[c] === lk && V[c] >= lv)) break; K[i] = K[c]; V[i] = V[c]; i = c; }
      K[i] = lk; V[i] = lv; }
    this.lastKey = rk; return rv; }
}

// ------------------------------------------------------------------ PNG (preview only, zlib)
const CRC = (() => { const t = new Int32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c; } return t; })();
function crc32(buf) { let c = -1; for (let i = 0; i < buf.length; i++) c = CRC[(c ^ buf[i]) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; }
function writePNG(file, w, h, rgb) {
  const raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w * 3 + 1)] = 0; rgb.copy ? rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3)
    : raw.set(rgb.subarray(y * w * 3, (y + 1) * w * 3), y * (w * 3 + 1) + 1); }
  const chunk = (type, data) => { const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
    const td = Buffer.concat([Buffer.from(type), data]); const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td)); return Buffer.concat([len, td, crc]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw, { level: 6 })), chunk('IEND', Buffer.alloc(0))]));
}

// ------------------------------------------------------------------ region processing
function setupRegion(G, reg) {
  const { W, H, lab, px, z, bbox } = G;
  const n = reg.label, zn = z[n];
  const excl = new Set([...G.regionLabels, ...(reg.exclude || [])]);
  const isBehind = (l) => l === 0 || (l !== n && z[l] >= 0 && z[l] < zn && !excl.has(l));
  const b = bbox[n]; if (!b) throw new Error('label ' + n + ' not found');
  const M = P.margin + Math.max(reg.rim, reg.halo || 0);
  const x0 = Math.max(0, b[0] - M), y0 = Math.max(0, b[1] - M), x1 = Math.min(W - 1, b[2] + M), y1 = Math.min(H - 1, b[3] + M);
  const w = x1 - x0 + 1, h = y1 - y0 + 1, N = w * h;
  const L = new Uint8Array(N), C = new Float32Array(4 * N), behind = new Uint8Array(N), inR = new Uint8Array(N);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const i = y * w + x, gi = (y + y0) * W + (x + x0); L[i] = lab[gi];
    for (let c = 0; c < 4; c++) C[4 * i + c] = px[4 * gi + c];
    behind[i] = isBehind(L[i]) ? 1 : 0; inR[i] = L[i] === n ? 1 : 0;
  }
  // chessboard distance to R
  const cheb = new Uint16Array(N).fill(65535);
  for (let i = 0; i < N; i++) if (inR[i]) cheb[i] = 0;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = y * w + x; let d = cheb[i];
    if (x > 0) d = Math.min(d, cheb[i - 1] + 1); if (y > 0) { d = Math.min(d, cheb[i - w] + 1); if (x > 0) d = Math.min(d, cheb[i - w - 1] + 1); if (x < w - 1) d = Math.min(d, cheb[i - w + 1] + 1); } cheb[i] = d; }
  for (let y = h - 1; y >= 0; y--) for (let x = w - 1; x >= 0; x--) { const i = y * w + x; let d = cheb[i];
    if (x < w - 1) d = Math.min(d, cheb[i + 1] + 1); if (y < h - 1) { d = Math.min(d, cheb[i + w] + 1); if (x < w - 1) d = Math.min(d, cheb[i + w + 1] + 1); if (x > 0) d = Math.min(d, cheb[i + w - 1] + 1); } cheb[i] = d; }
  // effective label for votes: unlabeled-but-painted pixels take a nearby behind label
  const elab = new Uint8Array(N);
  for (let i = 0; i < N; i++) elab[i] = L[i];
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = y * w + x;
    if (L[i] !== 0 || C[4 * i + 3] < 32) continue; let best = 0, bd = 99;
    for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
      const j = yy * w + xx; const l = L[j]; if (l && behind[j] && !inR[j]) { const d = dx * dx + dy * dy; if (d < bd) { bd = d; best = l; } } }
    elab[i] = best; }
  return { reg, n, zn, x0, y0, w, h, N, L, C, behind, inR, cheb, elab };
}

function baseState(R) {
  const { N, inR, behind, cheb, reg } = R; const st = new Uint8Array(N);
  for (let i = 0; i < N; i++) st[i] = inR[i] ? 1 : behind[i] ? (cheb[i] <= reg.rim ? 1 : 0) : 2;
  return st;
}

// Pixels outside region+rim that still carry the moving part's paint (label map slightly off,
// anti-aliased fringe on transparent background). Marks them unknown in st, returns count.
function detectHalo(R, st) {
  const { w, h, N, L, C, inR, behind, cheb, reg, n } = R; const HM = reg.halo || 0; if (!HM) return 0;
  // 1) fringe: unlabeled painted pixels whose nearest labelled pixel belongs to the part
  const vl = new Uint8Array(N), seen = new Uint8Array(N); let q = [];
  for (let i = 0; i < N; i++) if (L[i] !== 0) { vl[i] = L[i]; seen[i] = 1; q.push(i); }
  while (q.length) { const nq = []; for (const i of q) { const x = i % w, y = (i / w) | 0;
      for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
        const j = yy * w + xx; if (seen[j]) continue; seen[j] = 1; vl[j] = vl[i]; nq.push(j); } } q = nq; }
  const extra = new Uint8Array(N); let cnt = 0;
  for (let i = 0; i < N; i++) if (st[i] === 0 && L[i] === 0 && C[4 * i + 3] > 0 && vl[i] === n && cheb[i] <= HM) { extra[i] = 1; }
  // 2) colour bleeding: candidates that look like the part (local nearest-neighbour colour test)
  const din = new Uint16Array(N); // chessboard distance to the outside of R
  for (let i = 0; i < N; i++) din[i] = inR[i] ? 65535 : 0;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = y * w + x; if (!din[i]) continue;
    let d = (x > 0 && y > 0 && x < w - 1) ? Math.min(din[i - 1], din[i - w], din[i - w - 1], din[i - w + 1]) + 1 : 1; din[i] = Math.min(din[i], d); }
  for (let y = h - 1; y >= 0; y--) for (let x = w - 1; x >= 0; x--) { const i = y * w + x; if (!din[i]) continue;
    let d = (x < w - 1 && y < h - 1 && x > 0) ? Math.min(din[i + 1], din[i + w], din[i + w + 1], din[i + w - 1]) + 1 : 1; din[i] = Math.min(din[i], d); }
  const isPart = (i) => inR[i] && din[i] >= 2 && din[i] <= 12 && C[4 * i + 3] > 250;
  const isBg = (i) => st[i] === 0 && behind[i] && cheb[i] > HM && cheb[i] <= HM + 12;
  const RS = HM + 12, s2 = P.haloPos * P.haloPos;
  const byD = []; for (let d = 0; d <= HM; d++) byD.push([]);
  for (let i = 0; i < N; i++) if (st[i] === 0 && behind[i] && cheb[i] >= 1 && cheb[i] <= HM) byD[cheb[i]].push(i);
  for (let d = 1; d <= HM; d++) for (const i of byD[d]) {
    if (extra[i]) continue; const x = i % w, y = (i / w) | 0;
    let adj = false; for (let dy = -1; dy <= 1 && !adj; dy++) for (let dx = -1; dx <= 1; dx++) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue; const j = yy * w + xx; if (st[j] === 1 || extra[j]) { adj = true; break; } }
    if (!adj) continue;
    let dp = Infinity, db = Infinity; const c0 = C[4 * i], c1 = C[4 * i + 1], c2 = C[4 * i + 2], c3 = C[4 * i + 3];
    for (let yy = Math.max(0, y - RS); yy <= Math.min(h - 1, y + RS); yy++) for (let xx = Math.max(0, x - RS); xx <= Math.min(w - 1, x + RS); xx++) {
      const j = yy * w + xx; const pp = isPart(j); if (!pp && !isBg(j)) continue;
      const e0 = C[4 * j] - c0, e1 = C[4 * j + 1] - c1, e2 = C[4 * j + 2] - c2, e3 = C[4 * j + 3] - c3;
      const dd = e0 * e0 + e1 * e1 + e2 * e2 + e3 * e3 + s2 * ((xx - x) * (xx - x) + (yy - y) * (yy - y));
      if (pp) { if (dd < dp) dp = dd; } else if (dd < db) db = dd; }
    if (dp < P.haloRatio * P.haloRatio * db) extra[i] = 1;
  }
  // 3) one pixel of anti-aliasing around what was found
  const ext2 = extra.slice();
  for (let i = 0; i < N; i++) if (extra[i]) { const x = i % w, y = (i / w) | 0;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue; const j = yy * w + xx; if (st[j] === 0 && behind[j]) ext2[j] = 1; } }
  for (let i = 0; i < N; i++) if (ext2[i] && st[i] === 0) { st[i] = 1; cnt++; }
  return cnt;
}

// orientation field: V = coherence * (cos 2t, sin 2t) of strand direction t
function orientationField(R, st) {
  const { w, h, N, C } = R;
  const m = new Float32Array(N); for (let i = 0; i < N; i++) m[i] = st[i] === 0 ? 1 : 0;
  const mb = blur(m, w, h, P.sigma);
  const Is = [];
  for (let c = 0; c < 3; c++) { const I = new Float32Array(N);
    for (let i = 0; i < N; i++) I[i] = m[i] ? (C[4 * i + c] + 255 - C[4 * i + 3]) : 0;
    const Ib = blur(I, w, h, P.sigma); for (let i = 0; i < N; i++) Ib[i] = mb[i] > 1e-4 ? Ib[i] / mb[i] : 0; Is.push(Ib); }
  const g = new Float32Array(N), Jxx = new Float32Array(N), Jxy = new Float32Array(N), Jyy = new Float32Array(N);
  for (let y = 1; y < h - 1; y++) for (let x = 1; x < w - 1; x++) { const i = y * w + x;
    if (!(m[i] && m[i - 1] && m[i + 1] && m[i - w] && m[i + w])) continue; g[i] = 1;
    let a = 0, b = 0, cc = 0;
    for (let c = 0; c < 3; c++) { const I = Is[c]; const gx = 0.5 * (I[i + 1] - I[i - 1]), gy = 0.5 * (I[i + w] - I[i - w]); a += gx * gx; b += gx * gy; cc += gy * gy; }
    Jxx[i] = a; Jxy[i] = b; Jyy[i] = cc; }
  const gb = blur(g, w, h, P.rho), Bxx = blur(Jxx, w, h, P.rho), Bxy = blur(Jxy, w, h, P.rho), Byy = blur(Jyy, w, h, P.rho);
  const Vx = new Float32Array(N), Vy = new Float32Array(N), fixed = new Uint8Array(N);
  for (let i = 0; i < N; i++) {
    if (st[i] === 0 && gb[i] > 0.02) { const a = Bxx[i] / gb[i], b = Bxy[i] / gb[i], c = Byy[i] / gb[i];
      const den = a + c + P.kappa; Vx[i] = (c - a) / den; Vy[i] = -2 * b / den; fixed[i] = 1; }
  }
  // harmonic interpolation for non-fixed, non-blocked pixels
  const free = []; for (let i = 0; i < N; i++) if (!fixed[i] && st[i] !== 2) free.push(i);
  // init by BFS nearest
  const seen = new Uint8Array(N); let q = [];
  for (let i = 0; i < N; i++) if (fixed[i]) { seen[i] = 1; q.push(i); }
  while (q.length) { const nq = []; for (const i of q) { const x = i % w, y = (i / w) | 0;
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
        const j = yy * w + xx; if (seen[j] || st[j] === 2) continue; seen[j] = 1; Vx[j] = Vx[i]; Vy[j] = Vy[i]; nq.push(j); } } q = nq; }
  const fr = Int32Array.from(free); const om = 1.9;
  for (let it = 0; it < 3000; it++) { let maxd = 0;
    for (let k = 0; k < fr.length; k++) { const i = fr[k]; const x = i % w, y = (i / w) | 0; let sx = 0, sy = 0, c = 0;
      if (x > 0 && st[i - 1] !== 2) { sx += Vx[i - 1]; sy += Vy[i - 1]; c++; }
      if (x < w - 1 && st[i + 1] !== 2) { sx += Vx[i + 1]; sy += Vy[i + 1]; c++; }
      if (y > 0 && st[i - w] !== 2) { sx += Vx[i - w]; sy += Vy[i - w]; c++; }
      if (y < h - 1 && st[i + w] !== 2) { sx += Vx[i + w]; sy += Vy[i + w]; c++; }
      if (!c) continue; const nx = Vx[i] + om * (sx / c - Vx[i]), ny = Vy[i] + om * (sy / c - Vy[i]);
      const d = Math.abs(nx - Vx[i]) + Math.abs(ny - Vy[i]); if (d > maxd) maxd = d; Vx[i] = nx; Vy[i] = ny; }
    if (maxd < 1e-5) break; }
  return { Vx, Vy };
}

// geodesic onion-peel order from the sources through the unknown pixels
function onionOrder(R, st) {
  const { w, h, N } = R; const T = new Float64Array(N).fill(Infinity); const heap = new Heap();
  for (let i = 0; i < N; i++) if (st[i] === 1) { const x = i % w, y = (i / w) | 0; let best = Infinity;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
      if (st[yy * w + xx] === 0) best = Math.min(best, (dx && dy) ? Math.SQRT2 : 1); }
    if (best < Infinity) { T[i] = best; heap.push(best, i); } }
  const order = []; const done = new Uint8Array(N);
  while (heap.size) { const i = heap.pop(); const t = heap.lastKey; if (done[i] || t > T[i]) continue; done[i] = 1; order.push(i);
    const x = i % w, y = (i / w) | 0;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
      const j = yy * w + xx; if (st[j] !== 1 || done[j]) continue; const nt = t + ((dx && dy) ? Math.SQRT2 : 1);
      if (nt < T[j]) { T[j] = nt; heap.push(nt, j); } } }
  // unreachable unknown pixels (walled in by blocked pixels) go last
  for (let i = 0; i < N; i++) if (st[i] === 1 && !done[i]) { order.push(i); T[i] = 1e6; }
  return { order, T };
}

function dirAt(F, R, i) { // unit strand direction and coherence at pixel i
  const vx = F.Vx[i], vy = F.Vy[i]; const coh = Math.hypot(vx, vy); const th = 0.5 * Math.atan2(vy, vx);
  return [Math.cos(th), Math.sin(th), coh];
}

function coherenceTransport(R, st, F, ord) {
  const { w, h, N, C, elab } = R; const out = new Float32Array(4 * N), olab = new Uint8Array(N); const done = new Uint8Array(N);
  const E = P.eps, E2 = E * E; const votes = new Float64Array(256);
  for (const i of ord.order) {
    const x = i % w, y = (i / w) | 0; const [tx, ty, coh] = dirAt(F, R, i); const nx = -ty, ny = tx;
    const mu = P.mu * smoothstep(P.cohLo, P.cohHi, coh); const k = mu * mu / (2 * E2);
    let s0 = 0, s1 = 0, s2 = 0, s3 = 0, sw = 0; const touched = [];
    for (let dy = -E; dy <= E; dy++) { const yy = y + dy; if (yy < 0 || yy >= h) continue;
      for (let dx = -E; dx <= E; dx++) { const r2 = dx * dx + dy * dy; if (r2 === 0 || r2 > E2) continue; const xx = x + dx; if (xx < 0 || xx >= w) continue;
        const j = yy * w + xx; let src;
        if (st[j] === 0) src = C; else if (st[j] === 1 && done[j]) src = out; else continue;
        const pd = nx * dx + ny * dy; let wt = Math.exp(-k * pd * pd) / Math.sqrt(r2); if (st[j] === 0) wt *= P.srcBoost;
        s0 += wt * src[4 * j]; s1 += wt * src[4 * j + 1]; s2 += wt * src[4 * j + 2]; s3 += wt * src[4 * j + 3]; sw += wt;
        const l = st[j] === 0 ? elab[j] : olab[j]; if (votes[l] === 0) touched.push(l); votes[l] += wt * (src[4 * j + 3] / 255 + 0.05); } }
    if (sw > 0) { out[4 * i] = s0 / sw; out[4 * i + 1] = s1 / sw; out[4 * i + 2] = s2 / sw; out[4 * i + 3] = s3 / sw; }
    let bl = 0, bv = -1; for (const l of touched) { if (votes[l] > bv) { bv = votes[l]; bl = l; } votes[l] = 0; }
    olab[i] = bl; done[i] = 1;
  }
  return { col: out, lab: olab };
}

// streamline bridging
function bridge(R, st, F, ord) {
  const { w, h, N, C, elab } = R;
  const out = new Float32Array(4 * N), olab = new Uint8Array(N), lam = new Float32Array(N), info = new Float32Array(4 * N);
  const field = (px, py) => { // bilinear V
    const x0 = Math.floor(px), y0 = Math.floor(py); const fx = px - x0, fy = py - y0; let vx = 0, vy = 0, ws = 0;
    for (let k = 0; k < 4; k++) { const xx = x0 + (k & 1), yy = y0 + (k >> 1); if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue; const j = yy * w + xx; if (st[j] === 2) continue;
      const wt = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy); vx += wt * F.Vx[j]; vy += wt * F.Vy[j]; ws += wt; }
    if (ws < 1e-6) return null; return [vx / ws, vy / ws]; };
  const sample = (px, py, res) => { // bilinear over source pixels only
    const x0 = Math.floor(px), y0 = Math.floor(py); const fx = px - x0, fy = py - y0; let ws = 0; res[0] = res[1] = res[2] = res[3] = 0;
    for (let k = 0; k < 4; k++) { const xx = x0 + (k & 1), yy = y0 + (k >> 1); if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue; const j = yy * w + xx; if (st[j] !== 0) continue;
      const wt = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy) + 1e-6; for (let c = 0; c < 4; c++) res[c] += wt * C[4 * j + c]; ws += wt; }
    if (ws <= 0) return false; for (let c = 0; c < 4; c++) res[c] /= ws; return true; };
  const Lmax = 3 * Math.max(w, h);
  const trace = (sx, sy, dx0, dy0, res) => { // returns {len, lab, minCoh} or null
    let px = sx, py = sy, dx = dx0, dy = dy0, len = 0, minCoh = 1; const hs = P.step;
    const dirf = (qx, qy, pdx, pdy) => { const v = field(qx, qy); if (!v) return null; const coh = Math.hypot(v[0], v[1]); const th = 0.5 * Math.atan2(v[1], v[0]);
      let tx = Math.cos(th), ty = Math.sin(th); if (tx * pdx + ty * pdy < 0) { tx = -tx; ty = -ty; }
      const a = smoothstep(P.cohLo, P.cohHi, coh); let ux = a * tx + (1 - a) * pdx, uy = a * ty + (1 - a) * pdy; const nn = Math.hypot(ux, uy) || 1; return [ux / nn, uy / nn, coh]; };
    while (len < Lmax) {
      const d1 = dirf(px, py, dx, dy); if (!d1) return null;
      const d2 = dirf(px + 0.5 * hs * d1[0], py + 0.5 * hs * d1[1], d1[0], d1[1]); if (!d2) return null;
      px += hs * d2[0]; py += hs * d2[1]; len += hs; dx = d2[0]; dy = d2[1]; if (d2[2] < minCoh) minCoh = d2[2];
      const qx = Math.round(px), qy = Math.round(py); if (qx < 0 || qy < 0 || qx >= w || qy >= h) return null;
      const s = st[qy * w + qx]; if (s === 2) return null;
      if (s === 0) { // hit: overshoot a little inside the source area
        let ox = px, oy = py; const lab = elab[qy * w + qx];
        for (let t = 0; t < P.overshoot; t += hs) { const nx2 = ox + hs * dx, ny2 = oy + hs * dy; const rx = Math.round(nx2), ry = Math.round(ny2);
          if (rx < 0 || ry < 0 || rx >= w || ry >= h || st[ry * w + rx] !== 0) break; ox = nx2; oy = ny2; }
        if (!sample(ox, oy, res)) return null; return { len, lab, minCoh }; }
    }
    return null;
  };
  const r1 = new Float64Array(4), r2 = new Float64Array(4);
  for (const i of ord.order) {
    const x = i % w, y = (i / w) | 0; const [tx, ty, coh] = dirAt(F, R, i);
    const a = trace(x, y, tx, ty, r1), b = trace(x, y, -tx, -ty, r2);
    info[4 * i] = a ? a.len : -1; info[4 * i + 1] = b ? b.len : -1; info[4 * i + 2] = coh;
    if (a && b) { const d1 = a.len, d2 = b.len; for (let c = 0; c < 4; c++) out[4 * i + c] = (d2 * r1[c] + d1 * r2[c]) / (d1 + d2);
      olab[i] = d1 <= d2 ? a.lab : b.lab; lam[i] = smoothstep(P.cohLo, P.cohHi, Math.min(a.minCoh, b.minCoh, coh)); }
    else if (a || b) { const rr = a ? r1 : r2; for (let c = 0; c < 4; c++) out[4 * i + c] = rr[c]; olab[i] = (a || b).lab; lam[i] = 0.5 * smoothstep(P.cohLo, P.cohHi, Math.min((a || b).minCoh, coh)); }
    else lam[i] = 0;
  }
  return { col: out, lab: olab, lam, info };
}

function fillPass(R, st, dbg) {
  const F = orientationField(R, st);
  const ord = onionOrder(R, st);
  const ct = coherenceTransport(R, st, F, ord);
  const br = bridge(R, st, F, ord);
  const { N } = R; const col = new Float32Array(4 * N), lab = new Uint8Array(N);
  for (let i = 0; i < N; i++) { if (st[i] !== 1) continue; const l = br.lam[i];
    for (let c = 0; c < 4; c++) col[4 * i + c] = l * br.col[4 * i + c] + (1 - l) * ct.col[4 * i + c];
    lab[i] = l >= 0.5 ? br.lab[i] : ct.lab[i]; }
  if (dbg) { dbg.ct = ct; dbg.br = br; dbg.F = F; dbg.ord = ord; }
  return { col, lab };
}

// ------------------------------------------------------------------ main
function main() {
  const args = process.argv.slice(2); const flags = new Set(args.filter(a => a.startsWith('--'))); const pos = args.filter(a => !a.startsWith('--'));
  const outDir = pos[0] || 'build';
  const W = 2244, H = 2804;
  const px = fs.readFileSync('build/paintedPixels'), lab = fs.readFileSync('build/id');
  const parts = JSON.parse(fs.readFileSync('Data/parts.json', 'utf8')).parts;
  const z = new Int32Array(256).fill(-1); z[0] = -1000000; for (const p of parts) z[p.n] = p.z;
  const bbox = []; for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const l = lab[y * W + x]; const b = bbox[l] || (bbox[l] = [x, y, x, y]);
    if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (x > b[2]) b[2] = x; if (y > b[3]) b[3] = y; }
  const G = { W, H, px, lab, z, bbox, regionLabels: REGIONS.map(r => r.label) };
  const fill = Buffer.alloc(W * H * 4), flab = Buffer.alloc(W * H), fmask = Buffer.alloc(W * H);
  const t0 = Date.now(); const dbgAll = {};
  REGIONS.forEach((reg, ri) => {
    const R = setupRegion(G, reg); const st = baseState(R); const dbg = {};
    const nh = detectHalo(R, st); console.log(reg.name, 'halo px', nh);
    const res = fillPass(R, st, dbg); dbgAll[reg.name] = { R, st, res, dbg };
    for (let y = 0; y < R.h; y++) for (let x = 0; x < R.w; x++) { const i = y * R.w + x; if (st[i] !== 1) continue; const gi = (y + R.y0) * W + (x + R.x0);
      let a = Math.round(res.col[4 * i + 3]); a = Math.max(0, Math.min(255, a));
      for (let c = 0; c < 3; c++) fill[4 * gi + c] = Math.max(0, Math.min(a, Math.round(res.col[4 * i + c])));
      fill[4 * gi + 3] = a; flab[gi] = a < 8 ? 0 : res.lab[i]; fmask[gi] = ri + 1; }
    console.log(reg.name, 'unknown px', st.reduce((s, v) => s + (v === 1), 0), 'ms', Date.now() - t0);
  });
  fs.mkdirSync(outDir, { recursive: true });
  fs.writeFileSync(path.join(outDir, 'fill'), fill); fs.writeFileSync(path.join(outDir, 'fill-label'), flab); fs.writeFileSync(path.join(outDir, 'fill-mask'), fmask);
  if (flags.has('--debug')) debugDump(G, dbgAll, outDir);
  if (flags.has('--preview')) previews(G, fill, fmask, outDir);
}

// ------------------------------------------------------------------ previews (all composited over white)
function previews(G, fill, fmask, outDir) {
  const { W, H, px, lab } = G; const sheet = []; const crops = {};
  REGIONS.forEach((reg, ri) => {
    const n = reg.label; const rv = reg.reveal || {};
    const th = (rv.rot || 0) * Math.PI / 180, cs = Math.cos(th), sn = Math.sin(th), pv = rv.pivot || [0, 0], tt = rv.t || [0, 0];
    const fwd = (x, y) => [cs * (x - pv[0]) - sn * (y - pv[1]) + pv[0] + tt[0], sn * (x - pv[0]) + cs * (y - pv[1]) + pv[1] + tt[1]];
    let bx0 = W, by0 = H, bx1 = 0, by1 = 0;
    const grow = (x, y) => { bx0 = Math.min(bx0, Math.floor(x)); by0 = Math.min(by0, Math.floor(y)); bx1 = Math.max(bx1, Math.ceil(x)); by1 = Math.max(by1, Math.ceil(y)); };
    const b = G.bbox[n]; grow(b[0], b[1]); grow(b[2], b[3]);
    for (const [x, y] of [[b[0], b[1]], [b[2], b[1]], [b[0], b[3]], [b[2], b[3]]]) { const q = fwd(x, y); grow(q[0], q[1]); }
    const x0 = Math.max(0, bx0 - 80), y0 = Math.max(0, by0 - 80), x1 = Math.min(W - 1, bx1 + 80), y1 = Math.min(H - 1, by1 + 80);
    const w = x1 - x0 + 1, h = y1 - y0 + 1;
    const orig = Buffer.alloc(w * h * 3), filled = Buffer.alloc(w * h * 3), reveal = Buffer.alloc(w * h * 3);
    const base = new Float32Array(4);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      const gi = (y + y0) * W + (x + x0), o = (y * w + x) * 3;
      for (let c = 0; c < 3; c++) orig[o + c] = Math.min(255, px[4 * gi + c] + 255 - px[4 * gi + 3]);
      const src = fmask[gi] === ri + 1 ? fill : px;
      for (let c = 0; c < 4; c++) base[c] = src[4 * gi + c];
      for (let c = 0; c < 3; c++) filled[o + c] = Math.min(255, Math.round(base[c] + 255 - base[3]));
      // displaced part layer, bilinear, premultiplied
      const qx = x + x0 - pv[0] - tt[0], qy = y + y0 - pv[1] - tt[1];
      const sx = cs * qx + sn * qy + pv[0], sy = -sn * qx + cs * qy + pv[1];
      const fx0 = Math.floor(sx), fy0 = Math.floor(sy), fx = sx - fx0, fy = sy - fy0; const pc = [0, 0, 0, 0];
      for (let k = 0; k < 4; k++) { const xx = fx0 + (k & 1), yy = fy0 + (k >> 1); if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue; const j = yy * W + xx; if (lab[j] !== n) continue;
        const wt = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy); for (let c = 0; c < 4; c++) pc[c] += wt * px[4 * j + c]; }
      for (let c = 0; c < 4; c++) base[c] = pc[c] + base[c] * (1 - pc[3] / 255);
      for (let c = 0; c < 3; c++) reveal[o + c] = Math.max(0, Math.min(255, Math.round(base[c] + 255 - base[3])));
    }
    writePNG(path.join(outDir, `${reg.name}_orig.png`), w, h, orig);
    writePNG(path.join(outDir, `${reg.name}_filled.png`), w, h, filled);
    writePNG(path.join(outDir, `${reg.name}_reveal.png`), w, h, reveal);
    sheet.push({ w, h, filled, reveal }); crops[reg.name] = [x0, y0, w, h];
  });
  // contact sheet: one row per region (filled | reveal), then scaled to 50 %
  const gap = 16; const SW = Math.max(...sheet.map(s => 2 * s.w + 3 * gap)), SH = sheet.reduce((a, s) => a + s.h + gap, gap);
  const big = Buffer.alloc(SW * SH * 3, 255); let oy = gap;
  for (const s of sheet) { for (const [k, im] of [[0, s.filled], [1, s.reveal]]) { const ox = gap + k * (s.w + gap);
      for (let y = 0; y < s.h; y++) im.copy(big, ((oy + y) * SW + ox) * 3, y * s.w * 3, (y + 1) * s.w * 3); }
    oy += s.h + gap; }
  const sw = SW >> 1, sh = SH >> 1, small = Buffer.alloc(sw * sh * 3);
  for (let y = 0; y < sh; y++) for (let x = 0; x < sw; x++) for (let c = 0; c < 3; c++) {
    const a = big[((2 * y) * SW + 2 * x) * 3 + c] + big[((2 * y) * SW + 2 * x + 1) * 3 + c] + big[((2 * y + 1) * SW + 2 * x) * 3 + c] + big[((2 * y + 1) * SW + 2 * x + 1) * 3 + c];
    small[(y * sw + x) * 3 + c] = (a + 2) >> 2; }
  writePNG(path.join(outDir, 'allpreviews.png'), sw, sh, small);
  fs.writeFileSync(path.join(outDir, "previews.json"), JSON.stringify(crops));
}

function debugDump(G, dbgAll, outDir) {
  for (const [name, D] of Object.entries(dbgAll)) {
    const { R, st, res, dbg } = D; const { w, h, C } = R; const s = 2;
    const img = (fn) => { const rgb = Buffer.alloc(w * h * 3 * s * s); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = y * w + x; const c = fn(i);
      for (let dy = 0; dy < s; dy++) for (let dx = 0; dx < s; dx++) { const o = ((y * s + dy) * w * s + x * s + dx) * 3; rgb[o] = c[0]; rgb[o + 1] = c[1]; rgb[o + 2] = c[2]; } } return rgb; };
    const ow = (arr, i) => { const a = arr[4 * i + 3]; return [0, 1, 2].map(c => Math.max(0, Math.min(255, Math.round(arr[4 * i + c] + 255 - a)))); };
    const comp = (arr) => (i) => st[i] === 1 ? ow(arr, i) : ow(C, i);
    writePNG(path.join(outDir, `dbg_${name}_ct.png`), w * s, h * s, img(comp(dbg.ct.col)));
    writePNG(path.join(outDir, `dbg_${name}_br.png`), w * s, h * s, img(comp(dbg.br.col)));
    writePNG(path.join(outDir, `dbg_${name}_fin.png`), w * s, h * s, img(comp(res.col)));
    writePNG(path.join(outDir, `dbg_${name}_lam.png`), w * s, h * s, img(i => st[i] === 1 ? [Math.round(255 * dbg.br.lam[i]), 0, 0] : ow(C, i).map(v => v >> 1)));
    // orientation field viz: hue by angle, brightness by coherence
    writePNG(path.join(outDir, `dbg_${name}_field.png`), w * s, h * s, img(i => { const vx = dbg.F.Vx[i], vy = dbg.F.Vy[i]; const coh = Math.min(1, Math.hypot(vx, vy)); const a = Math.atan2(vy, vx);
      const r = 0.5 + 0.5 * Math.cos(a), g = 0.5 + 0.5 * Math.cos(a - 2.094), b = 0.5 + 0.5 * Math.cos(a + 2.094); const k = st[i] === 1 ? 1 : 0.6;
      return [r, g, b].map(v => Math.round(255 * k * (0.15 + 0.85 * coh * v))); }));
  }
}

main();
