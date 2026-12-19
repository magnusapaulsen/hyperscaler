# Adding a character to the loading screen

The loading screen is a GTA-style picture: a tilted scene on black, with a cut-out character standing in front. Both drift in opposite directions, which gives the depth. Every character is one pair of images. The game puts the two together while it runs, so nothing is merged into a single picture.

## The short version

1. Look at both source pictures.
2. Save them in `Art/loading/raw` as `<name>_bg` and `<name>_fg`.
3. Run `python Art/loading/cutout.py`.
4. Check the cut-out, then check it in the game.

No code change, rebuild or Unreal import is needed. The game reads the PNG files straight from `Data/UI/loading` each time the loading screen opens.

## Files

| Path | What it is |
|---|---|
| `Art/loading/PROMPTS.md` | Prompts for making the pictures |
| `Art/loading/raw/` | Source pictures (png, jpg, jpeg or webp) |
| `Art/loading/cutout.py` | Turns the sources into game art. Needs Python with Pillow |
| `Data/UI/loading/` | Finished PNGs the game loads. Made by the script, so don't edit by hand |
| `Source/DatacenterTycoon/TycoonCover.cpp` | Draws the loading screen |
| `Source/DatacenterTycoon/TycoonPlayer.cpp` | `ShowCover` and `TickCover`: when it opens and closes |

## 1. Look at the pictures first

Open every new picture before running the script. The script handles everything in `raw`, so a picture that shouldn't be in the game has to be moved out of that folder first.

**Content.** Characters wear normal clothes. No sexualised pictures, and above all none of anyone who is, or may be, a real person.

**Character (`_fg`)**
- Portrait, about 3:4, one person, waist-up to mid-thigh.
- Flat bright green background (`#00FF00`), with no shadow, gradient or floor. A picture that is already transparent also works.
- No green on the person or on what they hold, because it would turn see-through.
- Whole head and both arms inside the frame. The bottom edge cuts off the body.

**Scene (`_bg`)**
- Wide 16:9, no people in focus.
- Detail at the left and right, calmer in the middle. The character stands just right of centre, and the logo and tip cover the lower left.

## 2. Name the files

- `<name>_bg.jpeg` is the scene.
- `<name>_fg.jpeg` is the character.
- Several versions of a character are fine: `<name>_fg1`, `<name>_fg2`. The game picks one at random each time.

Both halves need the same `<name>`. A scene without a character, or the other way round, never shows.

## 3. Run the script

From the project folder:

```powershell
python Art/loading/cutout.py
```

For a scene, it crops to 16:9 and resizes to 1920 x 1080.

For a character, it:
1. Measures how much greener each pixel is than its red and blue, and reads the strength of the backdrop from the top of the picture.
2. Makes green pixels transparent, with a soft step in between for hair and edges.
3. Trims the edge by a pixel, blurs it slightly and lowers leftover green, so there is no green rim.
4. Crops to the character and scales it to 1300 pixels high.
5. If the subject is cut off at both sides (like a car), pushes it to the left of the screen and fades the cut on the right.

It prints `made <name>` for each file and warns if half of a pair is missing.

**Careful:** it also deletes any PNG in `Data/UI/loading` whose source is no longer in `raw`. Keep the sources there.

## 4. Check the cut-out

Put the character on a strong colour such as magenta and look at the hair, fingers and edges:

```powershell
python -c "from PIL import Image; f=Image.open('Data/UI/loading/NAME_fg.png'); b=Image.new('RGBA', f.size, (255,0,255,255)); b.alpha_composite(f); b.convert('RGB').save('Saved/Shots/cutout_check.png')"
```

| Problem | Fix |
|---|---|
| Green rim or green left in the hair | Lower `hi` in `cut()` (now `key * 0.7`) |
| Holes in the person | Raise `lo` in `cut()` (now `key * 0.25`), or make the picture again without green on the person |
| `no plain green background found` | The backdrop isn't flat green. Make the picture again |

Changes to `cut()` affect every character, so look at the others again afterwards.

## 5. Check it in the game

Always test with a copy of the save, never the real one:

```powershell
Copy-Item Saved/SaveGames/tycoon.json Saved/SaveGames/try_loading.json
```

```powershell
& "C:\Users\Magnus\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\DatacenterTycoon.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -DtMenuShot "-DtSave=$PWD\Saved\SaveGames\try_loading.json"
```

The game goes through the menus, takes pictures and closes by itself. Look at `menu_loading.png` and `menu_loading_1.png` to `menu_loading_4.png` in `Saved/Shots`.

- The order is random and this takes five pictures, so with more than five people the new one may be missing. Run it again if so.
- The log in `Saved/Logs` has a line starting `[Load] order:` with everyone in the rotation. A name missing there means its pair is incomplete.
- To test the whole way from opening the game, use `-DtOpen` instead of `-DtMenuShot`. It saves `open_*.png`.

## How the game shows it

- It finds every `*_bg.png` in `Data/UI/loading` that has a matching `*_fg*.png`.
- The order is shuffled each time. Everyone appears once before anyone comes back.
- Each person shows for 3 seconds (`SceneTime`) with a 0.35 second fade (`FadeTime`). At least three people are shown, and more if loading is slow.
- The scene is drawn as a tilted panel that leans the other way for every other person, with a slow zoom.
- The character stands at 56% of the screen width and 90% of its height, with the feet end just below the edge, and drifts against the scene.
- The logo, tip and loading text are drawn on top.
- Opening the game shows only black until the menu is ready. The pictures come when the player enters a game. Keep it that way.
