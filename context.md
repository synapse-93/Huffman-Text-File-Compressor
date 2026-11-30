# Project Context & Maintenance Notes

## Core Principle

This project preserves the C99 Huffman Compression System (`main.c`, `huffman.c`, `compression.c`, `file_handler.c`) as the primary local engine, paired with a binary-compatible pure-Node.js fallback (`huffman-codec.js`) and Vercel zero-config Express export (`module.exports = app` in `server.js`) so the application deploys cleanly to Vercel without native compilation.

---

## Key Engineering Decisions

### 1. Migration from Python/Flask (`app.py`) to Node.js/npm (`server.js`) & Vercel Serverless
- `app.py` was replaced with `server.js` + `package.json` (`express`, `multer`, `adm-zip`) so anyone can start and test the web app reliably via `npm install`, `npm start`, and `npm test` without Python virtual-environment or multi-interpreter `ModuleNotFoundError` issues.
- `server.js` exports `module.exports = app` cleanly (skipping `app.listen()` when `VERCEL=1`) for Vercel's zero-config Express runtime. On Vercel, `server.js` switches to `huffman-codec.js` (supporting both 32-bit LLP64 and 64-bit LP64 `.huf` archives), enforces a `3 MB` raw upload ceiling for serverless payload bounds, and returns `downloadDataBase64` so downloads never depend on shared lambda memory or `/tmp` state.
- The `HUFDIR1` binary folder format and all `/api/*` JSON contracts remain 100% compatible.

### 2. $O(1)$ Lookup Table Optimization in `compression.c`
- `compress_file()` builds `code_lut[256]` and `len_lut[256]` once before the encoding loop, reducing encoding complexity from $O(256 \cdot N)$ to $O(N)$ for large documents, images, and folder archives while producing 100% byte-identical `.huf` files.

### 3. Exact Bit-for-Bit Documents (`.pdf`, `.pptx`, `.docx`), Images, and Source Code
- `.pdf`, `.pptx`, `.docx`, raster/vector images (`.png`, `.jpg`, `.webp`, `.bmp`, `.gif`, `.svg`), and source/text files (`.py`, `.c`, `.cpp`, `.js`, `.ts`, `.json`, `.txt`, etc.) are compressed at raw byte level by `huffman_project` so decompression restores the exact original file bit-for-bit.
- `server.js` extracts non-intrusive metadata (PDF page counts, PPTX slide counts, DOCX parts, native binary image dimensions, code line counts) without altering the bytes fed to Huffman. Pre-compressed containers (`.docx`, `.pptx`, `.png`, `.jpg`) sit near 8 bits/byte entropy, which the UI reports honestly.

### 4. Why `HUFDIR1` Is Used for Folders Instead of `.zip` or `.tar`
- Running Huffman on top of a `DEFLATE`-compressed `.zip` masks real symbol entropy, while `.tar` pads headers and files to 512-byte blocks with `0x00` bytes that skew the Huffman tree.
- `HUFDIR1` packs files and empty directories with zero padding, encoding real content bytes and unpacking verified streams back to `.zip` on decompression.

### 5. Fixed-Width Code Table Parsing (`|` Bug Fix) & JSON Download Jobs
- `CODE_ROW_RE` in `server.js` matches the exact 5-character symbol column printed by `huffman.c` so ASCII `124` (`'|'`) parses alongside all `0..255` byte values.
- `/api/compress` and `/api/decompress` return JSON telemetry paired with `/api/download/:jobId` rather than stuffing large code tables into HTTP headers.

### 6. Swiss Plate & Crosshair Design Language + Tabbed UX
- Product truth, visual tokens, and surface contracts live in `PRODUCT.md`, `DESIGN.md`, `.impeccable/design.json`, and `.impeccable/surfaces/index-html.md` (`seed:abbf398f2c162b3e`, `design-annual-s-plate-section`).
- `index.html` uses a single-screen tabbed studio UX with global drag-and-drop auto-detection (`.huf` archives route directly to Restore; everything else routes to Compress), Light/Dark mode persistence, sharp `2px` architectural hairline grids, corner registration crosshairs (`+`), and zero external JS dependencies.

---

## Known Constraints & Invariants

1. **Platform Word Size**: `compression.c` writes `CompressedHeader` and `freq_table[256]` using `unsigned long` (4 bytes on Windows MinGW LLP64, 8 bytes on 64-bit Linux LP64). `.huf` files are compatible within the same OS/ABI word size.
2. **Minimum Input Size**: `huffman_project` rejects 0-byte files (`[ERROR] Source file is empty`). Single-byte and single-unique-symbol files encode with code `"0"`.
3. **Upload Limit**: `MAX_FILE_SIZE` in `server.js` is `50 MB`.
4. **Printf Format Coupling**: `server.js` regex parsers depend on exact column widths and labels in `main.c`, `huffman.c`, `compression.c`, and `file_handler.c`.

---

## Verification Checklist

- Rebuild C binary with `gcc -Wall -Wextra -std=c99 -O2 main.c huffman.c compression.c file_handler.c -o huffman_project.exe -lm` after any C change.
- Run `npm test` to verify bit-exact round-trips for `.py`, `.c`, `.cpp`, `.js`, `.bmp`, `.pdf`, `.docx`, `.pptx`, and nested folders.
- Run `impeccable detect --json index.html` and confirm `[]` (exit 0).
- Verify Light/Dark themes, mobile `390×844` layout, and SVG tree interactions in Chrome.
