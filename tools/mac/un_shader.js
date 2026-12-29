// un_shader.js <origen.comp> <carpeta con ng_switches.glsl> <salida.ngs> [-DNOMBRE=VALOR ...] - un shader suelto, con los mismos compiladores y
// opciones que build_shaders.js. SPDX-License-Identifier: GPL-3.0-or-later
"use strict";
const fs = require("fs"), path = require("path");
const ROOT = path.resolve(__dirname, "../.."), WASM_DIR = path.join(ROOT, "docs/builder/compilers");
const [origen, gen, salida, ...defines] = process.argv.slice(2);
if (!salida) { console.error("uso: un_shader.js <origen.comp> <gen> <salida.ngs> [-D...]"); process.exit(2); }

async function pasa(nombre, archivos, args, out) {
  const module = await WebAssembly.compile(fs.readFileSync(path.join(WASM_DIR, `${nombre}.wasm`)));
  let log = "";
  const m = await require(path.join(WASM_DIR, `${nombre}.js`))({
    print: s => { log += s + "\n"; }, printErr: s => { log += s + "\n"; },
    instantiateWasm(imports, hecho) { WebAssembly.instantiate(module, imports).then(i => hecho(i, module)); return {}; },
  });
  for (const [n, b] of Object.entries(archivos)) { m.FS.mkdirTree(path.posix.dirname(n)); m.FS.writeFile(n, b); }
  let rc;
  try { rc = m.callMain(args); } catch (e) { rc = e && typeof e.status === "number" ? e.status : -1; }
  if (rc !== 0) throw new Error(`${nombre}: ${rc}\n${log}`);
  return Buffer.from(m.FS.readFile(out));
}

async function main() {
  const comun = path.join(ROOT, "shaders/common"), archivos = { "/src/s.comp": fs.readFileSync(origen) };
  for (const n of fs.readdirSync(comun)) if (n.endsWith(".glsl")) archivos[`/src/common/${n}`] = fs.readFileSync(path.join(comun, n));
  const junto = path.dirname(origen); // lo que el origen incluye de su propia carpeta
  for (const n of fs.readdirSync(junto)) if (n.endsWith(".glsl")) archivos[`/src/${n}`] = fs.readFileSync(path.join(junto, n));
  archivos["/gen/ng_switches.glsl"] = fs.readFileSync(path.join(gen, "ng_switches.glsl"));
  const crudo = await pasa("glslang", archivos, ["-V", "--target-env", "vulkan1.1", "-I/gen", "-I/src/common", ...defines, "-o", "/raw.spv", "/src/s.comp"], "/raw.spv");
  const spv = await pasa("spirv-opt", { "/raw.spv": crudo }, ["-Os", "--strip-debug", "--target-env=vulkan1.1", "/raw.spv", "-o", "/s.spv"], "/s.spv");
  const ngs = await pasa("ngsc", { "/s.spv": spv }, ["/s.spv", "/s.ngs"], "/s.ngs");
  if (ngs.readUInt32LE(0) !== 0x3153474e) throw new Error("no es un archivo NGS1");
  fs.writeFileSync(salida.replace(/\.ngs$/, ".spv"), spv);
  fs.writeFileSync(salida, ngs);
  console.log(`${path.basename(salida)}: ${spv.length} B SPIR-V, ${ngs.readUInt32LE(8)} B de GPU, wave${ngs.readUInt32LE(12)}`);
}
main().catch(e => { console.error("FALLA", e.message); process.exit(1); });
