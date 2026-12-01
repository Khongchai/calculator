import assert from "node:assert/strict";
import { test } from "node:test";
import { buildSuggestion, isTabInsertion } from "../src/suggestion.ts";

test("a line with a space before = gets a space before the answer", () => {
    const suggestion = buildSuggestion({
        text: "1 + 1 =",
        caret: { line: 0, column: 7 },
        result: "2",
    });

    assert.equal(suggestion.ghost, " 2");
    assert.equal(suggestion.acceptedText, "1 + 1 = 2");
});

test("a line written without spaces gets the answer right after =", () => {
    const suggestion = buildSuggestion({
        text: "1+1=",
        caret: { line: 0, column: 4 },
        result: "2",
    });

    assert.equal(suggestion.ghost, "2");
    assert.equal(suggestion.acceptedText, "1+1=2");
});

test("trailing spaces after = are drawn past and collapsed to one space on accept", () => {
    const suggestion = buildSuggestion({
        text: "1 + 1 =   ",
        caret: { line: 0, column: 10 },
        result: "2",
    });

    assert.equal(suggestion.ghost, "2");
    assert.equal(suggestion.acceptedText, "1 + 1 = 2");
});

test("only the caret's line changes in a multi-line text", () => {
    const suggestion = buildSuggestion({
        text: "x = 2\nx * 3 =\nnotes",
        caret: { line: 1, column: 7 },
        result: "6",
    });

    assert.equal(suggestion.caretOffset, 13);
    assert.equal(suggestion.acceptedText, "x = 2\nx * 3 = 6\nnotes");
});

test("the editor's two Tab spaces at the caret count as accepting", () => {
    const suggestion = buildSuggestion({
        text: "x = 2\nx * 3 =",
        caret: { line: 1, column: 7 },
        result: "6",
    });

    assert.equal(isTabInsertion(suggestion, "x = 2\nx * 3 =  "), true);
});

test("any other change to the text is not a Tab", () => {
    const suggestion = buildSuggestion({
        text: "1 + 1 =",
        caret: { line: 0, column: 7 },
        result: "2",
    });

    assert.equal(isTabInsertion(suggestion, "1 + 1 =4"), false);
    assert.equal(isTabInsertion(suggestion, "1 + 1 = "), false);
    assert.equal(isTabInsertion(suggestion, "  1 + 1 ="), false);
});
