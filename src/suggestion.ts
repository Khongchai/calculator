export type Suggestion = {
    text: string;
    caretOffset: number;
    ghost: string;
    acceptedText: string;
};

export const buildSuggestion = ({
    text,
    caret,
    result,
}: {
    text: string;
    caret: { line: number; column: number };
    result: string;
}): Suggestion => {
    const lines = text.split("\n");
    const caretOffset =
        lines
            .slice(0, caret.line)
            .reduce((offset, line) => offset + line.length + 1, 0) +
        caret.column;
    const lineText = lines[caret.line] ?? "";
    const trimmed = lineText.replace(/\s+$/, "");
    const separator = /\s=$/.test(trimmed) ? " " : "";
    const hasTrailingSpace = trimmed.length < lineText.length;
    lines[caret.line] = trimmed + separator + result;
    return {
        text,
        caretOffset,
        ghost: hasTrailingSpace ? result : separator + result,
        acceptedText: lines.join("\n"),
    };
};

export const isTabInsertion = (
    suggestion: Suggestion,
    text: string
): boolean =>
    text ===
        suggestion.text.slice(0, suggestion.caretOffset) +
            "  " +
            suggestion.text.slice(suggestion.caretOffset);
