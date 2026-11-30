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

## API Overview

| Endpoint | Method | Description |
|---|---|---|
| `/` | `GET` | Serves `index.html` |
| `/api/health` | `GET` | Reports C executable readiness, Node.js runtime, platform, and upload limit |
| `/api/analyze` | `POST` | Runs C option `1` (file analysis & Shannon entropy estimate) |
| `/api/compress` | `POST` | Compresses a file (`file`) or folder (`files[]` + `paths[]`), returning JSON stats, document/image/code metadata, and `/api/download/<jobId>` |
| `/api/decompress` | `POST` | Decompresses `.huf` archives; unpacks `HUFDIR1` folder streams to `.zip` |
| `/api/download/:jobId` | `GET` | Streams the produced `.huf`, restored file, or restored `.zip` |

## Repository Structure

- `server.js` — Node.js Express server, `HUFDIR1` folder bundler/unpacker, PDF/DOCX/PPTX/image/code metadata inspector, and download job registry
- `package.json` — npm dependencies (`express`, `multer`, `adm-zip`) and scripts (`start`, `dev`, `test`)
- `test.js` — End-to-end integration tests for `.py`, `.c`, `.cpp`, `.js`, `.bmp`, `.pdf`, `.docx`, `.pptx`, folders, and empty-file validation
- `main.c` — Interactive C CLI menu & session controller
- `huffman.h` / `huffman.c` — Min-heap priority queue, tree builder, code generator
- `compression.h` / `compression.c` — `.huf` binary format, $O(1)$ code lookup encoding, bit-stream decoder
- `file_handler.h` / `file_handler.c` — File I/O, Shannon entropy estimation, path helpers
- `index.html` — Split-workbench Light/Dark frontend & native SVG vector engine
- `PRODUCT.md` / `DESIGN.md` — Product truth and design system specifications
- `architecture.md` / `context.md` — System architecture and engineering decision log
