const assert = require('assert');
const http = require('http');
const AdmZip = require('adm-zip');
const serverExport = require('./server');
const { app } = serverExport;
const huffmanCodec = require('./huffman-codec');

function buildMinimalPdf() {
  return Buffer.from(
    '%PDF-1.4\n' +
    '1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n' +
    '2 0 obj << /Type /Pages /Kids [3 0 R] /Count 1 >> endobj\n' +
    '3 0 obj << /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] >> endobj\n' +
    '%%EOF\n'.repeat(12),
    'ascii'
  );
}

function buildMinimalBmp() {
  const w = 16, h = 16, row = w * 3;
  const buf = Buffer.alloc(54 + row * h);
  buf.write('BM', 0, 'ascii');
  buf.writeUInt32LE(buf.length, 2);
  buf.writeUInt32LE(54, 10);
  buf.writeUInt32LE(40, 14);
  buf.writeInt32LE(w, 18);
  buf.writeInt32LE(h, 22);
  buf.writeUInt16LE(1, 26);
  buf.writeUInt16LE(24, 28);
  buf.writeUInt32LE(row * h, 34);
  return buf;
}

function buildMinimalOfficeZip(kind) {
  const z = new AdmZip();
  z.addFile('[Content_Types].xml', Buffer.from('<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"></Types>'));
  if (kind === 'docx') {
    z.addFile('word/document.xml', Buffer.from('<w:document><w:body><w:p><w:r><w:t>Hello Huffman DOCX</w:t></w:r></w:p></w:body></w:document>'.repeat(8)));
  } else {
    z.addFile('ppt/slides/slide1.xml', Buffer.from('<p:sld><p:cSld><p:spTree/></p:cSld></p:sld>'.repeat(8)));
    z.addFile('ppt/slides/slide2.xml', Buffer.from('<p:sld><p:cSld><p:spTree/></p:cSld></p:sld>'.repeat(8)));
  }
  return z.toBuffer();
}

