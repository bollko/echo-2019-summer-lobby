# Echo 2019 Summer Lobby

The summer 2019 social lobby in the current PC version of Echo VR.

**This download contains original 2019 Echo VR game files** (models, textures, materials, sounds and scripts, partly
converted). They belong to their owners. This is a free fan project. It is not made by, affiliated with or approved by
Ready At Dawn or Meta.

Only you see the summer lobby. You still share the normal lobby with everyone else.

It installs straight into the normal, current Echo VR. You do not need a 2019 version of the game. If you do not like it,
click **Uninstall** and the game is back as it was.

![The installer window](setup/window.png)

## What is in it

- The whole summer lobby with its 2019 lighting, corals, beach, posters and collision
- Anemones you can grab, with their 2019 sounds, bubbles and rest time
- The eight musical anemones: one note per grab
- The pearl that charges when you hold it, and the conch
- The fish, the treasure chests and the shark fins

If other players grab an anemone or hold the pearl, you see and hear that too. Your game works it out from their hands, so
they do not need the mod. For them to notice what you do, they need the mod themselves. Nothing extra is sent online.

## Install

1. Download [Echo2019SummerLobby.exe](../../releases/latest/download/Echo2019SummerLobby.exe) (about 520 MB).
2. Close Echo VR, open the file and click **Install**. It finds your game by itself. If not, click **Change**.
3. Open the Echo VR launcher, go to **Mods** and tick **Local plugins**.

Windows may say it does not know this program, because the file is not signed. Click **More info**, then **Run anyway**.
The source is in `setup`, `install.py`, `scripts` and `lobbies`.

Without step 3 you get the normal lobby. **Local plugins** lets *any* DLL in `bin\win10\plugins` load, so only tick it if
you trust everything in there. The source of ours is in this repository.

You need about 2 GB of free space during the installation.

After a game update or "Repair game files", open it and click **Install** again.

## CDN maps

The Echo VR launcher can show event lobbies of its own, called CDN maps. They go first:

- CDN maps on, and there is an event lobby: you get the event lobby.
- CDN maps off: you get the summer lobby.

The switch is **Disable CDN Maps** in the in-game settings.

To switch the summer lobby off without uninstalling, set `Summer=0` in `bin\win10\plugins\EchoLobbies.ini`.

## Together with the 2019 arena

It works together with [Echo 2019 Arena](https://github.com/bollko/echo-2019-arena). Install the arena first, then the
summer lobby. If you copy the arena's plugins later, click **Install** here once more: both mods use `EchoLobbies.dll`,
and the summer lobby needs the newer one from here. To take the arena out, take the summer lobby out first.

## Together with the tablet mod (EchoLazyTablet)

It works together with [EchoLazyTablet](https://github.com/Tomski889/EchoLazyTablet).

- Tablet mod first: install this on top, then open the tablet mod's installer and click **Repair**. That builds its
  extras (hologram arms, low graphics, maps) again. This installer has to take them out, the PLAY tab stays.
- This first, then the tablet mod: nothing special to do.
- After you update or uninstall this mod, click **Repair** in the tablet mod's installer too, if ours tells you to.

## Uninstall

Close Echo VR, open the same file and click **Uninstall**. It puts back the game's own file list and every file it replaced, and removes what
it added. None of the game's own packages is ever changed.

If another mod changed the game's file list afterwards, its changes stay and only this mod goes.

## Known gaps

- It is close to 2019, not a perfect copy.
- The shark fins swim in circles. In the 2019 game files they stand still.
- The pearl needed three players for its full charge in 2019. Here two hands are enough.
- Fish and chests react to you, not to other players.
- Your game cannot always tell whether another player really grips an anemone. A hand that rests on one for a quarter of a
  second counts as a grab.
- Other mods that change the lobby are not shown while the summer lobby is on.

## What was tested

The lobby, the fish, the sharks, the pearl and grabbing the anemones were tried in the game on one PC. Two things were only tested outside the game so far: reacting to other players' hands, and giving way to CDN maps.
The installer was tested on copies of the game's file list, with and without the 2019 arena. Please open an issue if
something does not work.

## Build

`scripts/b.cmd` builds the adapter that runs the 2019 scripts in today's game, `lobbies/b.cmd` builds the plugin (Visual
Studio C++ tools). `setup/b.cmd` builds the window with the C# compiler that comes with Windows. `build.py` packs a release from the converted lobby files, which are not in this repository.

## Credits

Echo VR is by Ready At Dawn. Hooks use [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu.
