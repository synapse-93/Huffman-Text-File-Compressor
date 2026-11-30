/**
 * huffman-codec.js — Pure Node.js Huffman codec compatible with the C99 engine's
 * `.huf` binary format (`MAGIC_NUMBER = 0xABCD1234`).
 *
 * Used automatically when the native compiled `huffman_project` binary is not
 * available (e.g., on Vercel Serverless Functions) while preserving identical
 * Min-Heap tie-breaking, symbol labels, MSB-first bit-packing, and Shannon metrics.
 */

const MAGIC_NUMBER = 0xabcd1234;
const MAX_CHARS = 256;
const HEADER32_BYTES = 272; // 4 * uint32 + char[256]
const FREQ32_BYTES = MAX_CHARS * 4;
const OFFSET32_DATA = HEADER32_BYTES + FREQ32_BYTES; // 1296 bytes

const HEADER64_BYTES = 288; // 4 * uint64 + char[256] (LP64 Linux C binary)
const FREQ64_BYTES = MAX_CHARS * 8;
const OFFSET64_DATA = HEADER64_BYTES + FREQ64_BYTES; // 2336 bytes

function formatCharLabel(byteVal) {
  if (byteVal === 32) return 'SPC';
  if (byteVal === 10) return '\\n';
  if (byteVal === 9) return '\\t';
  if (byteVal >= 32 && byteVal < 127) return `'${String.fromCharCode(byteVal)}'`;
  return `0x${byteVal.toString(16).toUpperCase()}`;
}

class MinHeap {
  constructor() {
    this.nodes = [];
  }

  insert(node) {
    this.nodes.push(node);
    let idx = this.nodes.length - 1;
    while (idx > 0) {
      const parent = (idx - 1) >> 1;
      if (this.nodes[parent].frequency > this.nodes[idx].frequency) {
        const tmp = this.nodes[parent];
        this.nodes[parent] = this.nodes[idx];
        this.nodes[idx] = tmp;
        idx = parent;
      } else {
        break;
      }
    }
  }

  extractMin() {
    if (this.nodes.length === 0) return null;
    const minNode = this.nodes[0];
    const last = this.nodes.pop();
    if (this.nodes.length > 0) {
      this.nodes[0] = last;
      this.heapifyDown(0);
    }
    return minNode;
  }

  heapifyDown(index) {
    const n = this.nodes.length;
    let cur = index;
    while (true) {
      let smallest = cur;
      const left = 2 * cur + 1;
      const right = 2 * cur + 2;
      if (left < n && this.nodes[left].frequency < this.nodes[smallest].frequency) {
        smallest = left;
      }
      if (right < n && this.nodes[right].frequency < this.nodes[smallest].frequency) {
        smallest = right;
      }
      if (smallest === cur) break;
      const tmp = this.nodes[smallest];
      this.nodes[smallest] = this.nodes[cur];
      this.nodes[cur] = tmp;
      cur = smallest;
    }
  }
}

function buildTreeFromFreq(freq) {
  const heap = new MinHeap();
  let uniqueChars = 0;

  for (let i = 0; i < MAX_CHARS; i++) {
    if (freq[i] > 0) {
      heap.insert({ character: i, frequency: freq[i], left: null, right: null });
      uniqueChars += 1;
    }
  }

  if (uniqueChars === 0) {
    return { root: null, uniqueChars: 0 };
  }

  if (uniqueChars === 1) {
    const only = heap.extractMin();
    return {
      root: { character: 0, frequency: only.frequency, left: only, right: null },
      uniqueChars: 1,
    };
  }

  while (heap.nodes.length > 1) {
    const left = heap.extractMin();
    const right = heap.extractMin();
    heap.insert({
      character: 0,
      frequency: left.frequency + right.frequency,
      left,
      right,
    });
  }

  return { root: heap.extractMin(), uniqueChars };
}

