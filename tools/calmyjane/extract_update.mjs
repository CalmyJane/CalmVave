// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Run M-VAVE's own browser updater code (sdk/WebUpdate.js) in Node to unpack
// the firmware package embedded in the built workbench page, exactly as the
// page would, for Flash-Firmware.ps1.
//   node tools/calmyjane/extract_update.mjs [workbench.html] [outDir]
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';

const root = path.resolve(path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, '$1')), '../..');
const html = fs.readFileSync(process.argv[2] || path.join(root, 'build/official-web/FM1-Official-Open-Source.html'), 'utf8');
const out = path.resolve(process.argv[3] || path.join(root, 'build/calmyjane/update'));
const match = html.match(/const FM1_PACKAGE = (\{.*?\});\s*\n/s);
if (!match) throw new Error('No FM1_PACKAGE in the workbench page; build it with sdk/Build.ps1 -Package');
const meta = JSON.parse(match[1]);
const context = { console, crypto: globalThis.crypto, atob, URL, setTimeout, clearTimeout, TextEncoder, TextDecoder, Uint8Array, location: { href: 'http://localhost/' } };
context.globalThis = context;
vm.createContext(context);
vm.runInContext(fs.readFileSync(path.join(root, 'sdk/WebUpdate.js'), 'utf8'), context);
const pkg = await context.FM1Web.prepare(meta);
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'image.bin'), pkg.image);
const info = { product: pkg.product, loaderIdentity: pkg.loaderIdentity, family: pkg.family, build_id: pkg.build_id, kind: pkg.kind || 'open', image_bytes: pkg.image.length };
fs.writeFileSync(path.join(out, 'update.json'), JSON.stringify(info, null, 2));
console.log(JSON.stringify(info));
