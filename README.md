# Explorer (explorer-fm)

A Windows 11-style native file explorer for Linux, written in C++17 with Qt 6 Widgets. Offline only, no telemetry, no network code.
It is a separate app: it never replaces or modifies your system file manager and is not set as the default handler.

## Features (tested = covered by automated tests or screenshots in this repo's test runs)
- Tabs (new, close, duplicate, reopen, middle-click, move to new window, session restore), breadcrumb + editable address bar, search box.
- Command bar (New, Cut, Copy, Paste, Rename, Share, Delete, Sort, View, Filter, More, Details/Preview panes), compact and classic context menus.
- Sidebar: Home, Recent, pinned folders, drives, Network, Trash. 8 view modes, async cached thumbnails, rubber-band selection.
- File operations: copy/move/trash/restore with undo/redo, conflict dialog (Replace / Skip / Keep Both / Apply to all), progress with pause/cancel. Replace sends the old file to Trash. Nothing is overwritten or deleted silently.
- Async search (name, extension, type, size, date, contents), live folder refresh, preview pane, Quick Look (Space).
- Dark/light themes, accent colour, density, font, thumbnail size, Arabic UI (partial) with RTL layout.

## Build
    mkdir build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release && make -j2
    ./explorer            # or: ./install.sh   (installs to ~/.local), ./uninstall.sh to remove
Requires Qt 6.2+ (Widgets, Concurrent, Svg; optional Pdf). Tests: `cmake .. -DBUILD_TESTS=ON && make test_fileops && ./test_fileops`.
Handy flags: `--theme dark|light --view 0-7 --lang ar|en --config DIR --no-session`.

## Known limitations
See the project status report: no dual-pane/split view, no grouping, no tab drag-out, media preview is thumbnail only, Arabic translation is partial, only mounted drives are listed.

## Support
Explorer is free. If it is useful to you, you can support development on Ko-fi: https://ko-fi.com/tsukistudio
