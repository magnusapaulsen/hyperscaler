# Hyperscaler

![Hyperscaler loading screen](Art/loading/jensen_loading.png)

**It starts with one PC in your mom's garage. It ends with a superintelligence, and whatever it decides to do with the rest of us.**

Build your first computer by hand and put it to work. Spend what it earns on better graphics cards, until the garage is too hot to stand in. Move to a warehouse and fill it with roaring GPU rigs. Then take the keys to a spotless white datacenter, hire a crew, line up rack after rack of AI servers, and train models that get a little smarter every time.

You could stop at a chatbot. You won't.

## Download & Play (Windows)

**[Download the latest version](https://github.com/magnusapaulsen/hyperscaler/releases/latest)**

1. Download `Hyperscaler-Windows.zip`.
2. Right-click it and choose **Extract All**.
3. Open the `Hyperscaler` folder inside and run `DatacenterTycoon.exe`.

You don't need Unreal Engine or anything else from this page. You do need 64-bit Windows and a graphics card that supports DirectX 12.

Windows may warn you about an unknown publisher, because the game isn't signed. Choose **More info**, then **Run anyway**.

## Core loop

### The garage: build it yourself
1. **Order parts** on your laptop and unpack them when they land by the door.
2. **Build the PC** on the workbench: processor, cooler, memory, storage, graphics card, power supply.
3. **Plug it in.** Run the power and network cables across the floor yourself.
4. **Put it to work** hosting websites, rendering, mining crypto or running AI jobs.
5. **Buy something faster.** Repeat until the power and the heat say stop.

### The warehouse: go bigger
6. **Build rigs** with up to eight cards each, and move up to workstation GPUs.
7. **Fight the heat.** Hot machines slow down, so bring in industrial fans and cooling units.
8. **Save up** for the building where it all gets serious.

### The datacenter: train your own AI
9. **Hire engineers.** They unpack, build, rack and cable everything, so you can think bigger.
10. **Design your servers and racks** on the laptop and order them by the truckload.
11. **Found an AI company** and open the Lab, a map of 24 models to train.
12. **Choose your path.** Start with a small language model, then branch into images, video, audio, reasoning, code and agents. Some branches pay well and lead nowhere.
13. **Train it.** Pick the training data and give it your servers. More machines, colder air and faster switches all finish the run sooner.
14. **Release it.** Sell access for the most money, or give the weights away for fame and faster training on everything that follows.
15. **Keep going:** frontier models, general intelligence and finally **superintelligence**, the last model you will ever have to train.

## Features

- Build PCs, GPU rigs and servers out of parts that have to fit together.
- Run real cables with real lengths, from the machine to the wall.
- Balance power, heat and bandwidth as every building fills up.
- Pick the right hardware for the job: a great mining card isn't always a great AI card.
- Trade crypto on the side while your machines work.
- Watch your engineers turn a truck full of boxes into a humming server hall.
- Go from a warm, cluttered garage to a cold white hall with no windows.

## Run from source (UE 5.9)

You need Windows and Unreal Engine 5.9. The repo uses Git LFS, so run `git lfs install` before you clone it.

- **In the editor:** open `DatacenterTycoon.uproject` and press Play.
- **With the launcher:** run `Play.bat`. Change the `UE` path inside it if your engine is installed somewhere else.

### Package a Windows build

```bat
"<UE path>\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="<repo path>\DatacenterTycoon.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -package -archive -archivedirectory="<repo path>\Build\WindowsShipping"
```

The build ends up in `Build/WindowsShipping`, which Git ignores.

### Project structure

```text
Art/                      Source art, including the loading screen pictures
Config/                   Unreal project settings
Content/                  Unreal assets
Data/                     Parts list, prices and the in-game interface
Source/DatacenterTycoon/  C++ game code
Tools/                    Import and asset scripts
DESIGN.md                 Design notes
```

Parts, prices and scores are in `Data/Parts.csv`, so you can change the balance without touching the code.

### Test flags

Add these when starting the game from source. Runs with a `-Dt` flag don't save unless you also pass `-DtSave=<file>`.

- `-DtRulesTest` checks that every graphics card boots where it's sold, cable reach, and the recycling loop.
- `-DtEcoTest` checks that every way of earning money pays for itself at each location.
- `-DtLateTest=1 -DtSave=<file>`, then `=2`, checks the late game and the menus.
