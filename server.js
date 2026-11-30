/**
 * server.js — Node.js / Express backend for Huffman Studio.
 *
 * Bridges the web frontend with the compiled C99 executable (`huffman_project`),
 * driving its interactive stdin/stdout menu cleanly without external Python deps.
 *
 * Capabilities:
 *   - Compress & restore any file bit-for-bit: documents (.pdf, .docx, .pptx),
 *     images (.png, .jpg, .bmp, .webp, .gif, .svg), source code (.py, .c, .cpp,
 *     .js, .ts, .html, .css, .json, etc.), plain text, and arbitrary binaries.
 *   - Compress entire folders (including empty subdirectories) via a lossless,
 *     zero-padding `HUFDIR1` stream so Huffman frequencies reflect real content,
 *     and unpack restored folder streams into downloadable `.zip` archives.
 *   - Extract format metadata (PDF pages, PPTX slide count, DOCX parts, image
 *     dimensions, source-code line counts) and compute Shannon entropy H(X).
 */

const { spawn } = require('child_process');
const crypto = require('crypto');
const fs = require('fs');
const os = require('os');
const path = require('path');
const AdmZip = require('adm-zip');
const express = require('express');
const multer = require('multer');
const huffmanCodec = require('./huffman-codec');

const BASE_DIR = __dirname;
const PORT = Number(process.env.PORT) || 5000;
const IS_VERCEL = Boolean(process.env.VERCEL || process.env.VERCEL_ENV);
const MAX_FILE_SIZE = IS_VERCEL ? 3 * 1024 * 1024 : 50 * 1024 * 1024;
const SUBPROCESS_TIMEOUT_MS = 60_000;
const JOB_TTL_MS = 15 * 60 * 1000;
const MAX_ACTIVE_JOBS = 40;

const HUFDIR_MAGIC = Buffer.from('HUFDIR1\0', 'ascii');
const HUFDIR_VERSION = 1;

let STAGE_DIR;
try {
  STAGE_DIR = fs.mkdtempSync(path.join(os.tmpdir(), 'huf_stage_'));
} catch {
  STAGE_DIR = os.tmpdir();
}
const JOBS = new Map(); // jobId -> { tmpDir, filePath, filename, mimetype, createdAt }

// ---------------------------------------------------------------------------
// Locate compiled C executable
// ---------------------------------------------------------------------------

function findExecutable() {
  if (IS_VERCEL) return null;
  const candidates = process.platform === 'win32'
    ? ['huffman_project.exe', 'huffman_project', 'a.out']
    : ['huffman_project', 'a.out', 'huffman_project.exe'];

  for (const name of candidates) {
    const full = path.join(BASE_DIR, name);
    try {
      const stat = fs.statSync(full);
      if (stat.isFile()) {
        if (process.platform === 'win32') return full;
        fs.accessSync(full, fs.constants.X_OK);
        return full;
      }
    } catch {
      // try next candidate
    }
  }
  return null;
}

const EXECUTABLE = findExecutable();

// ---------------------------------------------------------------------------
// Download job registry
// ---------------------------------------------------------------------------

function pruneJobs() {
  const now = Date.now();
  for (const [jid, meta] of JOBS.entries()) {
    if (now - meta.createdAt > JOB_TTL_MS) {
      JOBS.delete(jid);
      fs.rmSync(meta.tmpDir, { recursive: true, force: true });
    }
  }
  while (JOBS.size >= MAX_ACTIVE_JOBS) {
    let oldestKey = null;
    let oldestTime = Infinity;
    for (const [jid, meta] of JOBS.entries()) {
      if (meta.createdAt < oldestTime) {
        oldestTime = meta.createdAt;
        oldestKey = jid;
      }
    }
    if (!oldestKey) break;
    const meta = JOBS.get(oldestKey);
    JOBS.delete(oldestKey);
    if (meta) fs.rmSync(meta.tmpDir, { recursive: true, force: true });
  }
}

function registerJob(tmpDir, filePath, filename, mimetype = 'application/octet-stream') {
  pruneJobs();
  const jobId = crypto.randomBytes(8).toString('hex');
  JOBS.set(jobId, { tmpDir, filePath, filename, mimetype, createdAt: Date.now() });
  return jobId;
}

// ---------------------------------------------------------------------------
// Drive the interactive C CLI via stdin/stdout
// ---------------------------------------------------------------------------