function generateCodeEntries(root) {
  const entries = [];
  function dfs(node, prefix) {
    if (!node) return;
    if (!node.left && !node.right) {
      entries.push({ character: node.character, code: prefix });
      return;
    }
    if (node.left) dfs(node.left, `${prefix}0`);
    if (node.right) dfs(node.right, `${prefix}1`);
  }
  dfs(root, '');
  return entries;
}

function analyzeBuffer(buf) {
  if (!buf || buf.length === 0) {
    throw new Error('Source file is empty.');
  }

  const freq = new Uint32Array(MAX_CHARS);
  for (let i = 0; i < buf.length; i++) freq[buf[i]] += 1;

  const total = buf.length;
  const frequencyTable = {};
  let uniqueCharacters = 0;
  let entropy = 0;

  for (let i = 0; i < MAX_CHARS; i++) {
    const count = freq[i];
    if (count > 0) {
      uniqueCharacters += 1;
      const p = count / total;
      entropy -= p * Math.log2(p);
      frequencyTable[formatCharLabel(i)] = count;
    }
  }

  const estimatedCompressionGain = total > 0
    ? Number(Math.max(0, (1 - entropy / 8) * 100).toFixed(2))
    : 0;

  return {
    fileSizeBytes: total,
    totalCharacters: total,
    uniqueCharacters,
    estimatedCompressionGain,
    frequencyTable,
  };
}

function compressBuffer(buf, originalName = 'input') {
  if (!buf || buf.length === 0) {
    throw new Error('Source file is empty.');
  }

  const freq = new Uint32Array(MAX_CHARS);
  for (let i = 0; i < buf.length; i++) freq[buf[i]] += 1;

  const { root, uniqueChars } = buildTreeFromFreq(freq);
  if (!root) throw new Error('Failed to build Huffman structure.');

  const rawEntries = generateCodeEntries(root);
  const codeLut = new Array(MAX_CHARS);
  const bitArrays = new Array(MAX_CHARS);
  const codes = {};
  let totalBits = 0;
  let shannonEntropy = 0;

  for (const item of rawEntries) {
    const ch = item.character;
    const count = freq[ch];
    const p = count / buf.length;
    totalBits += count * item.code.length;
    if (p > 0) shannonEntropy -= p * Math.log2(p);

    codeLut[ch] = item.code;
    bitArrays[ch] = Array.from(item.code, (b) => (b === '1' ? 1 : 0));

    codes[formatCharLabel(ch)] = {
      ascii: ch,
      hex: `0x${ch.toString(16).toUpperCase().padStart(2, '0')}`,
      frequency: count,
      code: item.code,
      length: item.code.length,
      share: Number((p * 100).toFixed(4)),
    };
  }

  const compressedBytes = Math.ceil(totalBits / 8);
  const out = Buffer.alloc(OFFSET32_DATA + compressedBytes);

  out.writeUInt32LE(MAGIC_NUMBER >>> 0, 0);
  out.writeUInt32LE(buf.length >>> 0, 4);
  out.writeUInt32LE(totalBits >>> 0, 8);
  out.writeUInt32LE(uniqueChars >>> 0, 12);

  const nameSlice = Buffer.from(String(originalName || 'input'), 'utf8').subarray(0, 255);
  nameSlice.copy(out, 16);

  for (let i = 0; i < MAX_CHARS; i++) {
    out.writeUInt32LE(freq[i] >>> 0, HEADER32_BYTES + i * 4);
  }

  let writeIdx = OFFSET32_DATA;
  let bitBuf = 0;
  let bitCount = 0;

  for (let i = 0; i < buf.length; i++) {
    const bits = bitArrays[buf[i]];
    for (let j = 0; j < bits.length; j++) {
      bitBuf = ((bitBuf << 1) | bits[j]) & 0xff;
      bitCount += 1;
      if (bitCount === 8) {
        out[writeIdx++] = bitBuf;
        bitBuf = 0;
        bitCount = 0;
      }
    }
  }
  if (bitCount > 0) {
    out[writeIdx] = (bitBuf << (8 - bitCount)) & 0xff;
  }

  const totalFileBytes = out.length;
  const compressionRatio = compressedBytes > 0 ? buf.length / compressedBytes : 0;
  const spaceSaving = buf.length > 0 ? (1 - compressedBytes / buf.length) * 100 : 0;
  const avgLen = buf.length > 0 ? totalBits / buf.length : 0;

  return {
    buffer: out,
    stats: {
      originalBytes: buf.length,
      payloadBits: totalBits,
      compressedBytes,
      totalFileBytes,
      compressionRatio: Number(compressionRatio.toFixed(4)),
      spaceSaving: Number(spaceSaving.toFixed(2)),
      codes,
      uniqueChars,
      avgLen,
      shannonEntropy: Number(shannonEntropy.toFixed(4)),
    },
  };
}

