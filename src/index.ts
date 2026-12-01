import type {
    DriverCommandIssuer,
    DriverModule,
    DriverSubscriptionEvent,
    ModuleStyling,
} from "@drawdy/driver-protocol";
import {
    loadCalcEngine,
    readBrowserDateFormat,
    type CalcEngine,
} from "./calc-engine";
import { EXAMPLE_GROUPS } from "./examples";
import { panelHtml } from "./panel-html";
import { fetchRates, type RateTable } from "./rates";
import { buildSuggestion, isTabInsertion, type Suggestion } from "./suggestion";

type TextEditUpdate = Extract<
    Extract<
        DriverSubscriptionEvent,
        { type: "subscription:scene:text-edit" }
    >["body"],
    { type: "update" }
>;

type Driver = {
    issue: DriverCommandIssuer;
    driverId: string;
    generateId: () => string;
    styling: ModuleStyling;
    engine: CalcEngine | null;
    actionButtonId: string;
    webviewId: string;
    latestText: string | null;
    current: Suggestion | null;
    previous: Suggestion | null;
    preview: { previewId: string; elementId: string } | null;
    previewQueue: Promise<void>;
    stack: { centerX: number; centerY: number; nextY: number } | null;
};

let driver: Driver | null = null;
let requestSeq = 0;

const nextRequestId = () => `calculator-${requestSeq++}`;

const themeCss = (styling: ModuleStyling): string =>
    `color-scheme: ${styling.theme};` +
    Object.entries(styling.tokens)
        .map(([name, value]) => `${name}: ${value};`)
        .join("");

const postToPanel = (d: Driver, message: unknown): void => {
    void d.issue({
        type: "command:webview:post-message",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { webviewDomId: d.webviewId, message },
    });
};

const showGhost = (
    d: Driver,
    ghost: { text: string; update: TextEditUpdate } | null
): void => {
    d.previewQueue = d.previewQueue.then(async () => {
        const lineEnd = ghost?.update.caret?.lineEnd;
        const element = (elementId: string) => ({
            type: "text" as const,
            drawdyElementId: elementId,
            x: lineEnd!.x,
            y: lineEnd!.y,
            text: ghost!.text,
            fontSize: ghost!.update.font,
            color: ghost!.update.color,
            fontFamily: ghost!.update.fontFamily,
            opacity: 0.35,
        });

        if (lineEnd && d.preview) {
            await d.issue({
                type: "command:scene:update-drawdy-preview-elements",
                driverId: d.driverId,
                requestId: nextRequestId(),
                req: { elements: [element(d.preview.elementId)] },
            });
            return;
        }
        if (d.preview) {
            const { previewId } = d.preview;
            d.preview = null;
            await d.issue({
                type: "command:scene:delete-drawdy-preview-elements",
                driverId: d.driverId,
                requestId: nextRequestId(),
                req: { previewIds: [previewId] },
            });
        }
        if (!lineEnd) return;
        const elementId = d.generateId();
        const created = await d.issue({
            type: "command:scene:create-drawdy-preview-elements",
            driverId: d.driverId,
            requestId: nextRequestId(),
            req: { elements: [element(elementId)] },
        });
        if (created.res.error === undefined) {
            d.preview = { previewId: created.res.value.previewId, elementId };
        }
    });
};

const handleTextEdit = (
    d: Driver,
    body: Extract<
        DriverSubscriptionEvent,
        { type: "subscription:scene:text-edit" }
    >["body"]
): void => {
    if (body.type !== "update") {
        d.latestText = null;
        d.current = null;
        d.previous = null;
        showGhost(d, null);
        return;
    }
    if (body.text !== d.latestText) d.previous = d.current;
    d.latestText = body.text;
    const result =
        d.engine && body.caret
            ? d.engine.evaluate(body.text, body.caret.line, new Date())
            : null;
    d.current =
        result && body.caret
            ? buildSuggestion({
                  text: body.text,
                  caret: body.caret,
                  result,
              })
            : null;
    showGhost(d, d.current ? { text: d.current.ghost, update: body } : null);
};