function runHuffman(lines, timeoutMs = SUBPROCESS_TIMEOUT_MS) {
  return new Promise((resolve, reject) => {
    if (!EXECUTABLE) {
      return reject(new Error(
        'Huffman executable not found next to server.js. Build it first with gcc/make (see README.md).'
      ));
    }

    const child = spawn(EXECUTABLE, [], {
      cwd: BASE_DIR,
      env: { ...process.env, TERM: 'xterm' },
      windowsHide: true,
    });

    const stdoutChunks = [];
    const stderrChunks = [];
    let settled = false;

    const timer = setTimeout(() => {
      if (settled) return;
      settled = true;
      child.kill('SIGKILL');
      reject(new Error('The Huffman engine timed out. Try a smaller input.'));
    }, timeoutMs);

    child.stdout.on('data', (chunk) => stdoutChunks.push(chunk));
    child.stderr.on('data', (chunk) => stderrChunks.push(chunk));

    child.on('error', (err) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      reject(new Error(`Could not start the Huffman engine: ${err.message}`));
    });

    child.on('close', (code) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      resolve({
        stdout: Buffer.concat(stdoutChunks).toString('utf8'),
        stderr: Buffer.concat(stderrChunks).toString('utf8'),
        code,
      });
    });

    child.stdin.write(`${lines.join('\n')}\n`, 'utf8');
    child.stdin.end();
  });
}

function firstError(text) {
  for (const line of String(text || '').split(/\r?\n/)) {
    const trimmed = line.trim();
    if (trimmed.startsWith('[ERROR]')) {
      return trimmed.slice('[ERROR]'.length).trim();
    }
  }
  return null;
}

// ---------------------------------------------------------------------------
// Output parsers (matched against huffman.c / compression.c / file_handler.c)
// ---------------------------------------------------------------------------

function matchInt(re, text, fallback = 0) {
  const m = text.match(re);
  return m ? parseInt(m[1], 10) : fallback;
}

function matchFloat(re, text, fallback = 0.0) {
  const m = text.match(re);
  return m ? parseFloat(m[1]) : fallback;
}