async function runTests() {
  const server = http.createServer(app);
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const port = server.address().port;
  const base = `http://127.0.0.1:${port}`;

  try {
    // 1. Health check
    const health = await fetch(`${base}/api/health`).then((r) => r.json());
    assert.strictEqual(health.executableFound, true, 'C executable should be found');
    console.log('1. Health OK:', health);

    // 2. Single files: .py, .c, .cpp, .js, .pdf, .docx, .pptx, .bmp
    const fixtures = [
      { name: 'script.py', data: Buffer.from('def huf(x):\n    return x | 1\n'.repeat(25)), kind: 'code' },
      { name: 'core.c', data: Buffer.from('#include <stdio.h>\nint main(){return 0;}\n'.repeat(25)), kind: 'code' },
      { name: 'main.cpp', data: Buffer.from('#include <vector>\nint main(){return 0;}\n'.repeat(25)), kind: 'code' },
      { name: 'app.js', data: Buffer.from('export const run = (a) => a.map(x => x * 2);\n'.repeat(25)), kind: 'code' },
      { name: 'tile.bmp', data: buildMinimalBmp(), kind: 'image' },
      { name: 'report.pdf', data: buildMinimalPdf(), kind: 'document' },
      { name: 'notes.docx', data: buildMinimalOfficeZip('docx'), kind: 'document' },
      { name: 'deck.pptx', data: buildMinimalOfficeZip('pptx'), kind: 'document' },
    ];

    for (const fx of fixtures) {
      const fd = new FormData();
      fd.append('file', new Blob([fx.data]), fx.name);
      const compRes = await fetch(`${base}/api/compress`, { method: 'POST', body: fd });
      assert.strictEqual(compRes.status, 200, `Compress failed for ${fx.name}`);
      const compJson = await compRes.json();
      assert.strictEqual(compJson.stats.fileKind, fx.kind, `Expected kind ${fx.kind} for ${fx.name}`);
      if (fx.name === 'deck.pptx') assert.strictEqual(compJson.stats.docInfo.slideCount, 2);
      if (fx.name === 'report.pdf') assert.strictEqual(compJson.stats.docInfo.pageCount, 1);
      if (fx.name === 'tile.bmp') assert.strictEqual(compJson.stats.imageInfo.width, 16);

      const hufBuf = Buffer.from(await (await fetch(`${base}${compJson.downloadUrl}`)).arrayBuffer());
      const fdDec = new FormData();
      fdDec.append('file', new Blob([hufBuf]), `${fx.name}.huf`);
      const decRes = await fetch(`${base}/api/decompress`, { method: 'POST', body: fdDec });
      assert.strictEqual(decRes.status, 200, `Decompress failed for ${fx.name}`);
      const decJson = await decRes.json();
      assert.strictEqual(decJson.result.isFolder, false);
      const restored = Buffer.from(await (await fetch(`${base}${decJson.downloadUrl}`)).arrayBuffer());
      assert.strictEqual(Buffer.compare(restored, fx.data), 0, `Bit-exact mismatch on ${fx.name}`);
      console.log(`   PASS ${fx.name}: ${fx.data.length} B -> ${hufBuf.length} B (.huf), kind=${fx.kind}`);
    }

    // 3. Mixed folder (code + document + image + empty dir)
    const folderFd = new FormData();
    folderFd.append('folderName', 'project_pack');
    folderFd.append('emptyDirs', JSON.stringify(['project_pack/empty_dir']));
    folderFd.append('files', new Blob([fixtures[0].data]), 'script.py');
    folderFd.append('paths', 'project_pack/src/script.py');
    folderFd.append('files', new Blob([fixtures[5].data]), 'report.pdf');
    folderFd.append('paths', 'project_pack/docs/report.pdf');
    folderFd.append('files', new Blob([fixtures[4].data]), 'tile.bmp');
    folderFd.append('paths', 'project_pack/assets/tile.bmp');

    const fComp = await fetch(`${base}/api/compress`, { method: 'POST', body: folderFd });
    assert.strictEqual(fComp.status, 200);
    const fJson = await fComp.json();
    assert.strictEqual(fJson.stats.isFolder, true);
    assert.strictEqual(fJson.stats.folderManifest.fileCount, 3);
    const fHuf = Buffer.from(await (await fetch(`${base}${fJson.downloadUrl}`)).arrayBuffer());

    const fDecFd = new FormData();
    fDecFd.append('file', new Blob([fHuf]), 'project_pack.huf');
    const fDec = await fetch(`${base}/api/decompress`, { method: 'POST', body: fDecFd });
    assert.strictEqual(fDec.status, 200);
    const fDecJson = await fDec.json();
    assert.strictEqual(fDecJson.result.isFolder, true);
    const zipBuf = Buffer.from(await (await fetch(`${base}${fDecJson.downloadUrl}`)).arrayBuffer());

    const zip = new AdmZip(zipBuf);
    assert.strictEqual(Buffer.compare(zip.readFile('project_pack/src/script.py'), fixtures[0].data), 0);
    assert.strictEqual(Buffer.compare(zip.readFile('project_pack/docs/report.pdf'), fixtures[5].data), 0);
    assert.strictEqual(Buffer.compare(zip.readFile('project_pack/assets/tile.bmp'), fixtures[4].data), 0);
    assert.ok(zip.getEntry('project_pack/empty_dir/'), 'Empty directory preserved');
    console.log('3. Mixed folder roundtrip OK:', fJson.stats.folderManifest.fileCount, 'files');

    // 4. Empty 0-byte rejection
    const emptyFd = new FormData();
    emptyFd.append('file', new Blob([Buffer.alloc(0)]), 'empty.txt');
    const emptyRes = await fetch(`${base}/api/compress`, { method: 'POST', body: emptyFd });
    assert.strictEqual(emptyRes.status, 400);
    console.log('4. Empty file rejection OK');

    // 5. Vercel zero-config Express export, pure-JS codec & stateless Base64 roundtrip
    assert.strictEqual(typeof serverExport, 'function', 'server.js default export must be callable Express app for Vercel');
    assert.strictEqual(serverExport, app);
    const rawSample = Buffer.from('Vercel Serverless Huffman Parity Check 0123456789\n'.repeat(15));
    const jsEncoded = huffmanCodec.compressBuffer(rawSample, 'parity.txt');
    const jsDecoded = huffmanCodec.decompressBuffer(jsEncoded.buffer);
    assert.strictEqual(Buffer.compare(jsDecoded.buffer, rawSample), 0, 'JS codec roundtrip mismatch');

    // Cross-compatibility: C99 endpoint decompresses JS-encoded .huf
    const crossFd = new FormData();
    crossFd.append('file', new Blob([jsEncoded.buffer]), 'parity.txt.huf');
    const crossDecRes = await fetch(`${base}/api/decompress?stateless=1`, { method: 'POST', body: crossFd });
    assert.strictEqual(crossDecRes.status, 200);
    const crossDecJson = await crossDecRes.json();
    assert.ok(crossDecJson.downloadDataBase64, 'Stateless mode must return downloadDataBase64');
    assert.strictEqual(Buffer.compare(Buffer.from(crossDecJson.downloadDataBase64, 'base64'), rawSample), 0);

    // Stateless compress check (?stateless=1 matches Vercel behavior)
    const slFd = new FormData();
    slFd.append('file', new Blob([rawSample]), 'parity.txt');
    const slCompRes = await fetch(`${base}/api/compress?stateless=1`, { method: 'POST', body: slFd });
    assert.strictEqual(slCompRes.status, 200);
    const slCompJson = await slCompRes.json();
    assert.ok(slCompJson.downloadDataBase64, 'Stateless compress must return downloadDataBase64');
    const backFromStateless = huffmanCodec.decompressBuffer(Buffer.from(slCompJson.downloadDataBase64, 'base64'));
    assert.strictEqual(Buffer.compare(backFromStateless.buffer, rawSample), 0);

    // Single-symbol edge case in JS codec
    const monoRaw = Buffer.from('aaaaaaaaaaaa');
    const monoEnc = huffmanCodec.compressBuffer(monoRaw, 'mono.txt');
    assert.strictEqual(Buffer.compare(huffmanCodec.decompressBuffer(monoEnc.buffer).buffer, monoRaw), 0);
    console.log('5. Vercel serverless, stateless Base64 & JS codec cross-compat OK');
  } finally {
    server.close();
  }
}

runTests().catch((err) => {
  console.error(err);
  process.exit(1);
});
