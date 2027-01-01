# Tank Arena

Tank Arena is a split screen tank game for DOS from 1997, made by 3.14 Software:
programming by Jorrit Rouwe, graphics by Dennis Medema, music by Janne Leinonen.
Jorrit Rouwe published the source in [jrouwe/TankArena](https://github.com/jrouwe/TankArena).

This branch (`sdl3-port`) makes the game run on current systems with SDL3. The original
description of the game is in [readme.txt](readme.txt), the original code is on `master`.

## Build and run

You need a C compiler, CMake and SDL3. On macOS with Homebrew:

```
brew install cmake sdl3
cmake -S . -B build
cmake --build build
build/tank
```

The game looks for its `DATA`, `MAPS` and `FLI` directories in the directory it is started
from and in the directories above the program. `TANKARENA_DIR` can point to them as well.

So far this has only been played on macOS. The code uses SDL3 and POSIX calls only, so
Linux should be close.

### Windows

Every push is built for Windows by GitHub Actions. Open the latest run of
[Windows build](../../actions/workflows/windows.yml) and download `TankArena-windows`:
a zip with `tank.exe`, `SDL3.dll` and the data. Unpack it and start `tank.exe`.

To build it yourself, use MinGW-w64 from [MSYS2](https://www.msys2.org) (the code is written
for gcc and clang, not for the Microsoft compiler). In the UCRT64 shell:

```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-sdl3
cmake -S . -B build -G Ninja
cmake --build build
```

The Windows version compiles and links, but nobody has played it yet.

## Playing

Enter skips the movies, the arrow keys and Enter work the menus, Esc goes back.
For a first game take "Start new game", "One player VS Computer mode" and the mission
code `BEGIN1`.

| | Player 1 | Player 2 and the one player game |
|---|---|---|
| Drive | `K` `,` `M` `.` | arrow keys |
| Fire | `Z` | right Shift |
| Aim the turret | `X` `C` | `[` `]` |
| Select weapon | `S` `D` | `;` `'` |
| Shield | `A` | Enter |

These are positions on the keyboard, on other layouts than US the letters on the keys differ.
`build/tank -SETUP` changes the keys. In the game: `P` pauses, `-` and `=` change the size of
the view, F12 switches the radar, Alt+Enter switches full screen.

## Phones as controllers

```
build/tank -PHONE
```

The game then listens on the local network and shows an address in the main menu, like
`http://192.168.1.20:8080`. Open it in the browser of a phone that is on the same network.
The page has a stick to drive, a stick to aim the turret (tap its centre to fire) and
buttons for the weapons and the shield. Each phone selects player 1 or player 2 at the top
of the page; "Menus" lets the phone work the menus of the game.

Everybody on the network who opens the address can press buttons, that is why it is off
without the option.

## Playing over the internet

One player hosts, the others join, each with their own copy of the game (macOS and Windows
can be mixed). It is all in "Multiplayer" in the main menu:

- **Host a game** opens the port and shows the menu of the host. Below it is the address
  for the others and how many have joined. From there the host starts a deathmatch,
  "Player VS Player mode" or "Two player VS Computer mode". "Stop hosting" closes the port
  and disconnects everybody; "Leave this menu" keeps the game open for others.
- **Join a game** asks for the address of the host (`address` or `address:port`), and
  remembers it for the next time. From then on you see the screen of the host, menus
  included, until you press Esc.

The same from the command line, to skip the menus:

```
build/tank -HOST                    the host
build/tank -JOIN=address            the other players
```

The host runs the game and works the menus. There
is no split screen in an online game: each player sees the own tank on the whole screen.
The host is player 2, the player that joined is player 1, and both play with the keys of
player 2 on their own keyboard (the arrows, right Shift, ...). Esc on the joining side
leaves the game of the host.

### Deathmatch

"Deathmatch" in the menu of the host starts a game of everybody against
everybody, with the host and all players that have joined at that moment (up to 7).
Everybody drives the standard tank and sees the own tank on the whole screen. A tank that
is destroyed comes back somewhere else in the map after a few seconds. A kill counts for
the player whose shell, rocket, bomb or soldier did it; the first with 10 kills wins
(`deathmatch_kills` in `tank.cfg`). Esc on the host stops the match. Any map for two
players with tanks can be used, the small ones (`WAR`, `HILL1`, `4FOLD`, ...) give the most
action. The host can also play it alone, to look around.

All tanks look the same; the radar shows the others in red and the arrow at the edge of
the screen points at the nearest one.

### Connecting

The host must be reachable from the other side on TCP port 7777 (`-HOST=port` and
`-JOIN=address:port` for another port):

- on the same network: use the address below the menu of the host;
- over the internet: forward TCP port 7777 on the router of the host to the computer of
  the host and give the other player your public address, or put both computers in the
  same VPN (Tailscale, NetBird, ZeroTier, ...) and use the VPN address of the host.

Only the host runs the game. It sends the picture for the other player as differences with
the previous one, the other side sends its controls. That takes up to about 2 Mbit/s of
upload at the host for every player that joined while tanks are driving, and the other player sees everything one trip
over the internet later, so it plays best with a ping well below 100 ms. Whoever connects
to the port can play, there is no password.

## New levels

- `SUPER2` (one player): the supermarket of the last mission with a single shopping cart
  in it, that has every weapon and fires them at an absurd rate.
- `SUPER3` (two players versus computer, or one player): that cart is the enemy and comes
  looking for you, in a supermarket nine times the size of the original.

Enter the name as mission code. The maps are made from `MAPS/SUPER.MAP` by
`tools/make_super2.py` and `tools/make_super3.py`, the numbers to tune them are at the top
of those scripts.

## What was changed

- `src/port` replaces Allegro 3 and the DOS parts: screen, keyboard, timer, sound mixer,
  FLI movies, and a reader for the original Allegro data files.
- The 386 assembly is rewritten in C. The DOS files are still in the tree, but they are
  not compiled.
- `long` became `int`, and objects in map files are converted from and to their 32 bit
  layout, so all original maps load and maps saved by the editor stay compatible.
- A few bugs that DOS forgave are fixed: objects that were used after they were removed
  and reads outside arrays.
- Player 2 got default keys that exist on a laptop, and the editor opens locked maps.

## Not done yet

- The music. The tunes are MIDI files and SDL has no MIDI player.
- Joysticks are untested.
- `THUNDER.FLI` and `VICTORY.FLI` are not in the repository, those movies are skipped.
- A build for the browser.
- The online game and the deathmatch have only been tried with all players on one computer.

## License

GPL-3.0, like the original, see [LICENSE.txt](LICENSE.txt).