// Fixed-width 5-character symbol column printed by display_huffman_codes() in huffman.c.
const CODE_ROW_RE = /^\s*\|\s(.{5})\s\|\s*(-?\d+)\s*\|\s*(\d+)\s*\|\s*([01]+)\s*\|\s*$/gm;
const FREQ_ROW_RE = /^\s*\|\s(.{5})\s\|\s*(\d+)\s*\|\s*(#+)\s*\|\s*$/gm;

function cleanCharLabel(label) {
  const trimmed = label.trim();
  const m = trimmed.match(/^'(.)\s+'$/);
  return m ? `'${m[1]}'` : trimmed;
}

function parseCompressionStats(text) {
  return {
    originalBytes: matchInt(/Original Size\s*:\s*(\d+)\s*bytes/, text),
    payloadBits: matchInt(/Payload Bits\s*:\s*(\d+)\s*bits/, text),
    compressedBytes: matchInt(/Payload Bytes\s*:\s*(\d+)\s*bytes/, text),
    totalFileBytes: matchInt(/Total \.huf Size:\s*(\d+)\s*bytes/, text),
    compressionRatio: matchFloat(/Compression Ratio\s*:\s*([\d.]+)\s*:\s*1/, text),
    spaceSaving: matchFloat(/Space Saving\s*:\s*(-?[\d.]+)\s*%/, text),
  };
}

function parseHuffmanCodes(text) {
  const codes = {};
  let totalFreq = 0;
  CODE_ROW_RE.lastIndex = 0;

  let m;
  while ((m = CODE_ROW_RE.exec(text)) !== null) {
    const [, rawLabel, asciiStr, freqStr, code] = m;
    const freq = parseInt(freqStr, 10);
    const asciiInt = parseInt(asciiStr, 10);
    totalFreq += freq;
    const label = cleanCharLabel(rawLabel);
    codes[label] = {
      ascii: asciiInt,
      hex: `0x${(asciiInt & 0xff).toString(16).toUpperCase().padStart(2, '0')}`,
      frequency: freq,
      code,
      length: code.length,
    };
  }

  let shannonEntropy = 0;
  if (totalFreq > 0) {
    for (const info of Object.values(codes)) {
      const p = info.frequency / totalFreq;
      info.share = Number((p * 100).toFixed(4));
      if (p > 0) shannonEntropy -= p * Math.log2(p);
    }
  }

  const unique = matchInt(/Unique characters:\s*(\d+)/, text, Object.keys(codes).length);
  let avgLen = matchFloat(/Average code length\s*:\s*([\d.]+)/, text, 0);
  if (avgLen === 0 && totalFreq > 0) {
    let weighted = 0;
    for (const v of Object.values(codes)) weighted += v.frequency * v.length;
    avgLen = weighted / totalFreq;
  }

  return {
    codes,
    uniqueChars: unique,
    avgLen,
    shannonEntropy: Number(shannonEntropy.toFixed(4)),
  };
}

function parseFileAnalysis(text) {
  const freqTable = {};
  FREQ_ROW_RE.lastIndex = 0;
  let m;
  while ((m = FREQ_ROW_RE.exec(text)) !== null) {
    freqTable[cleanCharLabel(m[1])] = parseInt(m[2], 10);
  }
  return {
    fileSizeBytes: matchInt(/File Size\s*:\s*(\d+)\s*bytes/, text),
    totalCharacters: matchInt(/Total Chars\s*:\s*(\d+)/, text),
    uniqueCharacters: matchInt(/Unique Chars\s*:\s*(\d+)/, text),
    estimatedCompressionGain: matchFloat(/Est\. Compression Gain\s*:\s*([\d.]+)\s*%/, text),
    frequencyTable: freqTable,
  };
}

function parseDecompressionResult(text) {
  return {
    restoredSizeBytes: matchInt(/Restored Size\s*:\s*(\d+)\s*bytes/, text),
  };
}

// ---------------------------------------------------------------------------
// Path, HUFDIR1 folder packer/unpacker, and rich file metadata inspection
// ---------------------------------------------------------------------------

function safeSuffix(filename, fallback = '') {
  const ext = path.extname(filename || '').replace(/[^A-Za-z0-9.]/g, '').slice(0, 12);
  return ext || fallback;
}

function safeFilename(name, fallback = 'archive') {
  const base = path.basename(String(name || '').replace(/\\/g, '/')).trim();
  const clean = base.replace(/[<>:"/\\|?*\x00-\x1f]/g, '_').replace(/^[. ]+|[. ]+$/g, '');
  return clean.slice(0, 120) || fallback;
}

function sanitizeRelPath(rawPath) {
  if (!rawPath) return null;
  const norm = String(rawPath).replace(/\\/g, '/').replace(/^\/+|\/+$/g, '');
  const parts = [];
  for (const part of norm.split('/')) {
    if (!part || part === '.') continue;
    if (part === '..' || part.includes('\0')) return null;
    parts.push(part);
  }
  return parts.length ? parts.join('/') : null;
}

function packFolderStream(uploadedFiles, relPaths, emptyDirs, outStreamPath, folderName) {
  const entries = [];
  const seenDirs = new Set();
  const seenFiles = new Set();
  const manifestFiles = [];
  let rawBytes = 0;

  for (const rawDir of emptyDirs || []) {
    const relDir = sanitizeRelPath(rawDir);
    if (relDir && !seenDirs.has(relDir)) {
      seenDirs.add(relDir);
      entries.push({ kind: 'dir', relPath: relDir });
    }
  }

  uploadedFiles.forEach((f, idx) => {
    const rawRel = (relPaths && relPaths[idx]) ? relPaths[idx] : f.originalname;
    const relPath = sanitizeRelPath(rawRel);
    if (!relPath || seenFiles.has(relPath)) return;
    seenFiles.add(relPath);

    const slashIdx = relPath.lastIndexOf('/');
    if (slashIdx > 0) seenDirs.add(relPath.slice(0, slashIdx));

    rawBytes += f.size;
    if (rawBytes > MAX_FILE_SIZE) {
      throw new Error(`Folder contents exceed max upload size (${MAX_FILE_SIZE / (1024 * 1024)} MB).`);
    }

    entries.push({ kind: 'file', relPath, diskPath: f.path, size: f.size });
    manifestFiles.push({ path: relPath, size: f.size });
  });

  if (entries.length === 0) {
    throw new Error('Selected folder contains no files or subdirectories.');
  }

  const fd = fs.openSync(outStreamPath, 'w');
  try {
    const hdr = Buffer.alloc(16);
    HUFDIR_MAGIC.copy(hdr, 0);
    hdr.writeUInt32LE(HUFDIR_VERSION, 8);
    hdr.writeUInt32LE(entries.length, 12);
    fs.writeSync(fd, hdr);

    for (const entry of entries) {
      const pathBuf = Buffer.from(entry.relPath, 'utf8');
      if (pathBuf.length > 65535) throw new Error(`Path too long: ${entry.relPath}`);

      const metaHead = Buffer.alloc(3);
      metaHead.writeUInt8(entry.kind === 'dir' ? 0 : 1, 0);
      metaHead.writeUInt16LE(pathBuf.length, 1);
      fs.writeSync(fd, metaHead);
      fs.writeSync(fd, pathBuf);

      if (entry.kind === 'file') {
        const sizeBuf = Buffer.alloc(8);
        sizeBuf.writeBigUInt64LE(BigInt(entry.size), 0);
        fs.writeSync(fd, sizeBuf);
        const fileData = fs.readFileSync(entry.diskPath);
        fs.writeSync(fd, fileData);
      }
    }
  } finally {
    fs.closeSync(fd);
  }

  return {
    folderName,
    fileCount: manifestFiles.length,
    dirCount: seenDirs.size,
    rawBytes,
    containerBytes: fs.statSync(outStreamPath).size,
    files: manifestFiles,
  };
}

function tryUnpackFolderToZip(restoredPath, zipOutPath, defaultFolderName = 'restored_folder') {
  const totalSize = fs.statSync(restoredPath).size;
  if (totalSize < 16) return null;

  const buf = fs.readFileSync(restoredPath);
  if (!buf.subarray(0, 8).equals(HUFDIR_MAGIC)) return null;
  const version = buf.readUInt32LE(8);
  const entryCount = buf.readUInt32LE(12);
  if (version !== HUFDIR_VERSION) return null;

  let pos = 16;
  const parsed = [];
  for (let i = 0; i < entryCount; i++) {
    if (pos + 3 > totalSize) return null;
    const etype = buf.readUInt8(pos);
    const pathLen = buf.readUInt16LE(pos + 1);
    pos += 3;
    if (pos + pathLen > totalSize) return null;

    let rawRel;
    try {
      rawRel = new TextDecoder('utf-8', { fatal: true }).decode(buf.subarray(pos, pos + pathLen));
    } catch {
      return null;
    }
    const relPath = sanitizeRelPath(rawRel);
    if (!relPath) return null;
    pos += pathLen;

    if (etype === 0) {
      parsed.push({ kind: 'dir', relPath, size: 0, offset: pos });
    } else if (etype === 1) {
      if (pos + 8 > totalSize) return null;
      const bigSize = buf.readBigUInt64LE(pos);
      if (bigSize > BigInt(totalSize)) return null;
      const fsize = Number(bigSize);
      pos += 8;
      if (pos + fsize > totalSize) return null;
      parsed.push({ kind: 'file', relPath, size: fsize, offset: pos });
      pos += fsize;
    } else {
      return null;
    }
  }

  if (pos !== totalSize) return null;

  const zip = new AdmZip();
  const restoredFiles = [];
  const topRoots = new Set();

  for (const item of parsed) {
    topRoots.add(item.relPath.split('/')[0]);
    if (item.kind === 'dir') {
      zip.addFile(`${item.relPath.replace(/\/+$/, '')}/`, Buffer.alloc(0));
    } else {
      const slice = buf.subarray(item.offset, item.offset + item.size);
      zip.addFile(item.relPath, Buffer.from(slice));
      restoredFiles.push({ path: item.relPath, size: item.size });
    }
  }

  zip.writeZip(zipOutPath);
  const folderName = topRoots.size === 1
    ? [...topRoots][0]
    : safeFilename(defaultFolderName, 'restored_folder');

  return {
    folderName,
    fileCount: restoredFiles.length,
    files: restoredFiles,
  };
}

function readImageDimensions(buf, ext) {
  try {
    if (ext === '.png' && buf.length >= 24 && buf.toString('ascii', 1, 4) === 'PNG') {
      return { format: 'PNG', width: buf.readUInt32BE(16), height: buf.readUInt32BE(20) };
    }
    if (ext === '.bmp' && buf.length >= 26 && buf.toString('ascii', 0, 2) === 'BM') {
      return { format: 'BMP', width: Math.abs(buf.readInt32LE(18)), height: Math.abs(buf.readInt32LE(22)) };
    }
    if (ext === '.gif' && buf.length >= 10 && buf.toString('ascii', 0, 3) === 'GIF') {
      return { format: 'GIF', width: buf.readUInt16LE(6), height: buf.readUInt16LE(8) };
    }
    if ((ext === '.jpg' || ext === '.jpeg') && buf.length >= 4 && buf[0] === 0xff && buf[1] === 0xd8) {
      let i = 2;
      while (i + 9 < buf.length) {
        if (buf[i] !== 0xff) break;
        const marker = buf[i + 1];
        if (marker === 0xc0 || marker === 0xc1 || marker === 0xc2) {
          return { format: 'JPEG', height: buf.readUInt16BE(i + 5), width: buf.readUInt16BE(i + 7) };
        }
        const segLen = buf.readUInt16BE(i + 2);
        if (segLen < 2) break;
        i += 2 + segLen;
      }
      return { format: 'JPEG' };
    }
    if (ext === '.webp' && buf.length >= 30 && buf.toString('ascii', 0, 4) === 'RIFF' && buf.toString('ascii', 8, 12) === 'WEBP') {
      const chunk = buf.toString('ascii', 12, 16);
      if (chunk === 'VP8X') {
        const w = 1 + buf.readUIntLE(24, 3);
        const h = 1 + buf.readUIntLE(27, 3);
        return { format: 'WEBP', width: w, height: h };
      }
      return { format: 'WEBP' };
    }
  } catch {
    // ignore malformed image metadata
  }
  return { format: ext.replace('.', '').toUpperCase() };
}

const IMAGE_EXTS = new Set(['.png', '.jpg', '.jpeg', '.webp', '.bmp', '.gif', '.svg', '.ico', '.tiff', '.tif']);
const DOC_EXTS = new Set(['.pdf', '.docx', '.pptx', '.xlsx', '.doc', '.ppt', '.xls', '.odt', '.odp', '.rtf']);
const CODE_EXTS = new Set([
  '.py', '.c', '.h', '.cpp', '.hpp', '.cc', '.js', '.mjs', '.cjs', '.ts', '.tsx',
  '.jsx', '.html', '.css', '.json', '.xml', '.yaml', '.yml', '.sql', '.sh',
  '.rs', '.go', '.java', '.rb', '.php', '.md', '.txt', '.csv', '.log', '.ini', '.toml',
]);

function inspectFileMetadata(srcPath, filename) {
  const ext = path.extname(filename || '').toLowerCase();

  if (ext === '.svg') {
    return { fileKind: 'image', imageInfo: { format: 'SVG (Vector)' } };
  }
  if (IMAGE_EXTS.has(ext)) {
    const head = Buffer.alloc(Math.min(65536, fs.statSync(srcPath).size));
    const fd = fs.openSync(srcPath, 'r');
    try {
      fs.readSync(fd, head, 0, head.length, 0);
    } finally {
      fs.closeSync(fd);
    }
    return { fileKind: 'image', imageInfo: readImageDimensions(head, ext) };
  }

  if (DOC_EXTS.has(ext)) {
    if (ext === '.pdf') {
      const buf = fs.readFileSync(srcPath);
      const headerMatch = buf.subarray(0, 32).toString('ascii').match(/%PDF-(\d+\.\d+)/);
      const textSlice = buf.toString('latin1');
      const pages = (textSlice.match(/\/Type\s*\/Page\b/g) || []).length;
      return {
        fileKind: 'document',
        docInfo: {
          format: 'PDF',
          version: headerMatch ? headerMatch[1] : null,
          pageCount: pages > 0 ? pages : null,
        },
      };
    }

    if (ext === '.docx' || ext === '.pptx' || ext === '.xlsx') {
      const docInfo = { format: ext.slice(1).toUpperCase() };
      try {
        const zip = new AdmZip(srcPath);
        const entries = zip.getEntries();
        docInfo.partsCount = entries.length;
        if (ext === '.pptx') {
          docInfo.slideCount = entries.filter((e) => /^ppt\/slides\/slide\d+\.xml$/i.test(e.entryName)).length;
        } else if (ext === '.xlsx') {
          docInfo.sheetCount = entries.filter((e) => /^xl\/worksheets\/sheet\d+\.xml$/i.test(e.entryName)).length;
        }
      } catch {
        // non-zip or encrypted office file
      }
      return { fileKind: 'document', docInfo };
    }

    return { fileKind: 'document', docInfo: { format: ext.slice(1).toUpperCase() } };
  }

  if (CODE_EXTS.has(ext)) {
    const buf = fs.readFileSync(srcPath);
    let lines = 1;
    for (let i = 0; i < buf.length; i++) {
      if (buf[i] === 0x0a) lines += 1;
    }
    return { fileKind: 'code', textInfo: { ext, lineCount: lines } };
  }

  return { fileKind: 'binary' };
}

function cleanupUploadedFiles(req) {
  const all = [];
  if (req.file) all.push(req.file);
  if (Array.isArray(req.files)) all.push(...req.files);
  else if (req.files && typeof req.files === 'object') {
    for (const arr of Object.values(req.files)) {
      if (Array.isArray(arr)) all.push(...arr);
    }
  }
  for (const f of all) {
    if (f && f.path) fs.rmSync(f.path, { force: true });
  }
}

// ---------------------------------------------------------------------------
// Express App & Routes
// ---------------------------------------------------------------------------

const app = express();
const upload = multer({
  dest: STAGE_DIR,
  limits: { fileSize: MAX_FILE_SIZE + 4 * 1024 * 1024, files: 5000 },
});

app.get('/', (_req, res) => {
  res.setHeader('Cache-Control', 'no-store');
  const candidates = [
    path.join(__dirname, 'index.html'),
    path.join(process.cwd(), 'index.html'),
  ];
  for (const filePath of candidates) {
    if (fs.existsSync(filePath)) {
      return res.type('html').send(fs.readFileSync(filePath, 'utf8'));
    }
  }
  return res.status(404).send('index.html not found');
});

app.get('/api/health', (_req, res) => {
  res.json({
    status: 'ok',
    executableFound: Boolean(EXECUTABLE),
    codecAvailable: true,
    engine: EXECUTABLE ? 'c99' : 'js-huffman',
    vercel: IS_VERCEL,
    platform: process.platform,
    runtime: `Node.js ${process.version}`,
    maxUploadMB: Number((MAX_FILE_SIZE / (1024 * 1024)).toFixed(1)),
  });
});

app.post('/api/analyze', upload.single('file'), async (req, res) => {
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'huf_'));
  try {
    if (!req.file) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: 'No file uploaded.' });
    }
    if (req.file.size === 0) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: 'File is empty (0 bytes).' });
    }
    if (req.file.size > MAX_FILE_SIZE) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: `File exceeds ${MAX_FILE_SIZE / (1024 * 1024)} MB limit.` });
    }

    const srcPath = path.join(tmpDir, `input${safeSuffix(req.file.originalname)}`);
    fs.copyFileSync(req.file.path, srcPath);

    let analysis;
    if (EXECUTABLE) {
      const { stdout } = await runHuffman(['', '1', srcPath, '']);
      const err = firstError(stdout);
      if (err) {
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.status(500).json({ error: err });
      }
      analysis = parseFileAnalysis(stdout);
    } else {
      analysis = huffmanCodec.analyzeBuffer(fs.readFileSync(srcPath));
    }

    analysis.originalFilename = req.file.originalname;
    analysis.originalSize = req.file.size;
    fs.rmSync(tmpDir, { recursive: true, force: true });
    return res.json(analysis);
  } catch (err) {
    fs.rmSync(tmpDir, { recursive: true, force: true });
    return res.status(500).json({ error: err.message || 'Unexpected server error.' });
  } finally {
    cleanupUploadedFiles(req);
  }
});

