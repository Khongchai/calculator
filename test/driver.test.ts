import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { beforeEach, test } from "node:test";

type IssuedCommand = { type: string; req?: Record<string, unknown> };
type DriverExports = {
    activate(args: unknown): Promise<void>;
    onEvent(event: unknown): Promise<void>;
};

const LINE_END = { x: 140, y: 20, height: 28 };
const FONT_SIZE = 20;

const loadFreshDriverFromBuild = (): DriverExports => {
    const code = readFileSync(
        new URL("../dist/main.js", import.meta.url),
        "utf8"
    );
    const module = { exports: {} as DriverExports };
    new Function("module", "exports", code)(module, module.exports);
    return module.exports;
};

const respondLikeDrawdyAndRecordCommands =
    (issued: IssuedCommand[]) => async (command: IssuedCommand) => {
        issued.push(command);
        const value: Record<string, unknown> = {
            "command:dom:create-action-button": { created: true },
            "command:scene:create-drawdy-preview-elements": {
                previewId: `preview-${issued.length}`,
                previewed: 1,
            },
            "command:camera:get-viewport-rect": {
                rect: { x: 0, y: 0, width: 1000, height: 800 },
            },
            "command:scene:query-tool-style-state": {
                state: { toolId: "text", fontSize: 24, color: "#222222" },
            },
            "command:kv-storage:get": {},
        }[command.type] ?? { updated: true, started: true };
        return { res: { value } };
    };

const textEditUpdate = (
    text: string,
    caret: { line: number; column: number }
) => ({
    type: "subscription:scene:text-edit",
    body: {
        type: "update",
        text,
        caret: { ...caret, lineEnd: LINE_END },
        rect: { x: 0, y: 0, width: 200, height: 28 },
        font: FONT_SIZE,
        lineHeight: FONT_SIZE * 1.4,
        fontFamily: "sans",
        color: "#111111",
    },
});

const tabKey = {
    type: "subscription:keyboard:control-keys",
    body: { key: "tab", shift: false, ctrl: false, meta: false, alt: false },
};

const flushPendingCommands = () =>
    new Promise((resolve) => setTimeout(resolve, 0));

let issued: IssuedCommand[];
let driver: DriverExports;

beforeEach(async () => {
    globalThis.fetch = (() =>
        Promise.reject(new Error("offline in tests"))) as typeof fetch;
    issued = [];
    driver = loadFreshDriverFromBuild();
    let id = 0;
    await driver.activate({
        issueCommand: respondLikeDrawdyAndRecordCommands(issued),
        manifest: { driverId: "drawdy.calculator" },
        styling: { theme: "light", tokens: {} },
        generateId: () => `id-${id++}`,
    });
});

test("typing a line that ends in = draws the answer in grey at the line end", async () => {
    await driver.onEvent(textEditUpdate("1 + 1 =", { line: 0, column: 7 }));
    await flushPendingCommands();

    const preview = issued.find(
        (command) =>
            command.type === "command:scene:create-drawdy-preview-elements"
    );
    assert.deepEqual((preview?.req?.elements as Record<string, unknown>[])[0], {
        type: "text",
        drawdyElementId: "id-0",
        x: LINE_END.x,
        y: LINE_END.y,
        text: " 2",
        fontSize: FONT_SIZE,
        color: "#111111",
        fontFamily: "sans",
        opacity: 0.35,
    });
});

test("Tab right after the editor inserted its two spaces replaces them with the answer", async () => {
    await driver.onEvent(
        textEditUpdate("x = 2\nx * 3 =", { line: 1, column: 7 })
    );
    await driver.onEvent(
        textEditUpdate("x = 2\nx * 3 =  ", { line: 1, column: 9 })
    );
    await driver.onEvent(tabKey);
    await flushPendingCommands();

    const accepted = issued.find(
        (command) => command.type === "command:scene:update-text-edit"
    );
    assert.deepEqual(accepted?.req, { text: "x = 2\nx * 3 = 6" });
});

test("Tab with no answer showing leaves the text alone", async () => {
    await driver.onEvent(textEditUpdate("hello", { line: 0, column: 5 }));
    await driver.onEvent(textEditUpdate("hello  ", { line: 0, column: 7 }));
    await driver.onEvent(tabKey);
    await flushPendingCommands();

    assert.equal(
        issued.some(
            (command) => command.type === "command:scene:update-text-edit"
        ),
        false
    );
});

test("ending the edit removes the grey answer", async () => {
    await driver.onEvent(textEditUpdate("2 ^ 10 =", { line: 0, column: 8 }));
    await driver.onEvent({
        type: "subscription:scene:text-edit",
        body: { type: "commit" },
    });
    await flushPendingCommands();

    const deleted = issued.find(
        (command) =>
            command.type === "command:scene:delete-drawdy-preview-elements"
    );
    assert.ok(deleted);
});

test("clicking an example adds its text at the viewport center and opens it with the caret at the end", async () => {
    await driver.onEvent({
        type: "subscription:webview:message",
        body: {
            webviewDomId: "drawdy.calculator:examples",
            message: { type: "insert-example", exampleId: "split-bill" },
        },
    });

    const added = issued.find(
        (command) => command.type === "command:scene:add-drawdy-elements"
    );
    const [element] = added?.req?.elements as Record<string, unknown>[];
    assert.equal(
        element.text,
        "dinner = 3,450 thb\ntip = 10%\n(dinner + tip) / 4 ="
    );
    assert.equal(element.fontSize, 24);
    const opened = issued.find(
        (command) => command.type === "command:scene:begin-text-edit"
    );
    assert.deepEqual(opened?.req, { drawdyElementId: element.drawdyElementId });
});

test("when the examples panel is ready it receives the answer to every example", async () => {
    await driver.onEvent({
        type: "subscription:webview:message",
        body: {
            webviewDomId: "drawdy.calculator:examples",
            message: { type: "ready" },
        },
    });

    const posted = issued.find(
        (command) => command.type === "command:webview:post-message"
    );
    const message = posted?.req?.message as {
        type: string;
        answers: Record<string, string | null>;
    };
    assert.equal(message.type, "answers");
    assert.equal(message.answers.add, "2");
    assert.equal(message.answers["arithmetic-series"], "28");
    assert.equal(message.answers["geometric-series"], "3,069");
});
