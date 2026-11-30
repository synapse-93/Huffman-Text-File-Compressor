# Huffman Studio — Lossless File & Folder Compressor

A lossless byte-level file and folder compression system powered by an optimized C99 Huffman coding core, wrapped with a Node.js (`npm` / Express) backend and a Swiss Plate single-screen tabbed frontend with Light/Dark modes and pure SVG vector diagnostics.

## Features

- **Compress Any File Type**: Supports documents (`.pdf`, `.docx`, `.pptx`, `.xlsx`), raster/vector images (`.png`, `.jpg`, `.jpeg`, `.webp`, `.bmp`, `.gif`, `.svg`), source code (`.py`, `.c`, `.cpp`, `.js`, `.ts`, `.html`, `.css`, `.json`), plain text, and arbitrary binaries bit-for-bit.
- **Compress Entire Folders**: Drag-and-drop or browse nested directories (`HUFDIR1` zero-padding lossless bundle) so the C Huffman core builds codes strictly from real file contents, and restores folders into downloadable `.zip` archives.
- **Live Asset Previews**: Shows PDF page counts, PPTX slide counts, DOCX part counts, image thumbnails and pixel dimensions (`W × H px`), and source-code line previews.
- **SVG & Vector Diagrams**:
  - **Huffman Encoding Pipeline SVG**: 4-stage visual overview on initial load.
  - **Storage & Overhead Vector Breakdown**: Compares uncompressed input against bit-packed Huffman payload, fixed header/table overhead (`1,296 B`), and net saved bytes.
  - **Shannon Entropy vs. Huffman Efficiency**: Plots theoretical entropy $H(X)$ against achieved average bits/byte and the 8-bit baseline.
  - **Symbol Frequency vs. Code-Length Chart**: Interactive dual-axis SVG column + polyline chart.
  - **Interactive Huffman Tree SVG**: Tidy non-overlapping binary tree supporting Left-to-Right and Top-to-Down orientations, `0`/`1` branch badges, symbol search, root-to-leaf path tracing, pan/zoom, and standalone `.svg` export.
- **Light & Dark Mode**: Persistent theme toggle that dynamically updates all UI surfaces and SVG vector diagrams.

## Prerequisites

- **Node.js & npm**: Node.js 18+ and npm
- **C Compiler**: `gcc` (C99, `-lm` math library) — precompiled `huffman_project.exe` is included for Windows

## Build & Run

### 1. Install npm Dependencies

```bash
npm install
```

### 2. Build the C Encoder Core (if recompiling)

**Linux / macOS:**
```bash
gcc -Wall -Wextra -std=c99 -O2 main.c huffman.c compression.c file_handler.c -o huffman_project -lm
```

**Windows (MinGW GCC):**
```powershell
gcc -Wall -Wextra -std=c99 -O2 main.c huffman.c compression.c file_handler.c -o huffman_project.exe -lm
```

### 3. Start the Web Application

```bash
npm start
```

Open `http://127.0.0.1:5000` in your browser.

### 4. Run Automated Tests

```bash
npm test
```

### 5. Deploy to Vercel

The repository uses Vercel's zero-config Express support (`module.exports = app` in `server.js`) paired with a pure Node.js Huffman fallback codec (`huffman-codec.js`), so the studio runs cleanly on Vercel Serverless Functions without `gcc` or native binaries:

- `server.js` serves `index.html` and `/api/*` through a single serverless Express entrypoint (`module.exports = app`) without calling `app.listen()` in serverless execution.
- On Vercel (`VERCEL=1`), `/api/compress` and `/api/decompress` return outputs via stateless Base64 payloads converted into browser `Blob` downloads (`3 MB` raw upload limit to fit Vercel's `4.5 MB` serverless payload ceiling), while local runs use the C99 binary (`50 MB` limit).

```bash
npx vercel
```

## API Overview

| Endpoint | Method | Description |
|---|---|---|
| `/` | `GET` | Serves `index.html` |
| `/api/health` | `GET` | Reports active engine (`c99` or `js-huffman`), runtime, and upload limit |
| `/api/analyze` | `POST` | Runs file frequency analysis & Shannon entropy estimate |
| `/api/compress` | `POST` | Compresses a file (`file`) or folder (`files[]` + `paths[]`), returning JSON stats, document/image/code metadata, and `/api/download/<jobId>` (or stateless Base64 on Vercel) |
| `/api/decompress` | `POST` | Decompresses `.huf` archives; unpacks `HUFDIR1` folder streams to `.zip` |
| `/api/download/:jobId` | `GET` | Streams the produced `.huf`, restored file, or restored `.zip` (local persistent server) |

## Repository Structure

- `server.js` — Node.js Express server (`module.exports = app` for Vercel zero-config), C99/JS codec router, `HUFDIR1` folder bundler/unpacker, metadata inspector, and download job registry
- `huffman-codec.js` — Pure-JS Min-Heap Huffman codec compatible with C99 `.huf` archives (supports both 32-bit and 64-bit LP64 headers)
- `vercel.json` & `.vercelignore` — Vercel configuration and serverless bundle exclusions
- `package.json` — npm dependencies (`express`, `multer`, `adm-zip`) and scripts (`start`, `dev`, `test`)
- `test.js` — End-to-end integration tests for `.py`, `.c`, `.cpp`, `.js`, `.bmp`, `.pdf`, `.docx`, `.pptx`, folders, empty-file validation, and Vercel stateless/codec parity
- `main.c` — Interactive C CLI menu & session controller
- `huffman.h` / `huffman.c` — Min-heap priority queue, tree builder, code generator
- `compression.h` / `compression.c` — `.huf` binary format, $O(1)$ code lookup encoding, bit-stream decoder
- `file_handler.h` / `file_handler.c` — File I/O, Shannon entropy estimation, path helpers
- `index.html` — Split-workbench Light/Dark frontend & native SVG vector engine
- `PRODUCT.md` / `DESIGN.md` — Product truth and design system specifications
- `architecture.md` / `context.md` — System architecture and engineering decision log