app.post(
  '/api/compress',
  upload.fields([{ name: 'file', maxCount: 1 }, { name: 'files', maxCount: 5000 }]),
  async (req, res) => {
    const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'huf_'));
    try {
      const folderFiles = (req.files && req.files.files) || [];
      const singleFile = (req.files && req.files.file && req.files.file[0]) || null;
      const isFolder = folderFiles.length > 0;

      let srcPath;
      let displayName;
      let downloadName;
      let rawInputBytes;
      let folderManifest = null;

      if (isFolder) {
        const folderName = safeFilename(req.body.folderName, 'folder');
        const rawPaths = req.body.paths;
        const relPaths = Array.isArray(rawPaths) ? rawPaths : (rawPaths ? [rawPaths] : []);
        let emptyDirs = [];
        try {
          const parsedDirs = JSON.parse(req.body.emptyDirs || '[]');
          if (Array.isArray(parsedDirs)) emptyDirs = parsedDirs;
        } catch {
          emptyDirs = [];
        }

        srcPath = path.join(tmpDir, `${folderName}.hufdir`);
        try {
          folderManifest = packFolderStream(folderFiles, relPaths, emptyDirs, srcPath, folderName);
        } catch (err) {
          fs.rmSync(tmpDir, { recursive: true, force: true });
          return res.status(400).json({ error: err.message });
        }
        displayName = folderName;
        downloadName = `${folderName}.huf`;
        rawInputBytes = folderManifest.rawBytes;
      } else if (singleFile) {
        if (singleFile.size === 0) {
          fs.rmSync(tmpDir, { recursive: true, force: true });
          return res.status(400).json({
            error: 'Cannot compress a 0-byte file — Huffman coding requires at least 1 byte.',
          });
        }
        if (singleFile.size > MAX_FILE_SIZE) {
          fs.rmSync(tmpDir, { recursive: true, force: true });
          return res.status(400).json({ error: `File exceeds ${MAX_FILE_SIZE / (1024 * 1024)} MB limit.` });
        }

        const safeBase = safeFilename(singleFile.originalname, 'input');
        srcPath = path.join(tmpDir, `input${safeSuffix(safeBase)}`);
        fs.copyFileSync(singleFile.path, srcPath);
        displayName = safeBase;
        downloadName = `${safeBase}.huf`;
        rawInputBytes = singleFile.size;
      } else {
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.status(400).json({ error: 'No file or folder uploaded.' });
      }

      const dstPath = path.join(tmpDir, 'output.huf');
      let stats;
      let codes;
      let uniqueChars;
      let avgLen;
      let shannonEntropy;
      let outBuf = null;

      if (EXECUTABLE) {
        const { stdout, stderr } = await runHuffman(['', '2', srcPath, dstPath, '', '5', '']);
        const err = firstError(stdout) || firstError(stderr);
        if (err) {
          fs.rmSync(tmpDir, { recursive: true, force: true });
          return res.status(500).json({ error: err });
        }
        if (!fs.existsSync(dstPath)) {
          fs.rmSync(tmpDir, { recursive: true, force: true });
          return res.status(500).json({ error: 'Compression finished but no output file was produced.' });
        }
        stats = parseCompressionStats(stdout);
        ({ codes, uniqueChars, avgLen, shannonEntropy } = parseHuffmanCodes(stdout));
      } else {
        const encoded = huffmanCodec.compressBuffer(fs.readFileSync(srcPath), displayName);
        outBuf = encoded.buffer;
        stats = encoded.stats;
        codes = encoded.stats.codes;
        uniqueChars = encoded.stats.uniqueChars;
        avgLen = encoded.stats.avgLen;
        shannonEntropy = encoded.stats.shannonEntropy;
        delete encoded.stats.codes;
        delete encoded.stats.uniqueChars;
        delete encoded.stats.avgLen;
        if (!IS_VERCEL) fs.writeFileSync(dstPath, outBuf);
      }

      const containerBytes = stats.originalBytes || fs.statSync(srcPath).size;
      const payloadBytes = stats.compressedBytes;
      const totalHufBytes = stats.totalFileBytes || (outBuf ? outBuf.length : fs.statSync(dstPath).size);
      const overheadBytes = Math.max(0, totalHufBytes - payloadBytes);
      const netSaving = rawInputBytes > 0 ? (1 - totalHufBytes / rawInputBytes) * 100 : 0;

      const fileMeta = isFolder ? { fileKind: 'folder' } : inspectFileMetadata(srcPath, displayName);

      Object.assign(stats, {
        originalBytes: containerBytes,
        rawInputBytes,
        totalFileBytes: totalHufBytes,
        overheadBytes,
        netArchiveSaving: Number(netSaving.toFixed(2)),
        uniqueCharacters: uniqueChars,
        averageCodeLength: Number(avgLen.toFixed(4)),
        shannonEntropy,
        huffmanCodes: codes,
        originalFilename: displayName,
        isFolder,
        folderManifest,
        engine: EXECUTABLE ? 'c99' : 'js-huffman',
        ...fileMeta,
      });

      const stateless = IS_VERCEL || req.query.stateless === '1';
      if (stateless) {
        if (!outBuf) outBuf = fs.readFileSync(dstPath);
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.json({
          jobId: null,
          downloadUrl: null,
          downloadDataBase64: outBuf.toString('base64'),
          downloadMimetype: 'application/octet-stream',
          downloadFilename: downloadName,
          stats,
        });
      }

      const jobId = registerJob(tmpDir, dstPath, downloadName);
      return res.json({
        jobId,
        downloadUrl: `/api/download/${jobId}`,
        downloadFilename: downloadName,
        stats,
      });
    } catch (err) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(500).json({ error: err.message || 'Unexpected server error.' });
    } finally {
      cleanupUploadedFiles(req);
    }
  }
);