function decompressBuffer(hufBuf) {
  if (!hufBuf || hufBuf.length < OFFSET32_DATA) {
    throw new Error('Failed to read file header.');
  }

  let originalSize = 0;
  let freqOffset = 0;
  let wordBytes = 4;
  let dataOffset = 0;
  let originalName = 'restored';

  const magic32 = hufBuf.readUInt32LE(0);
  if (magic32 === (MAGIC_NUMBER >>> 0)) {
    // Disambiguate 32-bit LLP64 header (word=4) vs 64-bit LP64 header (word=8, magic64 lower 32 bits match too!)
    const upper32 = hufBuf.readUInt32LE(4);
    const maybeMagic64 = hufBuf.length >= OFFSET64_DATA && hufBuf.readBigUInt64LE(0) === BigInt(MAGIC_NUMBER);
    if (maybeMagic64 && upper32 === 0 && hufBuf.readUInt32LE(12) === 0) {
      originalSize = Number(hufBuf.readBigUInt64LE(8));
      freqOffset = HEADER64_BYTES;
      wordBytes = 8;
      dataOffset = OFFSET64_DATA;
      originalName = hufBuf.subarray(32, 288).toString('utf8').replace(/\0.*$/, '') || 'restored';
    } else {
      originalSize = hufBuf.readUInt32LE(4);
      freqOffset = HEADER32_BYTES;
      wordBytes = 4;
      dataOffset = OFFSET32_DATA;
      originalName = hufBuf.subarray(16, 272).toString('utf8').replace(/\0.*$/, '') || 'restored';
    }
  } else {
    throw new Error('Invalid file format. Not a valid .huf file.');
  }

  if (originalSize <= 0) {
    throw new Error('Invalid .huf archive: empty or corrupt original size.');
  }

  const freq = new Uint32Array(MAX_CHARS);
  for (let i = 0; i < MAX_CHARS; i++) {
    freq[i] = wordBytes === 8
      ? Number(hufBuf.readBigUInt64LE(freqOffset + i * 8))
      : hufBuf.readUInt32LE(freqOffset + i * 4);
  }

  const { root, uniqueChars } = buildTreeFromFreq(freq);
  if (!root || uniqueChars === 0) {
    throw new Error('Failed to rebuild Huffman tree from archive frequency table.');
  }

  const out = Buffer.allocUnsafe(originalSize);
  let outPos = 0;
  let readPos = dataOffset;

  if (uniqueChars === 1) {
    const ch = root.left.character;
    out.fill(ch);
    return { buffer: out, originalName, restoredSizeBytes: originalSize };
  }

  let current = root;
  while (outPos < originalSize) {
    if (readPos >= hufBuf.length) {
      throw new Error('Unexpected end of compressed bitstream.');
    }
    const byteVal = hufBuf[readPos++];
    for (let bitIdx = 7; bitIdx >= 0 && outPos < originalSize; bitIdx--) {
      const bit = (byteVal >> bitIdx) & 1;
      current = bit === 0 ? current.left : current.right;
      if (!current) {
        throw new Error('Corrupt Huffman bitstream encountered while decoding.');
      }
      if (!current.left && !current.right) {
        out[outPos++] = current.character;
        current = root;
      }
    }
  }

  return { buffer: out, originalName, restoredSizeBytes: originalSize };
}

module.exports = {
  analyzeBuffer,
  compressBuffer,
  decompressBuffer,
};
