import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const wasm = readFileSync(join(root, "engine", "build", "calc.wasm"));
const outDir = join(root, "src", "generated");
mkdirSync(outDir, { recursive: true });
writeFileSync(
    join(outDir, "calc-wasm-base64.ts"),
    `export const CALC_WASM_BASE64 = "${wasm.toString("base64")}";\n`
);
console.log(`embedded calc.wasm (${wasm.byteLength} bytes)`);
