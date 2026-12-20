# Codex Cursor

[Download for Windows x64](https://github.com/WooDeax/CodexCursor/releases/latest/download/CodexCursor.exe) · [Russian](README.ru.md)

Codex Cursor replaces 17 Windows pointers with black designs with white outlines. Hold the left or right mouse button and the pointer shrinks. Release it and it returns to full size.

On the desktop and in File Explorer, you can also use a rounded selection box with a white border and adjustable black fill.

![The pointer shrinks on click and a selection box surrounds six folders](docs/demo-en.gif)

## Getting started

1. Download **CodexCursor.exe** and double-click it. No installation is needed.
2. Click the arrow icon near the clock. If you don’t see it, open the hidden icons menu. The app runs in the system tray and has no main window.

## Tray controls

The app starts in English. Open **Language** in the tray menu to switch to Russian. Your choice is saved for the next launch.

| Control | What it does |
| --- | --- |
| 1. Pause / Resume | Turn all effects off or back on. |
| 2. Selection box | Turn off the custom selection box to keep just the pointers. |
| 3. Fill transparency | Choose 0% for solid black or 100% for the outline alone. |
| 4. Language | Switch between English and Russian. |
| 5. Exit | Quit and restore your Windows pointers. |

Apps that draw their own pointers may look unchanged.

## Build from source

Install the Visual Studio C++ build tools and Windows SDK. Open the **x64 Native Tools Command Prompt** in the project folder and run `build.cmd`. The output is `build/CodexCursor.exe`.
