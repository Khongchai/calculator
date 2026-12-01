import { CALC_WASM_BASE64 } from "./generated/calc-wasm-base64";

type CalcExports = {
    memory: WebAssembly.Memory;
    calc_alloc(size: number): number;
    calc_free(pointer: number): void;
    calc_eval(
        text: number,
        length: number,
        targetLine: number,
        nowMs: number,
        utcOffsetMin: number
    ): number;
    calc_set_rate(code: number, unitsPerUsd: number): void;
    calc_clear_rates(): void;
    calc_set_date_format(
        order: number,
        separator: number,
        eraOffset: number,
        hour12: number
    ): void;
    _initialize?: () => void;
};

export type DateFormat = {
    order: "DMY" | "MDY" | "YMD";
    separator: string;
    eraOffset: number;
    hour12: boolean;
};

export type CalcEngine = {
    evaluate(text: string, targetLine: number, now: Date): string | null;
    setRates(unitsPerUsd: Record<string, number>): void;
    setDateFormat(format: DateFormat): void;
};

export const loadCalcEngine = async (): Promise<CalcEngine> => {
    const bytes = Uint8Array.from(atob(CALC_WASM_BASE64), (c) =>
        c.charCodeAt(0)
    );
    const module = await WebAssembly.compile(bytes);
    const imports: Record<string, Record<string, () => number>> = {};
    for (const entry of WebAssembly.Module.imports(module)) {
        if (entry.kind !== "function") continue;
        imports[entry.module] ??= {};
        imports[entry.module][entry.name] = () => 0;
    }
    const instance = await WebAssembly.instantiate(module, imports);
    const calc = instance.exports as unknown as CalcExports;
    calc._initialize?.();

    const encoder = new TextEncoder();
    const decoder = new TextDecoder();

    const withCString = <T>(value: string, use: (pointer: number) => T): T => {
        const encoded = encoder.encode(value);
        const pointer = calc.calc_alloc(encoded.length + 1);
        const view = new Uint8Array(
            calc.memory.buffer,
            pointer,
            encoded.length + 1
        );
        view.set(encoded);
        view[encoded.length] = 0;
        try {
            return use(pointer);
        } finally {
            calc.calc_free(pointer);
        }
    };

    return {
        evaluate(text, targetLine, now) {
            const encodedLength = encoder.encode(text).length;
            return withCString(text, (pointer) => {
                const result = calc.calc_eval(
                    pointer,
                    encodedLength,
                    targetLine,
                    now.getTime(),
                    -now.getTimezoneOffset()
                );
                if (result === 0) return null;
                const memory = new Uint8Array(calc.memory.buffer);
                let end = result;
                while (memory[end] !== 0) end += 1;
                return decoder.decode(memory.subarray(result, end));
            });
        },
        setRates(unitsPerUsd) {
            calc.calc_clear_rates();
            for (const [code, value] of Object.entries(unitsPerUsd)) {
                if (!Number.isFinite(value) || value <= 0) continue;
                withCString(code.toUpperCase(), (pointer) =>
                    calc.calc_set_rate(pointer, value)
                );
            }
        },
        setDateFormat(format) {
            withCString(format.order, (pointer) =>
                calc.calc_set_date_format(
                    pointer,
                    format.separator.charCodeAt(0),
                    format.eraOffset,
                    format.hour12 ? 1 : 0
                )
            );
        },
    };
};

export const readBrowserDateFormat = (): DateFormat => {
    const sample = new Date(2026, 10, 30);
    const parts = new Intl.DateTimeFormat(undefined, {
        year: "numeric",
        month: "numeric",
        day: "numeric",
    }).formatToParts(sample);
    const order = parts
        .filter((part) => ["day", "month", "year"].includes(part.type))
        .map((part) => part.type[0].toUpperCase())
        .join("");
    const literal = parts.find((part) => part.type === "literal")?.value ?? "/";
    const year = Number(
        parts.find((part) => part.type === "year")?.value.replace(/\D/g, "")
    );
    const hour12 =
        new Intl.DateTimeFormat(undefined, {
            hour: "numeric",
        }).resolvedOptions().hour12 ?? false;
    return {
        order: order === "DMY" || order === "YMD" ? order : "MDY",
        separator: literal.trim()[0] ?? "/",
        eraOffset: year - sample.getFullYear() === 543 ? 543 : 0,
        hour12,
    };
};