app.post('/api/decompress', upload.single('file'), async (req, res) => {
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'huf_'));
  try {
    if (!req.file) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: 'No file uploaded.' });
    }
    if (req.file.size === 0) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: 'Uploaded .huf file is empty.' });
    }
    if (req.file.size > MAX_FILE_SIZE + 2 * 1024 * 1024) {
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.status(400).json({ error: `File exceeds ${MAX_FILE_SIZE / (1024 * 1024)} MB limit.` });
    }

    const srcPath = path.join(tmpDir, 'input.huf');
    fs.copyFileSync(req.file.path, srcPath);

    let baseName = safeFilename(req.file.originalname, 'restored_file');
    if (baseName.toLowerCase().endsWith('.huf')) {
      baseName = baseName.slice(0, -4) || 'restored_file';
    }

    const dstPath = path.join(tmpDir, 'restored.output');
    let result;

    if (EXECUTABLE) {
      const { stdout, stderr } = await runHuffman(['', '3', srcPath, dstPath, '']);
      const err = firstError(stdout) || firstError(stderr);
      if (err) {
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.status(400).json({ error: err });
      }
      if (!fs.existsSync(dstPath)) {
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.status(400).json({
          error: 'Decompression finished without output. Ensure this is a valid .huf archive.',
        });
      }
      result = parseDecompressionResult(stdout);
      if (!result.restoredSizeBytes) {
        result.restoredSizeBytes = fs.statSync(dstPath).size;
      }
    } else {
      try {
        const decoded = huffmanCodec.decompressBuffer(fs.readFileSync(srcPath));
        fs.writeFileSync(dstPath, decoded.buffer);
        result = { restoredSizeBytes: decoded.restoredSizeBytes };
      } catch (decErr) {
        fs.rmSync(tmpDir, { recursive: true, force: true });
        return res.status(400).json({ error: decErr.message || 'Invalid .huf archive.' });
      }
    }

    const zipPath = path.join(tmpDir, `${baseName}.zip`);
    const folderInfo = tryUnpackFolderToZip(dstPath, zipPath, baseName);

    let downloadPath;
    let downloadName;
    let mimetype;

    if (folderInfo) {
      downloadPath = zipPath;
      downloadName = `${folderInfo.folderName}_restored.zip`;
      mimetype = 'application/zip';
      Object.assign(result, {
        isFolder: true,
        restoredFilename: downloadName,
        folderName: folderInfo.folderName,
        fileCount: folderInfo.fileCount,
        files: folderInfo.files,
        rawBytes: folderInfo.files.reduce((sum, f) => sum + f.size, 0),
      });
    } else {
      downloadPath = dstPath;
      downloadName = baseName;
      mimetype = 'application/octet-stream';
      Object.assign(result, {
        isFolder: false,
        restoredFilename: downloadName,
      });
    }

    const stateless = IS_VERCEL || req.query.stateless === '1';
    if (stateless) {
      const outBuf = fs.readFileSync(downloadPath);
      fs.rmSync(tmpDir, { recursive: true, force: true });
      return res.json({
        jobId: null,
        downloadUrl: null,
        downloadDataBase64: outBuf.toString('base64'),
        downloadMimetype: mimetype,
        downloadFilename: downloadName,
        result,
      });
    }

    const jobId = registerJob(tmpDir, downloadPath, downloadName, mimetype);
    return res.json({
      jobId,
      downloadUrl: `/api/download/${jobId}`,
      downloadFilename: downloadName,
      result,
    });
  } catch (err) {
    fs.rmSync(tmpDir, { recursive: true, force: true });
    return res.status(500).json({ error: err.message || 'Unexpected server error.' });
  } finally {
    cleanupUploadedFiles(req);
  }
});

