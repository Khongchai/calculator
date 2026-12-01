#!/usr/bin/env node
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const FIXED_NOW_MS = 1796022300000;
const FIXED_UTC_OFFSET_MIN = 420;
const FIXED_RATES = [
    ["THB", 35.872],
    ["EUR", 0.92],
    ["GBP", 0.79],
    ["JPY", 151.3],
    ["BTC", 0.0000105],
    ["ETH", 0.00028],
    ["XAU", 0.000377],
    ["XAG", 0.0323],
];

const here = dirname(fileURLToPath(import.meta.url));
const wasmPath = join(here, "..", "build", "calc.wasm");
const casesPath = process.argv[2] ?? join(here, "cases.txt");

const bytes = readFileSync(wasmPath);
const module = await WebAssembly.compile(bytes);
const imports = WebAssembly.Module.imports(module);
if (imports.length > 0) {
    console.log("wasm imports:", imports.map((i) => `${i.module}.${i.name}`).join(", "));
}
const importObject = {};
for (const entry of imports) {
    importObject[entry.module] ??= {};
    importObject[entry.module][entry.name] = () => 0;
}
const instance = await WebAssembly.instantiate(module, importObject);
const api = instance.exports;
api._initialize?.();

const encoder = new TextEncoder();
const decoder = new TextDecoder();

function withString(text, use) {
    const encoded = encoder.encode(text);
    const pointer = api.calc_alloc(encoded.length + 1);
    const memory = new Uint8Array(api.memory.buffer, pointer, encoded.length + 1);
    memory.set(encoded);
    memory[encoded.length] = 0;
    try {
        return use(pointer, encoded.length);
    } finally {
        api.calc_free(pointer);
    }
}

function readString(pointer) {
    if (!pointer) return null;
    const memory = new Uint8Array(api.memory.buffer);
    let end = pointer;
    while (memory[end] !== 0) end++;
    return decoder.decode(memory.subarray(pointer, end));
}

function setDateFormat(order, separator, eraOffset, hour12) {
    withString(order, (pointer) => api.calc_set_date_format(pointer, separator.charCodeAt(0), eraOffset, hour12));
}

function applyDirective(line) {
    switch (line) {
        case "!locale us":
            setDateFormat("MDY", "/", 0, 1);
            return true;
        case "!locale th":
            setDateFormat("DMY", "/", 543, 0);
            return true;
        case "!locale iso":
            setDateFormat("YMD", "-", 0, 0);
            return true;
        case "!rates none":
            api.calc_clear_rates();
            return true;
        case "!rates fixed":
            api.calc_clear_rates();
            for (const [code, rate] of FIXED_RATES) withString(code, (pointer) => api.calc_set_rate(pointer, rate));
            return true;
        default:
            return false;
    }
}

function evaluate(lines) {
    return withString(lines.join("\n"), (pointer, length) =>
        readString(api.calc_eval(pointer, length, lines.length - 1, FIXED_NOW_MS, FIXED_UTC_OFFSET_MIN)),
    );
}

setDateFormat("MDY", "/", 0, 1);
applyDirective("!rates fixed");

let passed = 0;
let failed = 0;
let input = [];
let blockStart = 0;
const lines = readFileSync(casesPath, "utf8").split("\n");
lines.forEach((raw, index) => {
    const line = raw.replace(/\r$/, "");
    if (line === "") return;
    if (line === ">" || line.startsWith("> ")) {
        if (input.length === 0) blockStart = index + 1;
        input.push(line.slice(2));
        return;
    }
    const expectNone = line === "!none";
    if (expectNone || line.startsWith("= ")) {
        if (input.length === 0) {
            console.log(`line ${index + 1}: result without input`);
            failed++;
            return;
        }
        const expected = expectNone ? null : line.slice(2);
        const got = evaluate(input);
        if (got === expected) {
            passed++;
        } else {
            failed++;
            console.log(
                `FAIL line ${blockStart}\n  input:    ${input.join("\\n")}\n  expected: ${expected ?? "(none)"}\n  got:      ${got ?? "(none)"}`,
            );
        }
        input = [];
        return;
    }
    if (line.startsWith("!") && applyDirective(line)) return;
    console.log(`line ${index + 1}: unrecognized line: ${line}`);
    failed++;
});

console.log(`wasm: ${passed} passed, ${failed} failed, ${bytes.length} bytes, ${imports.length} imports`);
process.exit(failed ? 1 : 0);
