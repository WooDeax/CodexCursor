# Codex Cursor

[Download for Windows x64](https://github.com/WooDeax/CodexCursor/releases/latest/download/CodexCursor.exe) · [Русский](README.ru.md)

Codex Cursor gives Windows 17 black pointers with white outlines. Hold the left or right mouse button and the pointer shrinks. Release it and it returns to full size.

On the desktop and in File Explorer, you can also use a rounded selection box with a white border and adjustable black fill.

![The pointer shrinks on click and a selection box surrounds six folders](docs/demo.gif)

## Getting started

1. Download **CodexCursor.exe** and double-click it. No installation is needed.
2. Click the arrow icon near the clock. If you don’t see it, open the hidden icons menu. The app runs in the system tray and has no main window.

The tray menu is in Russian.

| Menu item | What it does |
| --- | --- |
| Приостановить | Pause the app. Choose **Включить** to resume. |
| Рамка на рабочем столе и в Проводнике | Toggle the custom selection box. Turn it off to keep just the pointers. |
| Прозрачность заливки | Set the fill transparency from 0% (solid black) to 100% (outline only). |
| Выход и возврат курсоров Windows | Quit and restore your Windows pointers. |

Apps that draw their own pointers may look unchanged.

## Build from source

Install the Visual Studio C++ build tools and Windows SDK. Open the **x64 Native Tools Command Prompt** in the project folder and run `build.cmd`. The output is `build/CodexCursor.exe`.
