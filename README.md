<div align="center">

<img src="data/icon.svg" alt="" width="96">

# Waldrich Settings

**Everything that can be set on the computer, simple in front. For KDE Plasma 6, in dark and light glass.**

![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1D99F3?logo=kde&logoColor=white)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?logo=qt&logoColor=white)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

<img src="docs/dark.webp" alt="The page Quick, with light and dark, the accent colors and the wallpapers, in dark glass" width="860">
<img src="docs/light.webp" alt="A module of Plasma, Animations, inside of the window, in light glass" width="860">

</div>

- **Quick**, the first page: light and dark, accent color, wallpaper, and the ways to the [bar](https://github.com/jvwaldrich0/waldrich-island) and the [dock](https://github.com/jvwaldrich0/waldrich-dock) when they are installed.
- **Advanced**: every module of Plasma that is installed, also those of other programs, in the groups of System Settings and in the same window. Both apps change the same settings, so you can use either.
- **One search** over all of it: names, what a page contains, and what people call it. English, Portuguese and Spanish words always work, whatever the desktop speaks, with or without accents.
- **Nothing is lost**: leaving a page with changes asks first.
- **Found from outside** too, in the launcher and KRunner.

It works on any Plasma 6, without the rest of Waldrich.

## Where Quick changes things

| | With the [look of Waldrich](https://github.com/jvwaldrich0/vitro#change-the-look) on | Without it |
|---|---|---|
| Light and dark | `waldrich-look` | The color scheme of Plasma: the other half of yours (*QogirLight*, *QogirDark*), or the one of Breeze. Icons, cursors and window borders stay. |
| Accent | `waldrich-look` | The service of Plasma that also takes it from the wallpaper |
| Wallpaper | Plasma, on all screens. *Waldrich Collections* stays the wallpaper type when it is in use. | The same |

The switch for the look of Waldrich is there when `waldrich-look` is installed. Off, it puts back what was there before.

## Pages from a terminal or a shortcut

```sh
waldrich-settings kscreen      # or kcm_kscreen; opens in the window that is there
waldrich-settings --list       # all pages
```

## Modules of Plasma

All 73 modules for a computer that this machine has (Plasma 6.8 on Arch Linux; 58 on X11, where those of KWin are not for it) open inside of the window, the older ones made of widgets too. None needs a window of its own; the button at the top right opens one anyway, and so does a page whose module can't be loaded.

- A module that says it has nothing to do here (no touchpad, no Thunderbolt) isn't listed. `waldrich-settings touchpad` still opens it.
- Modules for telephones and those of Info Center are left out, as is the first page of System Settings.
- Modules that need an administrator have a shield on *Apply*, and the system asks for the password.
- They run inside of this program, as in System Settings: one that crashes takes the window with it.

## How light

In a virtual screen: the window is there after 0.2 s, takes 140 MB (PSS) with the wallpapers and no processor at rest. Closing it ends the program. The search of the desktop starts it without a window for a moment: it answers in 0.07 s, start included, takes 13 MB, and ends 10 seconds after the last question.

## Install

You need Plasma 6, Qt 6.9 or later, KDE Frameworks 6.10 or later, CMake and a C++20 compiler. On Arch Linux:

```sh
sudo pacman -S --needed base-devel git cmake qt6-declarative qt6-svg qt6-tools kcmutils kconfig kcoreaddons kiconthemes kwindowsystem systemsettings
git clone https://github.com/jvwaldrich0/waldrich-settings
cd waldrich-settings
./install.sh
```

The groups come with `systemsettings`; without it, all modules are under *Other*. It installs for your user only, in `~/.local`. `./install.sh --remove` takes it out. To have only one of the two in the search, turn off *Settings* or *System Settings* in *Plasma Search*.

## Keyboard

| Keys | |
|---|---|
| `Ctrl+F`, `Ctrl+K` | Search. In a module with a search of its own, `Ctrl+F` takes turns |
| Any letter in the list | Search too |
| Arrows, `Enter` | Move, open |
| `F6` | Between the list and the module |
| `Alt+Left` | Back to the group |
| `Escape` | Clear the search; in the question, stay on the page |
| `Ctrl+W`, `Ctrl+Q` | Close |

## Status

Early, and developed on one machine: Arch Linux, Plasma 6.8, Qt 6.12.

- Checked in nested sessions, on Wayland and on X11 through Xwayland: every module opened, at 100% and 150%, 1280x720, dark and light, changed while it was open. Applying was tried with *Desktop Session*, *Quick* with a real Plasma desktop.
- Not checked: a real X11 session, several screens, a real graphics card, a screen reader, a change that asks for the password of an administrator, older versions of Plasma, the modules in Portuguese and Spanish, and changes to the network, Bluetooth, printers and users. Those pages were only opened.

The interface is in English, Portuguese and Spanish; the languages are in `i18n/`. To run the tests, which use invented modules and tools and a home of their own:

```sh
cmake -B build -DBUILD_TESTING=ON && cmake --build build --target tst_catalog tst_window tst_quick tst_look tst_answers && ctest --test-dir build -j5
```

`tests/sweep.cpp` opens every module that is installed and says how it went.

## License

[GPL-3.0-or-later](LICENSE). See [AUTHORS](AUTHORS).
