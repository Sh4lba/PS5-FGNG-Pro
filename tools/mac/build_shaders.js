// build_shaders.js <build dir> [flavour ...] - tools/build_shaders.sh without glslang, SPIRV-Tools or a PSBC build:
// the same passes and options through the compilers FGNG ships as WebAssembly (docs/builder/compilers).
// SPDX-License-Identifier: GPL-3.0-or-later
"use strict";
const fs = require("fs"), path = require("path");
const ROOT = path.resolve(__dirname, "../.."), WASM_DIR = path.join(ROOT, "docs/builder/compilers");
const [buildArg, ...flavourArgs] = process.argv.slice(2);
if (!buildArg) { console.error("usage: build_shaders.js <build dir> [release|debug ...]"); process.exit(2); }
const BUILD = path.resolve(buildArg), FLAVOURS = flavourArgs.length ? flavourArgs : ["release", "debug"];
const PARALLEL = 3; // each instance holds its own WebAssembly memory

// one program's own main() on files in memory, a fresh instance for every run (as ngcompilers.js does)
async function program(script, wasm) {
  const factory = require(path.join(WASM_DIR, script));
  const module = await WebAssembly.compile(fs.readFileSync(path.join(WASM_DIR, wasm)));
  return async (files, args, out) => {
    let log = "";
    const m = await factory({
      print: s => { log += s + "\n"; }, printErr: s => { log += s + "\n"; },
      instantiateWasm(imports, done) { WebAssembly.instantiate(module, imports).then(i => done(i, module)); return {}; },
    });
    for (const [name, bytes] of Object.entries(files)) { m.FS.mkdirTree(path.posix.dirname(name)); m.FS.writeFile(name, bytes); }
    let rc;
    try { rc = m.callMain(args); } catch (e) { rc = e && typeof e.status === "number" ? e.status : -1; if (rc === -1) log += e; }
    if (rc !== 0) throw new Error(`${script} exit ${rc}\n${log.trim()}`);
    return Buffer.from(m.FS.readFile(out));
  };
}

function passesOf(list) {
  return fs.readFileSync(list, "utf8").split("\n").map(l => l.trim()).filter(l => l && !l.startsWith("#"))
    .map(l => { const [name, file, ...defs] = l.split(/\s+/); return { name, file, defs }; });
}

function filesIn(dir, at) {
  return Object.fromEntries(fs.readdirSync(dir).filter(n => /\.(comp|glsl)$/.test(n)).map(n => [`${at}/${n}`, fs.readFileSync(path.join(dir, n))]));
}

async function main() {
  const glslang = await program("glslang.js", "glslang.wasm");
  const spirvOpt = await program("spirv-opt.js", "spirv-opt.wasm");
  const ngsc = await program("ngsc.js", "ngsc.wasm");
  const jobs = [];
  for (const flavour of FLAVOURS) {
    const gen = filesIn(path.join(BUILD, flavour, "gen"), "/gen");
    if (!gen["/gen/ng_switches.glsl"]) throw new Error(`missing ${BUILD}/${flavour}/gen/ng_switches.glsl: run make gen`);
    for (const group of fs.readdirSync(path.join(ROOT, "shaders"))) {
      const dir = path.join(ROOT, "shaders", group), list = path.join(dir, "passes.txt");
      if (!fs.existsSync(list)) continue;
      const files = { ...gen, ...filesIn(path.join(ROOT, "shaders/common"), "/src/common"), ...filesIn(dir, `/src/${group}`) };
      for (const pass of passesOf(list)) jobs.push({ flavour, group, files, ...pass });
    }
  }
  const compile = async j => {
    const out = path.join(BUILD, j.flavour, "shaders", j.group);
    fs.mkdirSync(out, { recursive: true });
    const defs = [...(j.flavour === "debug" ? ["-DNG_DEBUG_BUILD=1"] : []), ...j.defs];
    const raw = await glslang(j.files, ["-V", "--target-env", "vulkan1.1", "-I/gen", "-I/src/common", ...defs, "-o", "/raw.spv", `/src/${j.group}/${j.file}`], "/raw.spv");
    const spv = await spirvOpt({ "/raw.spv": raw }, ["-Os", "--strip-debug", "--target-env=vulkan1.1", "/raw.spv", "-o", "/s.spv"], "/s.spv");
    const ngs = await ngsc({ "/s.spv": spv }, ["/s.spv", "/s.ngs"], "/s.ngs");
    if (ngs.readUInt32LE(0) !== 0x3153474e) throw new Error("not an NGS1 file");
    fs.writeFileSync(path.join(out, `${j.name}.spv`), spv);
    fs.writeFileSync(path.join(out, `${j.name}.ngs`), ngs);
    return `${j.flavour}/${j.group}/${j.name}: ${spv.length} B SPIR-V, ${ngs.readUInt32LE(8)} B GPU code, wave${ngs.readUInt32LE(12)}`;
  };
  const queue = [...jobs], failed = [];
  await Promise.all(Array.from({ length: PARALLEL }, async () => {
    for (let j = queue.shift(); j; j = queue.shift())
      try { console.log(await compile(j)); } catch (e) { failed.push(j); console.log(`FAILED ${j.flavour}/${j.group}/${j.name}: ${e.message.slice(0, 600)}`); }
  }));
  console.log(`shaders: ${jobs.length - failed.length} of ${jobs.length} passes to SPIR-V and PS5 GPU code`);
  if (failed.length) process.exit(1);
  for (const f of FLAVOURS) fs.writeFileSync(path.join(BUILD, f, "shaders/.ok"), "");
}
main().catch(e => { console.error("FAILED", e.message); process.exit(1); });