const acceptOnTab = async (d: Driver): Promise<void> => {
    const suggestion = d.previous;
    if (!suggestion || d.latestText === null) return;
    if (!isTabInsertion(suggestion, d.latestText)) return;
    d.previous = null;
    d.current = null;
    showGhost(d, null);
    await d.issue({
        type: "command:scene:update-text-edit",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { text: suggestion.acceptedText },
    });
};

const insertExample = async (d: Driver, exampleId: string): Promise<void> => {
    const example = EXAMPLE_GROUPS.flatMap((group) => group.examples).find(
        (candidate) => candidate.id === exampleId
    );
    if (!example) return;

    const [viewport, style] = await Promise.all([
        d.issue({
            type: "command:camera:get-viewport-rect",
            driverId: d.driverId,
            requestId: nextRequestId(),
        }),
        d.issue({
            type: "command:scene:query-tool-style-state",
            driverId: d.driverId,
            requestId: nextRequestId(),
            req: { toolId: "text" },
        }),
    ]);
    if (viewport.res.error !== undefined) return;

    const textStyle =
        style.res.error === undefined &&
        style.res.value.state?.toolId === "text"
            ? style.res.value.state
            : { fontSize: 24, color: d.styling.tokens["--dd-text-primary"] };
    const fontSize = textStyle.fontSize;
    const { rect } = viewport.res.value;
    const centerX = rect.x + rect.width / 2;
    const centerY = rect.y + rect.height / 2;
    const viewportMoved =
        !d.stack ||
        Math.abs(d.stack.centerX - centerX) > 1 ||
        Math.abs(d.stack.centerY - centerY) > 1;
    const blockHeight = example.lines.length * fontSize * 1.4;
    const y = viewportMoved ? centerY - blockHeight / 2 : d.stack!.nextY;
    const gapBetweenExamples = fontSize * 1.5;
    d.stack = { centerX, centerY, nextY: y + blockHeight + gapBetweenExamples };

    const elementId = d.generateId();
    const widestLine = Math.max(...example.lines.map((line) => line.length));
    const averageCharacterWidth = 0.55;
    await d.issue({
        type: "command:scene:add-drawdy-elements",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: {
            elements: [
                {
                    type: "text",
                    drawdyElementId: elementId,
                    x:
                        centerX -
                        (widestLine * fontSize * averageCharacterWidth) / 2,
                    y,
                    text: example.lines.join("\n"),
                    fontSize,
                    color: textStyle.color,
                },
            ],
        },
    });
    await d.issue({
        type: "command:scene:begin-text-edit",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { drawdyElementId: elementId },
    });
};

const postExampleAnswers = (d: Driver): void => {
    const engine = d.engine;
    if (!engine) return;
    const now = new Date();
    const answers = Object.fromEntries(
        EXAMPLE_GROUPS.flatMap((group) => group.examples).map((example) => [
            example.id,
            engine.evaluate(
                example.lines.join("\n"),
                example.lines.length - 1,
                now
            ),
        ])
    );
    postToPanel(d, { type: "answers", answers });
};

const loadRates = async (d: Driver): Promise<void> => {
    const ratesKey = "rates";
    const maxAgeMs = 60 * 60 * 1000;
    const cached = await d.issue({
        type: "command:kv-storage:get",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { key: ratesKey },
    });
    const stored =
        cached.res.error === undefined
            ? (cached.res.value.got as RateTable | undefined)
            : undefined;
    if (stored?.unitsPerUsd) d.engine?.setRates(stored.unitsPerUsd);
    if (stored && Date.now() - stored.fetchedAt < maxAgeMs) return;

    const fresh = await fetchRates();
    if (!fresh || !driver) return;
    d.engine?.setRates(fresh.unitsPerUsd);
    postExampleAnswers(d);
    await d.issue({
        type: "command:kv-storage:set",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { key: ratesKey, payload: fresh },
    });
};