app.get('/api/download/:jobId', (req, res) => {
  const { jobId } = req.params;
  if (!/^[a-f0-9]{16}$/.test(jobId || '')) {
    return res.status(400).json({ error: 'Invalid download token.' });
  }

  pruneJobs();
  const meta = JOBS.get(jobId);
  if (!meta || !fs.existsSync(meta.filePath)) {
    return res.status(404).json({ error: 'Download expired or not found. Please re-run the operation.' });
  }

  res.type(meta.mimetype);
  return res.download(meta.filePath, meta.filename);
});

// Express error handler (including multer file-size errors)
app.use((err, req, res, _next) => {
  cleanupUploadedFiles(req);
  if (err && err.code === 'LIMIT_FILE_SIZE') {
    return res.status(413).json({ error: 'Upload exceeds server size limit.' });
  }
  return res.status(500).json({ error: err?.message || 'Internal server error.' });
});

if (!IS_VERCEL && require.main === module) {
  if (!EXECUTABLE) {
    console.warn(
      '\n[WARNING] huffman_project executable was not found next to server.js.\n' +
      '          Build it first (see README.md).\n'
    );
  }
  app.listen(PORT, () => {
    console.log(`Huffman Studio server listening on http://127.0.0.1:${PORT}`);
  });
}

module.exports = app;
module.exports.app = app;
module.exports.STAGE_DIR = STAGE_DIR;
