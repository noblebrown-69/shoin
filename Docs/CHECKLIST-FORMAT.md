# Checklist format

This is the exact HTML that Shoin (and the shared Monastery editor engine) reads and writes for checklists. Files written in this form open unchanged. Other checklist HTML is converted to this form **when the document is opened or pasted**. The file on disk is only rewritten when the user edits and saves.

## Canonical item

```html
<ul class="checklist">
<li class="task"><input type="checkbox" contenteditable="false"><span>Open item</span></li>
<li class="task done"><input type="checkbox" contenteditable="false" checked=""><span>Checked item</span></li>
<li class="task"><input type="checkbox" contenteditable="false"><span>Parent item</span>
<ul class="checklist">
<li class="task"><input type="checkbox" contenteditable="false"><span>Nested sub-item</span></li>
</ul>
</li>
</ul>
```

Rules:

- A checklist is `<ul class="checklist">`.
- Every item is `<li class="task">`, or `<li class="task done">` when checked.
- The first child is `<input type="checkbox" contenteditable="false">`. A checked box also carries `checked=""`.
- The item text is wrapped in one `<span>`, directly after the checkbox. Inline formatting inside the span (`<strong>`, `<em>`, `<u>`, `<b>`, `<i>`) is allowed. An empty item holds `<span><br></span>`.
- Nested sub-items are a `<ul class="checklist">` placed **after** the span, inside the parent `<li>`.
- Ledger items may add `data-ledger-id="..."` and `data-ledger-kind="..."` on the `<input>`. Both are preserved on load, paste and save.
- Do not put inline `style` attributes on the list, the item, the checkbox or the span. Fonts, sizes and spacing come from the theme.
- Section labels are headings **between** lists, not items: `<h3><strong>Recurring — due this weekend</strong></h3>`. The document title is `<h1>`.

## Example: a weekend bullet journal

```html
<h1>1/2 Weekend</h1>
<ul class="checklist">
<li class="task"><input type="checkbox" contenteditable="false"><span>Propane</span></li>
<li class="task"><input type="checkbox" contenteditable="false"><span>Air filters</span></li>
</ul>
<h3><strong>Recurring — due this weekend</strong></h3>
<ul class="checklist">
<li class="task"><input type="checkbox" contenteditable="false"><span>Daily journal entry (even brief)</span></li>
</ul>
```

## What gets normalized on open and paste

- Items whose text is not wrapped in `<span>`.
- Wrapper items that hold a nested list instead of a checkbox. A wrapper with no label is flattened; a wrapper whose label is a `<p><strong>…</strong></p>` becomes an `<h3>` above the promoted items.
- `<div>` wrappers around a checklist, and bare text at the top of the document (a short first line becomes `<h1>`).
- A `<ul>` or `<ol>` whose items contain `<input type="checkbox">`, such as Google Keep or Docs exports.
- Markdown lines in paragraphs or plain-text paste: `- [ ] item`, `- [x] item`, `* [X] item`, `[ ] item`, and the ☐ / ☑ characters.
- Typing `- [ ] ` or `[] ` at the start of a paragraph turns it into a checklist item.

## Keys

| Key | Action |
|---|---|
| Enter | At the end of an item: new unchecked item. In the middle: splits the item in two. On an empty item: leaves the list (a nested empty item outdents first). |
| Backspace at the start of an item | With text: merges into the previous item. On an empty item: turns it into a paragraph. On a nested item: outdents. |
| Tab / Shift+Tab | Indent / outdent (nested sub-items). |
| Ctrl+Enter | Check or uncheck the current item. |
| Ctrl+Shift+C | Checklist: turn the selected paragraphs into checklist items, or checklist items back into paragraphs. |
| Click a checkbox | Check or uncheck. Checked items are struck through and dimmed. |

Edit → **Move Checked Items to Bottom** (off by default) keeps checked items below the open ones.
