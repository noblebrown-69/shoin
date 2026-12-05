# � Shoin

**A lightweight, portable C++ document organizer and journal application built with Qt.**

Designed for Linux (Ubuntu/Mint), Shoin provides a clean interface for managing articles, journal entries, and notes with rich-text editing capabilities. Single executable. Zero bloat. Runs anywhere.

![Shoin Screenshot](https://github.com/noblebrown-69/shoin/raw/main/shoin.png)

## Features

- Rich-text editing with HTML save/load (compatible with Word, LibreOffice, etc.)
- Organized document structure: Articles and Journal folders
- Auto-save functionality to `Docs/Shoin_AutoSave.html`
- Checklist and strikethrough support for task management
- Print support
- Modular `ShoinEditor` widget for extensibility
- Single-file AppImage or tiny executable — truly portable
- Warm, readable interface

## What's new in 2.1.4

- This `noble-hermes` tree keeps the Arsenal ledger write-back: ticking a `data-ledger-id` checkbox in a dated `Daily.html` calls `~/.hermes/scripts/ledger check`. Sibling sync is unchanged. Public `main` has no Hermes integration.
- On Windows the write-back is skipped quietly; ticking still syncs matching boxes.
- Same Windows portable build as 2.1.3: unzip `Shoin-2.1.4-windows-x86_64.zip` and run `Shoin.exe`.

## What's new in 2.1.3

- **Windows build** — Shoin runs on Windows 10/11 (x64) as a portable folder: unzip `Shoin-2.1.3-windows-x86_64.zip` anywhere (Dropbox works) and run `Shoin.exe`. No installer, no admin rights, the VC++ runtime is included. `Docs/` lives next to the `.exe`.
- Windows printing uses the standard Windows print dialog; Linux keeps its CUPS/`lp` path.
- Windows-safe saves: DOCX is flushed and swapped in with an atomic NTFS replace.
- Ledger-ID checkbox sync (ticking one box ticks every box with the same ID) works on Windows as well.
- Build it yourself with `build-windows.cmd` (portable MSVC 2022, Qt 6.4.2, vcpkg for zlib/minizip/hunspell).

## What's new in 2.1.2

- Editor core updated to Monastery 2.1.2: a checkbox tick is its own exact undo step, and toolbar edits (bold, italic, font size and family) undo exactly in one step and cost almost nothing on big documents. Select All no longer stalls on very large documents.
- Ledger-ID checkbox sync is unchanged: ticking one box still ticks every box with the same ledger ID, and the whole tick (siblings included) undoes as one step.

## What's new in 2.1.1

- Editor core updated to Monastery 2.1.1: undo stores only what changed (deep undo on big documents), typing no longer copies the whole page, Replace All is one fast pass and one undo step. Ledger-ID checkbox sync is unchanged.
- `Shoin --version` prints the version and exits.

## What's new in 2.1.0

- **Monastery 2.1 editor core**: one undo/redo history for typing, formatting, Replace All, styles and tables, with the caret restored. The right-click menu's Undo/Redo use the same history.
- **Find & Replace** (Ctrl+F / Ctrl+H): Match Case, Find Next/Previous, Replace, Replace All. It works in rich text and in Markdown source view.
- **Tables** (Table menu): insert, add/delete rows and columns, delete table.
- **Paragraph styles** (Style menu, Ctrl+Alt+0..3): Normal, Heading 1–3.
- **Atomic saves** for HTML, DOCX, Markdown and autosaves. Symlinks and permissions are preserved, read-only files are refused, and a failed save never touches the original.
- **Ledger checkboxes kept**: `data-ledger-id` checkboxes still sync siblings, now inside the new undo handling.
- `scripts/sync-monastery-editor.sh` keeps the shared editor files in step with Monastery (`--check`, `--sync`, `--record`). `tests/run-tests.sh` runs the ledger round trip, the save-safety checks and a `--listen` health check on a private display.

## Building from Source

### Prerequisites
- Qt6 (Core, Widgets, Gui, PrintSupport)
- CMake
- C++ compiler (GCC/Clang)

### Build Steps
```bash
mkdir build
cd build
cmake ..
make
```

### Creating AppImage
Use the provided scripts:
```bash
./build-appimage.sh
```

## Download (Recommended)

Download the latest `Shoin.AppImage` from the [Releases page](https://github.com/noblebrown-69/shoin/releases).

```bash
chmod +x Shoin.AppImage
./Shoin.AppImage
```

## Usage

- Launch the application to access your documents
- Articles are stored in `Docs/Articles/`
- Journal entries in `Docs/Journal/`
- Auto-saved drafts in `Docs/Shoin_AutoSave.html`

## License

[Specify license if applicable]


