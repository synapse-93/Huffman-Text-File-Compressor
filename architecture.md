# System Architecture

## High-Level Data Flow

```
Browser (index.html — Split Workbench, Light/Dark Theme)
  │  Single file (document / image / source code / binary) OR recursive folder traversal
  ▼
Node.js + Express Bridge (server.js / api/index.js on Vercel)
  │  If folder: packs files + empty dirs into lossless HUFDIR1 byte stream
  │  Inspects PDF pages, PPTX slides, DOCX parts, image dimensions, or code lines
  │  Uses compiled C binary locally (options 1, 2, 3, 5) or huffman-codec.js on Vercel
  ▼
Huffman Core (huffman_project locally / huffman-codec.js in Vercel Serverless)
  │  Byte tally [0..255] -> MinHeap -> HuffmanTree -> O(1) LUT bit-packed .huf
  ▼
Node.js + Express Bridge (server.js)
  │  Parses code table & stats, computes Shannon entropy H(X), returns job or Base64 blob
  │  On decompress: detects HUFDIR1 stream and packages restored files into .zip
  ▼
Browser (index.html)
  └─ Dynamically renders theme-aware SVG vector plates & interactive Huffman tree
```

---

## 1. C Core Modules (`*.c`, `*.h`)

### `huffman.c` / `huffman.h`
- **Min-Heap (`MinHeap`)**: Array-backed priority queue (`MAX_NODES = 512`) ordering `HuffmanNode*` by `frequency`.
- **Tree Construction (`build_huffman_tree`)**: Inserts all non-zero byte counts `0..255`, handles single-unique-byte files (`root->left = only`, code `"0"`), and merges the two minimum nodes until one root remains.
- **Code Generation (`generate_codes`)**: DFS assigning `'0'` for left and `'1'` for right (`MAX_CODE_LEN = 256`).

### `compression.c` / `compression.h`
- **`.huf` Binary Layout** (`MAGIC_NUMBER = 0xABCD1234UL`):
  1. `CompressedHeader` (`#pragma pack(push, 1)`): `magic`, `original_size`, `compressed_bits`, `unique_chars`, `original_name[256]`.
  2. `freq_table[256]` (`256 * sizeof(unsigned long)` bytes).
  3. MSB-first bit-packed payload (`ceil(compressed_bits / 8)` bytes).
- **$O(1)$ Lookup Encoding**: `compress_file()` populates a 256-entry `code_lut[256]` and `len_lut[256]` array before encoding, passing exact lengths to `write_bit_string()` to encode large files, images, and folders in linear $O(N)$ time.

### `file_handler.c` / `file_handler.h`
- Binary-safe file reads (`"rb"`), size checks, path helpers, and Shannon entropy estimation (`-sum(p * log2(p))`).

---

## 2. Folder Container Format (`HUFDIR1`)

To compress folders without `.tar` 512-byte zero-padding (which would flood the Huffman tree with artificial `0x00` bytes), `server.js` uses a compact lossless stream:

```
[Header: 16 bytes]
  magic       : 8 bytes  = b"HUFDIR1\x00"
  version     : uint32 LE = 1
  entry_count : uint32 LE = N

[Entry 0..N-1]
  entry_type  : uint8     = 0 (directory) | 1 (file)
  path_len    : uint16 LE
  rel_path    : path_len bytes (UTF-8, POSIX '/' separators, sanitized)
  (if file) file_size : uint64 LE
  (if file) payload   : file_size raw bytes (zero padding)
```

On decompression, `tryUnpackFolderToZip()` verifies the magic header, version, path safety, and exact byte-length integrity (`pos === totalSize`) before writing a `.zip` archive via `adm-zip`.

---

## 3. Node.js / Express Bridge (`server.js`)

- **Subprocess Driver (`runHuffman`)**: Uses `child_process.spawn()` with UTF-8 `stdin`/`stdout` and a 60s timeout.
- **Upload Handling (`multer`)**: Streams multipart single-file (`file`) and folder (`files[]` + `paths[]`) uploads to an OS temp staging directory and removes staged files in `finally`.
- **Fixed-Width Table Parser (`CODE_ROW_RE`)**: Captures all 256 byte labels cleanly, including `'|'` (ASCII 124).
- **Metadata Inspection (`inspectFileMetadata`)**:
  - `.pdf`: extracts `%PDF-x.y` version and `/Type /Page` count.
  - `.docx`, `.pptx`, `.xlsx`: inspects OOXML ZIP entries via `adm-zip` for parts count, PowerPoint slide count, or Excel sheet count.
  - Images (`.png`, `.jpg`, `.bmp`, `.gif`, `.webp`, `.svg`): reads native binary headers for pixel dimensions (`width`, `height`).
  - Code/Text (`.py`, `.c`, `.cpp`, `.js`, etc.): counts lines.
- **Job Registry (`JOBS`)**: TTL-bounded store (`15 min`, max `40` active jobs) serving downloads at `/api/download/:jobId`.

---

## 4. Frontend & SVG Vector Engine (`index.html`)

- **Swiss Plate Single-Screen Tabbed Studio**: Top `48px` specimen bar, persistent `command-band` (full-window auto-detecting dropzone for `.huf` vs. file/folder + 5-cell telemetry strip), and `42px` workspace tabs (`01 · Tree & Overview`, `02 · Frequency & Codes`, `03 · File / Folder Details`) keeping the entire workflow in one desktop viewport without vertical scrolling.
- **Theme-Aware Native SVG Plates (`PLATE 01`–`PLATE 05`)**: Zero external JS libraries; `#pipelineSvg`, `#sizeDiagramSvg`, `#entropyDiagramSvg`, `#freqDiagramSvg`, `#folderDiagramSvg`, and `#treeSvg` read CSS custom properties from `:root` / `[data-theme="dark"]` and re-render dynamically when Light/Dark mode changes.
