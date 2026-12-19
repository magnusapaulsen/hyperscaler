# Hyperscaler: Design and Roadmap (draft v0)

Single-location, first-person build-and-run tycoon in UE5. Core fantasy: you assemble real hardware by hand, plug it in, and watch it earn.

## Core loop
1. Order parts on the **laptop** (shop UI) -> boxes arrive at the delivery spot.
2. Assemble at the **workbench** (grab part -> snap to slot: CPU, RAM, GPU, PSU, risers, frame).
3. Place the finished machine on a shelf/rack, run power + network cable.
4. Open the laptop -> assign a **workload** -> earn cash/hour.
5. Reinvest. Hit power/heat/space limits -> upgrade the building.

## Locations (progression)
Garage -> small warehouse -> big warehouse -> datacenter hall -> gigafactory.
Same scene tech: each tier is a bigger "room" unlocked/swapped in, with more power capacity, cooling, floor area. Everything stays inside one building (no exterior).

## Hardware tiers
- T1 Used office PC / gaming PC (1-2 GPUs)
- T2 Open-air mining-style rigs (4-6 GPUs, risers, multiple PSUs)
- T3 Prosumer workstation GPUs (RTX 3090/4090 class), rackmount chassis
- T4 Server platforms (EPYC/Xeon, ECC RAM, 4U 8-GPU boxes), 10/25GbE
- T5 Datacenter accelerators (A100/H100/B200 class), NVLink, InfiniBand, liquid cooling
- T6 Rack-scale / pod systems (NVL72-style), gigafactory scale
Use fictional-but-plausible brand names to avoid trademark issues, real-ish specs for realism.

## Ways to earn (unlocked by hardware)
| Income | Needs | Notes |
|---|---|---|
| CPU/general compute rental | any PC | low, steady |
| Render farm jobs | GPU | per-job payouts, deadlines |
| Crypto-style hashing | GPUs | volatile payout, power-heavy (fits rigs) |
| Cloud GPU rental (spot/on-demand) | GPUs + network | demand fluctuates |
| Web/app hosting, storage | CPU, disks, bandwidth | needs uptime, SLAs |
| Inference API hosting | GPUs w/ enough VRAM | per-token revenue, latency matters |
| Fine-tuning jobs for clients | multi-GPU | long jobs, big payout |
| Own model training | lots of GPU + storage | long-term: train a model, then sell its API / license it |

## Systems
- **Power**: breaker panels, circuits, PSU draw, electricity bill; overloading trips breakers.
- **Heat/cooling**: fans -> AC units -> hot/cold aisle -> liquid cooling. Overheating throttles, then damages.
- **Network**: switches, cabling, bandwidth caps per workload.
- **Storage**: drives/arrays both as parts stock and as sellable/required capacity for datasets and models.
- **Reliability**: parts fail; dust; cable mistakes. Hire **technicians** (auto-repair), **electricians** (power installs/upgrades), later **sysadmins** (auto-assign workloads).
- **Economy**: market demand and price curves, hardware price drops/new releases over game time.
- **Save/load**, offline-progress (simple).

## Art direction (decided)
Target look: **PC Building Simulator / Electrician Simulator**, in a consistent stylized finish. First person, readable hardware and props: bevelled shapes, strong silhouettes, matte materials with soft surface textures (concrete, wood, cardboard, ...; see `Art/textures` and `Tools/create_look_material.py`). Lighting defaults to the cheap setup without Lumen; F7 toggles the old lighting and F6 the textures for comparison. Every object (doors, shelves, breakers, furniture) must read as the real thing and match the others in style; no bare boxes next to detailed models. Room props are built in `Art/blender/props.py`.

