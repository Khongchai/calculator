import type { ExampleGroup } from "./examples";

export const panelHtml = ({
    groups,
    themeCss,
    theme,
}: {
    groups: ExampleGroup[];
    themeCss: string;
    theme: "light" | "dark";
}): string =>
    `<!doctype html>
<html data-theme="${theme}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<style id="theme">:root{${themeCss}}</style>
<style>
:root {
    --green: #16a34a;
    --green-hover: #15803d;
    --green-pressed: #166534;
    --green-text: #ffffff;
    --green-soft: rgba(22, 163, 74, 0.12);
    --ghost: rgba(17, 17, 17, 0.36);
    --panel: var(--dd-surface-panel, #ffffff);
    --section: var(--dd-surface-section, #f4f4f5);
    --text: var(--dd-text-primary, #18181b);
    --text-2: var(--dd-text-secondary, #52525b);
    --text-3: var(--dd-text-tertiary, #a1a1aa);
    --border: var(--dd-border-subtle, #e4e4e7);
}
:root[data-theme="dark"] {
    --green: #22c55e;
    --green-hover: #4ade80;
    --green-pressed: #16a34a;
    --green-text: #052e16;
    --green-soft: rgba(34, 197, 94, 0.16);
    --ghost: rgba(250, 250, 250, 0.34);
    --panel: var(--dd-surface-panel, #1c1c1f);
    --section: var(--dd-surface-section, #27272a);
    --text: var(--dd-text-primary, #fafafa);
    --text-2: var(--dd-text-secondary, #a1a1aa);
    --text-3: var(--dd-text-tertiary, #71717a);
    --border: var(--dd-border-subtle, #3f3f46);
}
* { box-sizing: border-box; }
html, body { margin: 0; }
body {
    font: 13px/1.45 ui-sans-serif, system-ui, -apple-system, "Segoe UI", sans-serif;
    background: var(--panel);
    color: var(--text);
    -webkit-font-smoothing: antialiased;
}
.preview-wrap {
    position: sticky;
    top: 0;
    z-index: 1;
    padding: 12px 12px 10px;
    background: var(--panel);
}
.preview {
    display: flex;
    flex-direction: column;
    height: 146px;
    padding: 11px 12px 9px 14px;
    border-radius: 14px;
    background: var(--section);
    border: 1px solid var(--border);
    overflow: hidden;
}
.preview-lines {
    flex: 1;
    min-height: 0;
    overflow: hidden;
    font: 500 13px/1.45 ui-rounded, "SF Pro Rounded", ui-sans-serif, system-ui, sans-serif;
    letter-spacing: 0.01em;
    white-space: pre-wrap;
    word-break: break-word;
}
.line { display: block; animation: rise 220ms ease-out both; animation-delay: calc(var(--i) * 45ms); }
.ghost { color: var(--ghost); animation: fade 260ms ease-out both; animation-delay: calc(var(--i) * 45ms + 160ms); }
.preview-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    margin-top: 6px;
}
kbd {
    font: 600 11px/1 ui-sans-serif, system-ui, sans-serif;
    color: var(--text-2);
    padding: 4px 7px;
    border-radius: 6px;
    border: 1px solid var(--border);
    border-bottom-width: 2px;
    background: var(--panel);
    animation: fade 260ms ease-out both;
    animation-delay: 320ms;
}
.preview-hint {
    font-size: 11px;
    color: var(--text-3);
}
main { padding: 2px 12px 8px; }
section + section { margin-top: 14px; }
.group-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: 7px;
}
h2 {
    margin: 0;
    font-size: 11px;
    font-weight: 600;
    letter-spacing: 0.06em;
    text-transform: uppercase;
    color: var(--text-2);
}
.level { display: flex; gap: 3px; }
.level i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--border);
}
.level i.on { background: var(--green); }
.grid { display: flex; flex-wrap: wrap; gap: 6px; }
button {
    height: 34px;
    padding: 0 13px;
    border: 0;
    border-radius: 10px;
    font: 600 13px/1 ui-sans-serif, system-ui, -apple-system, sans-serif;
    color: var(--green-text);
    background: var(--green);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.18), 0 1px 2px rgba(0, 0, 0, 0.14);
    cursor: pointer;
    transition: background-color 120ms ease, transform 120ms ease, box-shadow 120ms ease;
}
button:hover { background: var(--green-hover); }
button:active { background: var(--green-pressed); transform: translateY(1px); box-shadow: none; }
button:focus-visible { outline: 2px solid var(--dd-focus-ring, var(--green)); outline-offset: 2px; }
button.added::before { content: "\\2713\\00a0"; }
footer {
    margin: 14px 12px 14px;
    padding: 10px 12px;
    border-radius: 10px;
    background: var(--green-soft);
    color: var(--text-2);
    font-size: 12px;
}
footer code {
    font: 600 12px/1 ui-monospace, "SF Mono", Menlo, monospace;
    color: var(--text);
}
@keyframes rise { from { opacity: 0; transform: translateY(4px); } to { opacity: 1; transform: none; } }
@keyframes fade { from { opacity: 0; } to { opacity: 1; } }
@media (prefers-reduced-motion: reduce) {
    .line, .ghost, kbd { animation: none; }
    button { transition: none; }
}
</style>
</head>
<body>
<div class="preview-wrap">
    <div class="preview" aria-live="polite">
        <div class="preview-lines" id="lines"></div>
        <div class="preview-foot">
            <span class="preview-hint" id="preview-hint"></span>
            <kbd id="tab" hidden>Tab</kbd>
        </div>
    </div>
</div>
<main id="groups"></main>
<footer id="footer"></footer>
<script>
(function () {
    var api = acquireDrawdyApi();
    var groups = ${JSON.stringify(groups).replace(/</g, "\\u003c")};
    var lang = (navigator.language || "en").toLowerCase().indexOf("th") === 0 ? "th" : "en";
    var strings = {
        en: {
            previewHint: "Click to add it to the board",
            footer: "End any line with <code>=</code> while typing on the board, then press <code>Tab</code> to keep the answer."
        },
        th: {
            previewHint: "คลิกเพื่อเพิ่มลงบอร์ด",
            footer: "พิมพ์ <code>=</code> ท้ายบรรทัดใดก็ได้บนบอร์ด แล้วกด <code>Tab</code> เพื่อใส่คำตอบ"
        }
    }[lang];
    var answers = {};
    var shown = null;
    var linesEl = document.getElementById("lines");
    var tabEl = document.getElementById("tab");
    document.getElementById("preview-hint").textContent = strings.previewHint;
    document.getElementById("footer").innerHTML = strings.footer;

    function showExample(example) {
        shown = example;
        linesEl.textContent = "";
        var answer = answers[example.id];
        example.lines.forEach(function (text, i) {
            var line = document.createElement("span");
            line.className = "line";
            line.style.setProperty("--i", String(i));
            line.textContent = text;
            var isLast = i === example.lines.length - 1;
            if (isLast && answer) {
                var ghost = document.createElement("span");
                ghost.className = "ghost";
                ghost.style.setProperty("--i", String(i));
                ghost.textContent = (/\\s=$/.test(text) ? " " : "") + answer;
                line.appendChild(ghost);
            }
            linesEl.appendChild(line);
        });
        tabEl.hidden = !answer;
        if (answer) {
            tabEl.style.animation = "none";
            void tabEl.offsetWidth;
            tabEl.style.animation = "";
        }
    }

    var container = document.getElementById("groups");
    groups.forEach(function (group) {
        var section = document.createElement("section");
        var head = document.createElement("div");
        head.className = "group-head";
        var title = document.createElement("h2");
        title.textContent = group.title[lang];
        var level = document.createElement("span");
        level.className = "level";
        level.setAttribute("aria-hidden", "true");
        for (var i = 1; i <= 3; i++) {
            var dot = document.createElement("i");
            if (i <= group.level) dot.className = "on";
            level.appendChild(dot);
        }
        head.appendChild(title);
        head.appendChild(level);
        section.appendChild(head);

        var grid = document.createElement("div");
        grid.className = "grid";
        group.examples.forEach(function (example) {
            var button = document.createElement("button");
            button.type = "button";
            button.textContent = example.label[lang];
            button.addEventListener("mouseenter", function () { if (shown !== example) showExample(example); });
            button.addEventListener("focus", function () { if (shown !== example) showExample(example); });
            button.addEventListener("click", function () {
                api.postMessage({ type: "insert-example", exampleId: example.id });
                button.classList.add("added");
                setTimeout(function () { button.classList.remove("added"); }, 1000);
            });
            grid.appendChild(button);
        });
        section.appendChild(grid);
        container.appendChild(section);
    });

    showExample(groups[0].examples[0]);

    var themeStyle = document.getElementById("theme");
    api.onMessage(function (message) {
        if (!message) return;
        if (message.type === "theme") {
            themeStyle.textContent = ":root{" + message.css + "}";
            document.documentElement.setAttribute("data-theme", message.theme);
            return;
        }
        if (message.type === "answers") {
            answers = message.answers || {};
            if (shown) showExample(shown);
        }
    });
    api.postMessage({ type: "ready" });
})();
</script>
</body>
</html>`;