export const activate: DriverModule["activate"] = async ({
    issueCommand,
    manifest,
    styling,
    generateId,
}) => {
    const d: Driver = {
        issue: issueCommand,
        driverId: manifest.driverId,
        generateId,
        styling,
        engine: null,
        actionButtonId: `${manifest.driverId}:action-button`,
        webviewId: `${manifest.driverId}:examples`,
        latestText: null,
        current: null,
        previous: null,
        preview: null,
        previewQueue: Promise.resolve(),
        stack: null,
    };
    driver = d;

    const engine = await loadCalcEngine();
    engine.setDateFormat(readBrowserDateFormat());
    d.engine = engine;
    void loadRates(d).catch(() => undefined);

    await issueCommand({
        type: "subscription:scene:text-edit",
        driverId: d.driverId,
        requestId: nextRequestId(),
    });
    await issueCommand({
        type: "subscription:keyboard:control-keys",
        driverId: d.driverId,
        requestId: nextRequestId(),
    });
    await issueCommand({
        type: "subscription:dom:theme-changed",
        driverId: d.driverId,
        requestId: nextRequestId(),
    });

    const button = await issueCommand({
        type: "command:dom:create-action-button",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: {
            domElementId: d.actionButtonId,
            svg: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="2" width="16" height="20" rx="2"/><line x1="8" y1="6" x2="16" y2="6"/><line x1="8" y1="11" x2="8" y2="11.01"/><line x1="12" y1="11" x2="12" y2="11.01"/><line x1="16" y1="11" x2="16" y2="11.01"/><line x1="8" y1="15" x2="8" y2="15.01"/><line x1="12" y1="15" x2="12" y2="15.01"/><line x1="16" y1="15" x2="16" y2="18"/><line x1="8" y1="18" x2="12" y2="18"/></svg>`,
        },
    });
    if (button.res.error !== undefined || !button.res.value.created) return;

    await issueCommand({
        type: "subscription:dom:element-clicked",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { domElementId: d.actionButtonId },
    });
    await issueCommand({
        type: "subscription:webview:message",
        driverId: d.driverId,
        requestId: nextRequestId(),
        req: { webviewDomId: d.webviewId },
    });
};

export const onEvent: DriverModule["onEvent"] = async (event) => {
    const d = driver;
    if (!d) return;
    switch (event.type) {
        case "subscription:scene:text-edit": {
            handleTextEdit(d, event.body);
            return;
        }
        case "subscription:keyboard:control-keys": {
            if (
                event.body.key === "tab" &&
                !event.body.shift &&
                !event.body.ctrl &&
                !event.body.meta &&
                !event.body.alt
            ) {
                await acceptOnTab(d);
            }
            return;
        }
        case "subscription:dom:theme-changed": {
            d.styling = event.body.styling;
            postToPanel(d, {
                type: "theme",
                css: themeCss(d.styling),
                theme: d.styling.theme,
            });
            return;
        }
        case "subscription:dom:element-clicked": {
            if (event.body.domElementId !== d.actionButtonId) return;
            const created = await d.issue({
                type: "command:webview:create",
                driverId: d.driverId,
                requestId: nextRequestId(),
                req: {
                    webviewDomId: d.webviewId,
                    htmlContent: panelHtml({
                        groups: EXAMPLE_GROUPS,
                        themeCss: themeCss(d.styling),
                        theme: d.styling.theme,
                    }),
                    keepStateWhenClosed: true,
                },
            });
            if (created.res.error === undefined && !created.res.value.created) {
                postToPanel(d, {
                    type: "theme",
                    css: themeCss(d.styling),
                    theme: d.styling.theme,
                });
            }
            return;
        }
        case "subscription:webview:message": {
            if (event.body.webviewDomId !== d.webviewId) return;
            const message = event.body.message as {
                type?: string;
                exampleId?: string;
            } | null;
            if (message?.type === "insert-example" && message.exampleId) {
                await insertExample(d, message.exampleId);
                return;
            }
            if (message?.type === "ready") postExampleAnswers(d);
            return;
        }
        default:
            return;
    }
};