Lighting per location (a core part of the progression feel):
| Location | Mood | Lighting |
|---|---|---|
| Garage | Normal, homely, a bit cluttered | Ordinary ceiling light plus a desk lamp, warm, well lit like a real garage workshop. Not dark |
| Small warehouse | Normal, utilitarian | Evenly lit industrial fixtures, concrete, shelving. Normal brightness |
| Big warehouse | Normal, cleaner | More fixtures, cooler light, first racks |
| Datacenter | Severance: sterile, dystopian, uncanny | Fully white, shadowless, flat overhead panels, endless symmetrical corridors, pale off-white and mint surfaces, no windows, constant low hum, rows of identical racks, very little color except status LEDs |
| Gigafactory | Severance, scaled up | Same look at enormous scale: vanishing-point aisles, repeated modules, no decoration, the feeling you never leave |
The jump from a warm, human garage to a cold, windowless white hall is the story of the game. Lighting is data-driven per location (color, intensity, shadow strength, exposure, fog/ambient) so upgrading a building visibly changes the mood. Datacenter audio: HVAC drone, fan hum, distant clicks, no music or very sparse.

## Build depth (play it like real life)
The player assembles everything, at every scale, with real compatibility rules.
1. **Desktop PC:** case, motherboard (socket, chipset, form factor), CPU, cooler and thermal paste, RAM (DDR generation, slot count), storage (SATA and NVMe), GPU, PSU (wattage, connectors, modular cables), case fans, cables (24-pin, EPS, PCIe, SATA, front panel). Then POST, BIOS, OS and driver install.
2. **Mining-style open rigs:** frame, risers, multiple PSUs, 4-6 GPUs, power budget and breaker limits.
3. **Rackmount servers:** 1U/2U/4U chassis, dual-socket boards, ECC registered RAM, drive backplanes, HBAs/RAID, NICs, BMC/IPMI, rails, mounting into racks.
4. **Multi-node and GPU servers:** 2U4N sled chassis, 8-GPU baseboards (PCIe and SXM/OAM style), NVLink/Infinity Fabric, high-speed interconnect.
5. **Racks and cluster:** PDUs, top-of-rack switches, structured cabling (copper, DAC, fiber), patch panels, UPS, hot/cold aisle containment, CRAH units, then liquid cooling with CDUs.
6. **Software layer:** BIOS and firmware, OS, drivers, cluster scheduler, monitoring dashboards; workloads run on what you actually built.

Cabling is manual. A PC needs a power cable to an outlet and an ethernet cable to a router or switch; a rack needs a power feed to its busway tap and fiber to the overhead drop. Cables are bought in set lengths, reach their full printed length, measured the tightest way round obstacles (floor A* plus string pulling, independent of how the player walked). The visible cable is a rope simulation: spare length droops and lies on the floor, and near the end of its reach it pulls taut (no anchor points; clamps may come later). No tripping over cables.

Heat (see `TycoonHeat.cpp`): powered machines warm the building. Above 30 C they earn less, down to 60% at 45 C. The garage is cooled with box fans and a window AC, the warehouse with drum fans and standing industrial ACs (all with their own cord, counting against the circuit), and the datacenter with the eight cooling units on the far wall (press E to switch one on) and liquid cooling kits that take a rack's heat out of the air.

Bandwidth (see `TycoonLate.cpp`): PCs on ethernet share the building's internet line (upgraded on CrewUp). Servers share their rack's switch, and there are three switches. Each job wants a different amount; a full link scales income down.

Technicians (`TycoonStaff.cpp`) walk the floor, and carry anything ordered assembled to a rack slot or a free outlet.

Endgame: the Lab app on the laptop. Three training runs on racked servers with 48 GB+ cards, each paying royalties once released. Training past 100% raises quality up to 160%. Releasing the third is the ending; play continues.

Tests: `-DtLateTest=1 -DtSave=<file>` then `=2` covers the four systems above plus the menus. Any run with a `-Dt` flag and no `-DtSave=` has saving turned off.

