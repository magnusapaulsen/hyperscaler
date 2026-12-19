# Hyperscaler

![Jensen Huang loading screen](Art/loading/jensen_loading.png)

Hyperscaler is a single-location, first-person build-and-run tycoon prototype built in Unreal Engine 5. The core fantasy: order real-ish computer parts, assemble machines by hand, wire them up, and turn them into a money-making compute setup.

> Status: early prototype (work in progress).

## Core loop

1. **Order parts** on the in-world laptop (shop UI) — boxes arrive at the delivery spot.
2. **Assemble** at the workbench by snapping parts into the right slots (CPU, RAM, GPU, PSU, risers, frame, etc.).
3. **Place and connect** finished machines on shelves/racks, then run power and network cables.
4. **Assign work** from the laptop (hosting, rendering, crypto, AI/inference, training) and earn cash.
5. **Reinvest** and scale up while dealing with power, heat, space, and network limits.

## Features (current / in progress)

- First-person interaction with physical part pickup/snap building.
- Data-driven parts and economy (`Data/` CSV/DataTable-driven content).
- Multiple hardware tiers, from desktop PCs and GPU rigs to rackmount/datacenter gear.
- Power, heat/cooling, bandwidth, and reliability systems.
- Cables with physical routing/length constraints.
- Staff (e.g. technicians) to help with build/logistics tasks.
- Progression across locations/scale (garage → warehouse → datacenter-style play).
- GTA-style loading screen art pipeline (`Art/loading/WORKFLOW.md`).
- Save/load and in-game test modes driven by command-line flags.

## Tech

- **Engine:** Unreal Engine 5.9
- **Project type:** C++ gameplay with UE modules/plugins (Enhanced Input, WebBrowserWidget, MCP plugin enabled)
- **Primary module:** `Source/DatacenterTycoon`

## Requirements

- Unreal Engine 5.9 installed (project currently associated with UE 5.9).
- Windows (the included launcher script is a Windows `.bat`).

## Running

### From Unreal Editor

Open `DatacenterTycoon.uproject` in UE 5.9 and play in-editor.

### Playtest launcher (Windows)

`Play.bat` launches the game directly with the local UE 5.9 editor build:

```bat
Play.bat
```

You may need to adjust the `UE` path inside `Play.bat` to match your local Unreal Engine install.

## Project structure

```text
Art/                 Art source assets (including loading-screen workflow/raw art)
Config/              Unreal project config
Content/             Unreal content assets
Data/                Game data (parts/catalog/economy CSVs, UI/loading assets)
Source/DatacenterTycoon/  C++ gameplay code
Tools/               Utility scripts
DESIGN.md            Design notes and roadmap
```

## Data & balancing

Parts and gameplay values are intended to be data-driven (editable without code changes), primarily via files under `Data/` (for example GPU/part catalogs).

## Test / debug flags

The project includes command-line test modes (examples from development notes):

- `-DtRulesTest` — checks GPU boot/location rules, cable reach, and cart-to-bin flow.
- `-DtEcoTest` — economy sanity checks across income paths/locations.
- `-DtLateTest=1 -DtSave=<file>` (then `=2`) — covers late-game systems/menus.
- Runs with a `-Dt*` flag and no `-DtSave=` disable saving.

(See `DESIGN.md` and the `Tycoon*Test.cpp` files for details.)

## Notes

- Real-world brand names may appear during prototyping; a commercial release would require licensing or fictional naming.
- `Saved/`, `Intermediate/`, `DerivedDataCache/`, and `Binaries/` are generated/local folders and are ignored by git.
