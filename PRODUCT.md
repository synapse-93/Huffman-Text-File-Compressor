# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

## Users

General users compressing and restoring local files and folders (documents such as `.pdf`, `.docx`, `.pptx`, source code such as `.py`, `.c`, `.cpp`, `.js`, images such as `.png`, `.jpg`, `.bmp`, `.svg`, and nested project directories).

## Product Purpose

Let anyone drag in or select any file or folder, compress it losslessly into a `.huf` archive using Huffman coding, inspect the resulting space savings, byte entropy, code table, and Huffman tree through SVG vector diagrams, and restore the exact original bytes or folder structure on demand.

## Positioning

Unlike opaque archive utilities that hide how compression works, every compress run executes the real C Huffman encoder and turns the resulting frequency distribution, entropy gap, and binary prefix tree into interactive, inspectable SVG vector graphics while preserving exact bit-for-bit restoration.

## Operating Context

Users open the local web app in a desktop or mobile browser, drop or pick a file or directory, download the generated `.huf` archive (or upload an existing `.huf` to restore the original file or unpacked `.zip` folder), and inspect compression efficiency and tree structure without leaving the page.

## Capabilities and Constraints

- Compresses and restores any single file (`> 0` bytes) bit-for-bit, including documents (`.pdf`, `.docx`, `.pptx`, `.xlsx`), raster/vector images (`.png`, `.jpg`, `.jpeg`, `.webp`, `.bmp`, `.gif`, `.svg`), source code (`.py`, `.c`, `.cpp`, `.js`, `.ts`, `.html`, `.css`, `.json`), plain text, and arbitrary binaries.
- Compresses entire folders (including nested subdirectories and empty directories) by packing into a zero-padding lossless `HUFDIR1` stream encoded by the C Huffman core, and restores folders into a downloadable `.zip`.
- Stack: plain static HTML/CSS/JS frontend (`index.html`) served by Node.js + Express (`server.js`, managed via `npm`), backed by the C99 Huffman core (`main.c`, `huffman.c`, `compression.c`, `file_handler.c`).
- Statistics, byte frequency distributions, and the Huffman tree render via crisp SVG and vector diagrams with Light and Dark modes.
- 50 MB raw input upload limit for local web sessions; 0-byte files are rejected with a clear message.

## Evidence on Hand

- Live C99 encoder (`huffman_project.exe`) and `.huf` binary format (`CompressedHeader` + 256-entry frequency table + MSB-first bit stream).
- Live Node.js Express endpoints (`/api/health`, `/api/compress`, `/api/decompress`, `/api/analyze`, `/api/download/:jobId`).
- Built-in sample `.py`, `.bmp` image, and multi-file folder generators plus `npm test` verification suite.

## Product Principles

1. **Exactness first**: Compression and decompression must preserve every original byte without loss or silent corruption.
2. **Transparent mechanism**: Every stat, overhead cost, entropy bound, and tree branch is exposed visually rather than hidden behind a progress bar.
3. **Zero-friction intake**: Any file or folder works through one clear workflow without requiring command-line knowledge.
4. **Honest compression math**: When a file is tiny or already pre-compressed (like JPEG, PNG, DOCX, or PPTX), show header overhead and Shannon entropy honestly instead of obscuring the numbers.