Income paths: web hosting (CPU + RAM + storage, no GPU), crypto (each card's Mine score x coin price), rendering (Render score) and AI (AI score, with VRAM on the biggest single card as both the gate and a multiplier). Scores are per card in `Data/Parts.csv`. `-DtEcoTest` builds a reference machine for each path at each location and fails if one stops paying for itself in a similar time or is no longer best at its own job; run it after touching prices, scores or formulas. Loose parts sell for 60% so players can pivot.

Compatibility rules are real: socket/chipset, RAM type and capacity, PCIe lanes and slot width, physical clearance, PSU wattage and connector types, power per circuit, thermals and airflow, network bandwidth. Wrong or incompatible choices fail in believable ways (no POST, throttling, tripped breaker).

## Hardware catalog: multiple vendors
GPUs from NVIDIA, AMD and Intel across gaming, workstation and datacenter segments, in `Data/GPUs.csv` (32 cards, unlock stage per location). Prices and ComputeScore are game-balance placeholders. Real brand names are used while prototyping; a commercial release would need licensing or fictional names. Every component class listed under Build depth gets the same treatment (CPUs, motherboards, RAM, storage, PSUs, cases, chassis, NICs, switches, PDUs, cooling).

## Technical plan (UE5)
- Engine: UE 5.5+ (latest stable from the launcher), C++ project with Blueprint for UI/content glue.
- Rendering: Lumen + Nanite, PBR hardware materials (brushed metal, PCB, RGB emissive). Realism comes from materials, lighting and clean models.
- Interaction: first-person pawn, grab/snap system (socket-based slots with compatibility checks), cable tool (spline mesh).
- Data-driven: parts and workloads defined as DataTables / DataAssets (CSV/JSON -> import), so balance is editable without code.
- UI: UMG laptop screen rendered onto an in-world mesh (render target) with a "zoom in" mode.
- Assets: start with greybox/primitives generated by script; swap in higher-quality meshes (Quixel/Fab free assets, or hand-modelled) per part category.

## Milestones
0. **Setup**: UE installed, MCP server connected, empty C++ project, version control.
1. **Greybox garage**: first-person movement, desk, one PC with a stub "rent compute -> cash" loop, HUD cash counter.
2. **Assembly**: workbench, part grabbing, slots, compatibility, build one PC by hand.
3. **Laptop shop + inventory**: buy parts, boxes spawn, stock storage.
4. **Power/network/placement**: shelves, cables, breakers, electricity bill.
5. **Workloads v1**: CPU rental + render jobs, assignable from laptop.
6. **Rigs + GPU tiers**: open-air rigs, risers, multi-PSU, hardware tier tree.
7. **Warehouse upgrade**: expand space, cooling, racks.
8. **Staff**: technicians and electricians with AI jobs.
9. **Model training/inference** end-game + datacenter/gigafactory tiers.
10. **Art pass, audio, balance, save/load, polish.**

## Open questions (decide as we go)
- Real-time economy vs. day/night turns?
- Controller/keyboard only, or VR later?
- Real brands for release need licensing (decided: real names while prototyping)

## Decided 2026-12-17

- **Building:** no minigames. Pick a part from the tray and it fits itself with a short animation; once you have booted a kind of machine, parts go in instantly and you can auto-build. Technicians can do it for you.
- **GPU tiers:** every gaming card is sold in the garage (and powerable there). Warehouse adds workstation cards and 8-card rigs. Datacenter adds server cards. For comparable cards price goes Intel < AMD < Nvidia, and Nvidia is only about 10% ahead at AI. Server cards are weak at rendering on purpose.
- **Orders:** PartHaus has a cart. Several things arrive as one package that opens into stacked boxes. Unpacking leaves cardboard, which is flattened, carried in stacks and dropped in the recycling bin.
- **Startup:** main menu first, then a loading screen until the game is ready.
- **Datacenter look:** Severance-like. White, deep green carpet, fluorescent grid, almost no other colour.
- **Tests:** `-DtRulesTest` checks that every GPU boots where it is sold, cable reach, and the cart-to-bin loop.
