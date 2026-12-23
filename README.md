<p align="center"><img src="docs/banner.png" alt="Sahran: a grid of sleeping eyes with one wide awake"></p>

<p align="center">
  <a href="../../releases/latest"><b>Download for Windows</b></a> ·
  <a href="README.ar.md">بالعربي</a> ·
  <a href="LICENSE">MIT license</a>
</p>

<p align="center"><a href="../../actions/workflows/build.yml"><img src="../../actions/workflows/build.yml/badge.svg" alt="Build status"></a></p>

**Sahran** (سهران, Arabic for "staying up late") stops your Windows PC from going to sleep in the middle of a download, a render, a backup, or an AI agent working through a long task. Open it and your PC stays up. Click the eye and it can sleep again.

<p align="center"><img src="docs/screenshots.png" width="840" alt="Sahran in English, in Arabic, and switched off"></p>

<p align="center"><a href="docs/demo.mp4"><img src="docs/demo-poster.png" width="640" alt="Play the demo video"></a><br><a href="docs/demo.mp4">Watch the 40-second demo (Egyptian Arabic voice-over, English text)</a></p>

## What it does

- **One click.** The eye is open when your PC is being kept awake, closed when it isn't.
- **Stops by itself.** When your downloads finish, when an AI agent like Claude Code or Codex finishes, when an app closes or goes quiet, or after 30 minutes to 12 hours.
- **Then sleeps or shuts down, if you like.** You get a 60-second countdown, and one click cancels it.
- **Lets the screen turn off.** Only the PC stays awake, unless you ask for the screen too.
- **Works with the lid closed.** Optional, for laptops on the charger.
- **Looks after your battery.** Lets go at 20%, so a forgotten laptop can still sleep.
- **English and Arabic.** Switch with one button; the whole window mirrors for right-to-left.
- **Tells you why it stopped.** The last line shows when and why; click it for the full history.
- **Lives in the tray.** Close the window and it keeps going next to the clock.
- **One small file.** No installer, no admin rights, no internet access.

## Install

1. Download `Sahran.exe` from the [latest release](../../releases/latest).
2. Put it wherever you like and double-click it.

Needs 64-bit Windows 10 (version 1703 or later) or Windows 11. The file isn't code-signed, so the first time Windows may show "Windows protected your PC". Choose **More info**, then **Run anyway**, or [build it yourself](#build).

To remove it, turn off **Open with Windows**, quit from the tray, and delete the file.

## With Claude Code, Codex and other agents

1. In Sahran, open **Stop** and choose **Connect Claude Code or Codex…**. This copies a setup request.
2. Paste it to your agent. It adds two hooks to its own settings, so it can tell Sahran when it starts and finishes. In Codex, also run `/hooks` and trust them.
3. From then on, choose **Stop: When an AI agent finishes**.

Sahran waits until every connected session is done, plus two minutes in case one goes on. If an agent leaves background tasks running, Sahran stays on until the agent reports that they are over. An agent waiting for your permission still counts as working.

This works wherever hooks run on your PC, such as the terminal, the VS Code extension and the Code tab of the Claude desktop app. Chats that don't run hooks can't report in; use **When an app finishes working** for those.

For any other agent or script, run `Sahran.exe --agent-start` when work starts and `Sahran.exe --agent-done` when it ends.

If you move `Sahran.exe`, connect again.

## Good to know

- **Closing the lid or pressing the power button** still puts the PC to sleep unless the lid option is on. That option works only while charging. Don't put a running laptop in a bag: it can overheat.
- **On battery**, some newer laptops (those with Modern Standby) sleep a few minutes after the screen turns off, whatever apps ask for. Plug in, or keep the screen on.
- **"When downloads finish"** watches your Downloads folder for the temporary files that Chrome, Edge, Firefox, Opera and common download managers use. Downloads saved elsewhere aren't seen, and a cancelled one counts as finished.
- **"When an app closes"** means its last window is gone, even if it stays running next to the clock.
- **"When an app finishes working"** is an educated guess. Sahran watches how much processor, disk and network the app and everything it started are using, and calls it finished after 5 quiet minutes. The window shows what it sees ("Claude is working"). An app that is only waiting for a slow reply can look finished, so try it once before you pair it with a shutdown.
- **Shutting down is never forced.** An app with unsaved work can hold it up and ask you first. The choice isn't remembered after you quit Sahran.
- **Work computers** may have policies that override any of this.

## How it works

Sahran asks Windows to stay awake through its official [power request API](https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-powersetrequest). It doesn't move the mouse or press fake keys. If Sahran crashes or is killed, Windows drops the request by itself.

You can check it from an administrator terminal:

```
powercfg /requests
```

The lid is the one exception: Windows only offers it as a power plan setting. Sahran changes the "plugged in" value, remembers the old one, and puts it back when you turn it off, quit, or sign out. After a crash it is put back the next time Sahran starts.

Your choices are kept in the registry under `HKEY_CURRENT_USER\Software\Sahran`, and the history in `%LOCALAPPDATA%\Sahran\history.txt`. Nothing leaves your PC.

## Build

You need CMake and [MinGW-w64](https://www.mingw-w64.org/).

On Linux or macOS:

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=mingw.cmake
cmake --build build
```

On Windows, with MinGW-w64 on your `PATH`:

```sh
cmake -B build -G "MinGW Makefiles"
cmake --build build
```

| Path | What's there |
| --- | --- |
| `src/main.cpp` | Window, drawing, tray, menus |
| `src/power.h` | Everything that talks to Windows power management |
| `src/appwatch.h` | Works out when an app has closed or finished working |
| `src/menu.h` | The dark menus |
| `src/signals.h` | Download and AI agent signals |
| `src/strings.h` | All text, in both languages |
| `tests/lid_test.cpp` | Checks that the lid setting is always restored |
| `tests/watch_test.cpp` | Checks app, download and agent detection |

## Contributing

Bug reports and pull requests are welcome. To add a language, add one block to [`src/strings.h`](src/strings.h).

## License

[MIT](LICENSE)
