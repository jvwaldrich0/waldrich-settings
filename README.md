<div align="center">

<img src="data/icon.svg" alt="" width="96">

# Waldrich Settings

**Everything that can be set on the computer, simple in front. For KDE Plasma 6, in dark and light glass.**

![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1D99F3?logo=kde&logoColor=white)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?logo=qt&logoColor=white)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

<img src="docs/dark.webp" alt="The page Quick, with light and dark, the accent colors and the wallpapers, in dark glass" width="860">
<img src="docs/displays.webp" alt="The page Displays, with two screens to scale and what the chosen one does, in light glass" width="860">
<img src="docs/power.webp" alt="The page Power, with the battery, its charge limit, the power profile and the times for the screen and sleep" width="860">

</div>

- **Quick**, the first page: light and dark, accent color, wallpaper, and the ways to the [bar](https://github.com/jvwaldrich0/waldrich-island) and the [dock](https://github.com/jvwaldrich0/waldrich-dock) when they are installed.
- **[Displays](#displays)**: the screens to scale, dragged into place; main screen, resolution, scale, refresh rate, rotation, mirroring, and HDR, variable refresh rate and a color profile where the screen can.
- **[Power](#power)**: the power profile, when the screen goes off and the computer sleeps, on mains and on battery, the lid, the power button, the batteries and their charge limit. Only what your computer has.
- **Advanced**: every module of Plasma that is installed, also those of other programs, in the groups of System Settings and in the same window. Both apps change the same settings, so you can use either.
- **One search** over all of it: names, what a page contains, and what people call it. English, Portuguese and Spanish words always work, whatever the desktop speaks, with or without accents.
- **Nothing is lost**: leaving a page with changes asks first.
- **Found from outside** too, in the launcher and KRunner.

It works on any Plasma 6, without the rest of Waldrich. The screens and the laptop in the pictures are invented.

## Where Quick changes things

| | With the [look of Waldrich](https://github.com/jvwaldrich0/vitro#change-the-look) on | Without it |
|---|---|---|
| Light and dark | `waldrich-look` | The color scheme of Plasma: the other half of yours (*QogirLight*, *QogirDark*), or the one of Breeze. Icons, cursors and window borders stay. |
| Accent | `waldrich-look` | The service of Plasma that also takes it from the wallpaper |
| Wallpaper | Plasma, on all screens. *Waldrich Collections* stays the wallpaper type when it is in use. | The same |

The switch for the look of Waldrich is there when `waldrich-look` is installed. Off, it puts back what was there before.

## Displays

Changes wait for *Apply*. Then Plasma keeps them, as if they were made in System Settings.

- **You can't lock yourself out**: a change that could leave you without a picture goes back after 15 seconds unless you confirm it. A small program of its own does that, so it also happens when this window crashes or is closed meanwhile. Only moving screens, the main screen and a color profile don't ask.
- The last screen can't be switched off.
- Screens always touch and never overlap, wherever you drop them. With the keyboard, the arrows put the chosen one on another side.
- What a screen can't do is said in one line.

It uses KScreen. Since Plasma 6.8 that only works on Wayland; on X11 the page says so.

## Power

Changes count at once. Times, lid, button and charge limit go through the power module of Plasma, without its interface, so what Plasma starts with and what it knows about your hardware is the same in both. The profile comes from power-profiles-daemon, or tuned with `tuned-ppd`, and the batteries from UPower. The charge limit asks for the password of an administrator.

## Pages from a terminal or a shortcut

```sh
waldrich-settings displays     # opens in the window that is there
waldrich-settings kscreen      # a module of Plasma, or kcm_kscreen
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

You need Plasma 6 (tried with 6.8) with its KScreen, Qt 6.9 or later, KDE Frameworks 6.10 or later, CMake and a C++20 compiler. On Arch Linux:

```sh
sudo pacman -S --needed base-devel git cmake qt6-declarative qt6-svg qt6-tools kcmutils kconfig kcoreaddons kiconthemes kwindowsystem libkscreen systemsettings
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
| Arrows on a screen | Put it on another side |
| `F6` | Between the list and the module |
| `Alt+Left` | Back to the group |
| `Escape` | Clear the search; in the question, stay on the page |
| `Ctrl+W`, `Ctrl+Q` | Close |

## Status

Early, and developed on one machine: Arch Linux, Plasma 6.8, Qt 6.12.

- Checked in nested sessions, on Wayland and on X11 through Xwayland: every module opened, at 100% and 150%, 1280x720, dark and light, changed while it was open. Applying was tried with *Desktop Session*, *Quick* with a real Plasma desktop.
- *Displays* was tried in KWin with two virtual screens of different size and scale: moving, scale, rotation, mirroring, on and off, and going back after 15 seconds, after a crash and after closing. *Power* with the real module and PowerDevil of Plasma on an invented laptop.
- Not checked: real screens, HDR, variable refresh rate and color profiles (virtual screens have none), a real battery, lid and charge limit, `tuned`, a real X11 session, a real graphics card, a screen reader, a change that asks for the password of an administrator, older versions of Plasma, the modules in Portuguese and Spanish, and changes to the network, Bluetooth, printers and users. Those pages were only opened.

The interface is in English, Portuguese and Spanish; the languages are in `i18n/`. To run the tests, which use invented modules and tools and a home of their own:

```sh
cmake -B build -DBUILD_TESTING=ON && cmake --build build --target tst_catalog tst_window tst_quick tst_look tst_answers tst_layout tst_screens tst_power && ctest --test-dir build -j8
```

`tests/sweep.cpp` opens every module that is installed and says how it went, and `tests/standin.cpp` is the invented laptop.

## License

[GPL-3.0-or-later](LICENSE). See [AUTHORS](AUTHORS).
