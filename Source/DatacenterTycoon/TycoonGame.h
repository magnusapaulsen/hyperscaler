#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TycoonTypes.h"
#include "TycoonActors.h"
#include "TycoonLayout.h"
#include "TycoonLate.h"
#include "TycoonGame.generated.h"

struct FRoom
{
	bool bBuilt = false;
	FVector Origin = FVector::ZeroVector;
	float HX = 0, HY = 0, H = 0;
	float North = 0; // how much further the room goes at its +Y end
	float Far() const { return HY + North; }
	ATycoonProp* BenchPad = nullptr;
	ATycoonProp* Laptop = nullptr;
	ATycoonProp* Breaker = nullptr;
	TArray<ATycoonProp*> Slots;
	TArray<ATycoonProp*> Outlets;
	TArray<ATycoonProp*> Net;
	float Reach = 330.f;
	TArray<FLevel> Levels;
	FString DeliveryName;
	TArray<FVector> Delivery;
	int32 NextDelivery = 0;
	FVector Start = FVector::ZeroVector;
	float Exposure = 9.f;
	FString Name;
};

// A server the player designed, and the rack it comes in if you order it by the rack.
struct FServerDesign
{
	FString Name;
	FName Gpu = FName("nv_h100"), Ram = FName("ram_ddr5_64"), Cpu = FName("cpu_epyc"), Cooler = FName("cool_sp5"), Drive = FName("sto_6");
	FName Chassis = FName("case_node"), Board = FName("mb_server"), Psu = FName("psu_srv");
	int32 Gpus = 8, Rams = 8, Drives = 1;
	int32 Psus = 0; // 0 puts in as many as it needs
	int32 PerRack = 8;
	FName Switch = FName("net_switch_ib");
	bool bLiquid = true;
	FBuildState Make() const;
};

struct FPendingDelivery
{
	double Due = 0;
	TArray<FName> Items; // everything in one order arrives together
	bool bPrebuilt = false;
	FBuildState Prebuilt;
	int32 Kits = 0;     // server kits: this many packages with the same Items, one server in each
	FString KitName;
	int32 Racks = 0;       // whole racks, stood in the row one at a time
	bool bFactory = false; // with the servers already built and in them
	FServerDesign Design;
};


struct FCoinState
{
	double Held = 0.0;
	float Market = 1.f; // price relative to the coin's usual price; also what mining it pays
	float Drift = 0.f;
	TArray<float> Hist;
};

namespace TyCoin
{
	const int32 Num = 3;
	struct FDef { const TCHAR* Name; const TCHAR* Sym; float Base, Jitter, Pull; const TCHAR* Blurb; };
	inline const FDef& Def(int32 i)
	{
		static const FDef D[Num] = {
			{TEXT("GarageCoin"), TEXT("GRG"), 100.f, 0.07f, 0.025f, TEXT("The original. Goes up and down at a reasonable pace.")},
			{TEXT("PizzaToken"), TEXT("PZA"), 12.f, 0.04f, 0.04f, TEXT("Boring and steady. Rarely far from its usual price.")},
			{TEXT("MoonRock"), TEXT("MOON"), 640.f, 0.14f, 0.015f, TEXT("Completely unhinged. Can triple, can crater.")},
		};
		return D[FMath::Clamp(i, 0, Num - 1)];
	}
}

struct FToast
{
	FString Text;
	double Time = 0;
};

UCLASS()
class ATycoonGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ATycoonGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	double Cash = 600.0;
	int32 Stage = 0;
	float TestSupply = 0.f;      // scripted tests add or take away power with this
	float PotentialDraw = 0.f;   // what everything that is plugged in and switched on wants, breaker tripped or not
	bool bTripped = false;
	FCoinState Coin[TyCoin::Num];
	// GarageCoin, the first of the three
	float& Market = Coin[0].Market;
	double& Coins = Coin[0].Held;
	TArray<float>& PriceHist = Coin[0].Hist;
	int32 MineCoin = 0; // what the mining machines are pointed at
	bool bAutoMine = true, bAutoSell = false; // Kev's two jobs
	float KevAt = 20.f;                // percent above the usual price before Kev sells
	double SellAt[TyCoin::Num] = {};   // or a price of your own for a coin; 0 is none
	FString News;
	int32 Techs = 0;
	bool bTrader = false;
	float TestHeatWatts = 0.f; // scripted tests only
	float CoinPrice(int32 i = 0) const { return TyCoin::Def(i).Base * Coin[i].Market; }
	double WalletUsd() const { double V = 0; for (int32 i = 0; i < TyCoin::Num; i++) V += Coin[i].Held * CoinPrice(i); return V; }
	float CoinVsUsual(int32 i) const; // today's price against the average of the chart
	void BuyCoins(double Usd, int32 i = 0);
	void SellCoins(double Frac, int32 i = 0, bool bQuiet = false);
	void HireTech(int32 Delta);
	// hiring is one payment up front, and only once you have moved out of the garage
	static const int32 TechCost = 15000, TraderCost = 10000;
	void SyncStaff();
	void ToggleTrader();
	void TickMarket();
	// what Kev has sold since he last said something, and when that was: he sums it up instead of reporting every sale
	double KevSold = 0.0, KevMonth = 0.0, KevQuiet = 0.0, KevMoved = 0.0;
	int32 KevSales = 0, KevCoin = 0;
	float Demand = 1.f;
	float TotalWatts = 0.f;
	float RoomTemp = 20.f;
	float HeatEarn = 1.f; // share of their income machines make at this temperature
	bool bWarnedHeat = false;
	void TickHeat(float DT, float MachineWatts);
	int32 HeatStage = 0; // the location RoomTemp belongs to
	float CoolLoad = 0.f, CoolCap = 0.f; // datacenter: watts into the air, and what the cooling units can take
	int32 CrahOn = 0;
	static const int32 MaxCrah = 16; // eight units along the wall, then a chiller on the roof for each of them
	int32 CrahCost() const { return CrahOn < 8 ? 30000 * (CrahOn + 1) : 400000; }
	float CrahWatts() const { return Stage == 2 ? FMath::Min(CrahOn, 8) * 3000.f + FMath::Max(0, CrahOn - 8) * 25000.f : 0.f; }
	bool BuyCrah();
	// bandwidth
	int32 NetPlan[3] = {0, 0, 0};
	float PcNeed = 0.f;
	bool bWarnedNet = false;
	void MeasureLinks(const TArray<APCBuildActor*>& Ms);
	bool BuyNetPlan();
	// your own models
	TArray<TyLab::FOut> Models;
	TArray<TyLab::FRun> Runs;
	TyLab::FPlan Plan; // what is being put together in the lab right now
	FString Company;        // empty until you have started one
	int32 CompanyTheme = 0; // logo and what the models are called
	void StartCompany(int32 InTheme, const FString& InName);
	float TrainRate = 0.f;
	int32 TrainCount = 0;   // servers that could be training
	int32 TrainTake = 0;    // how many of them the runs get
	int32 TrainServers = 0; // how many are at it
	bool TrainsOn(const APCBuildActor* M) const;
	int32 TrainReady() const;
	int32 TrainFree(int32 Except = -1) const;
	void ShareServers();
	const TyLab::FOut* BestModel(int32 Node) const;
	bool HasNode(int32 Node) const;  // released it, or a bigger one of the same
	bool NodeOpen(int32 Node) const; // everything it builds on is released
	FString NodeName(int32 Node) const;
	float StartQuality(const TyLab::FPlan& P) const;
	FString WhyNotTrain(const TyLab::FPlan& P) const;
	FString FreshModelName(const TyLab::FPlan& P) const;
	bool StartTraining(const TyLab::FPlan& P);
	bool ReleaseModel(int32 i, bool bOpen);
	bool OpenModel(int32 i); // open up one that was closed; there is no way back
	bool CancelRun(int32 i);
	int32 OpenCount() const;
	float Fame() const;      // more customers, thanks to the models you gave away
	float Helpers() const;   // faster training, likewise
	bool Undercut(int32 i) const; // an open model as good as this one takes its customers
	float ModelEarns(int32 i) const;
	float Royalties() const;
	void TickTraining(float DT, float AllRate);
	// the end of the map
	bool HasWon() const { return HasNode(TyLab::Find(TEXT("asi"))); }
	float PotentialWatts = 0.f;
	float TotalIncome = 0.f;
	float PowerCost = 0.f;
	double Lifetime = 0.0;
	TArray<FToast> Msgs;
	int32 PcCounter = 0, ServerCounter = 0;
	// how many times the electrician has been out, per location; the wiring only takes so much
	int32 ElecJobs[3] = {};
	// One main breaker per building: all the power there is, and what each visit from the electrician adds.
	static float Supply(int32 InStage) { const float W[3] = {3000.f, 40000.f, 250000.f}; return W[FMath::Clamp(InStage, 0, 2)]; }
	// after the first two visits the datacenter gets its own lines from the power plant
	static float SupplyAdd(int32 InStage, int32 Job = 0) { const float W[3] = {1500.f, 20000.f, 250000.f}; return InStage == 2 && Job >= 2 ? 2000000.f : W[FMath::Clamp(InStage, 0, 2)]; }
	static int32 MaxElecJobs(int32 InStage) { return InStage == 2 ? 10 : 2; }
	static int32 ElecCost(int32 InStage, int32 Job) { const int32 C[3] = {400, 2500, 15000}; return InStage == 2 && Job >= 2 ? 500000 : C[FMath::Clamp(InStage, 0, 2)]; }
	// gives a finished machine a name if it has none, or if another machine has taken the one it had
	void EnsureName(APCBuildActor* M);
	// stands a new rack in the next free rack space, next to the others. False if there is none.
	bool InstallRack() { return StandRack(false) != nullptr; }
	class ARackActor* StandRack(bool bQuiet);
	// whole racks, designed and ordered on the laptop
	int32 FreeSpaces() const;
	int64 RackPrice(const FServerDesign& D, bool bFactory) const;
	void SaveDraft();
	bool OrderRacks(int32 Count, bool bFactory);
	bool SpawnRack(FPendingDelivery& P);
	bool FitLiquid();
	struct FRackGroup { FString Key, Plan, Holds; int32 Servers = 0, PlanCount = 8; FName Switch; bool bLiquid = false, bSlow = false; float Watts = 0.f; TArray<class ARackActor*> Racks; };
	TArray<FRackGroup> RackGroups() const; // racks that are the same, together
	void RackAction(const FString& What, const FString& Key, const FString& Arg);
	// what there is no room for yet stays in the truck
	TMap<FName, int32> Truck;
	TMap<FName, double> TruckWait;
	float TruckT = 0.f;
	bool FreeFloor(const FVector& Near, const FVector& Half, FVector& Out) const;
	bool PlaceGoods(FName Id, const FVector& From, int32 Nth);
	void ToTruck(FName Id, int32 Count);
	void TickTruck(float DT);
	void SendBack(FName Id);
	// stands a fan or an air conditioner in the next cooling bay of the warehouse and plugs it in
	bool InstallCooler(FName Id);
	bool bSaveEnabled = false;
	float SaveT = 0.f;
	void SaveGame();
	bool LoadGame();
	void NewGame();
	bool bBoughtAny = false, bCasePlaced = false, bBooted = false, bPlaced = false;
	FRoom Rooms[3];

	const FRoom& CurRoom() const { return Rooms[Stage]; }
	float Capacity() const;
	void Notify(const FString& Text);
	bool BuyPart(FName Id);
	// the shopping cart on PartHaus
	TMap<FName, int32> Cart;
	void CartAdd(FName Id, int32 Delta);
	void CartSet(FName Id, int32 Count);
	static const int32 MaxCart = 999;
	int64 CartTotal() const;
	bool Checkout();
	bool Order(const TArray<FName>& Items, int64 Price);
	int32 UpgradeCost() const;
	// loose parts lying around can be sold second hand
	TArray<class APartActor*> Sellable(FName Id = NAME_None) const;
	static int32 SellPrice(const FPartDef& D) { return D.Price * 6 / 10; }
	bool SellPart(FName Id);
	int32 SellParts(FName Id, int32 Count);
	// fans, air conditioners and extension cords that are set up in the room; they can be sold as they stand
	TArray<class ACoolerActor*> Standing(FName Id = NAME_None) const;
	// puts every miner on this coin, whatever each was told before
	void RestackGarage();
	void MineAll(int32 c);
	int32 MinersOn(int32 c) const; // -1 counts all miners
	// whole computers, or an empty case, with everything that is in them
	TArray<APCBuildActor*> SellableMachines() const;
	static int32 MachinePrice(const APCBuildActor* M);
	bool SellMachine(uint32 Id);
	// machines the player has built and booted at least once; these can be ordered assembled
	TArray<FBuildState> Designs;
	void LearnDesign(const FBuildState& B);
	int32 DesignPrice(const FBuildState& B) const;
	// the PCs PartHaus sells ready made, cheapest first
	struct FPrebuiltTier { const TCHAR* Name; float Premium; FBuildState State; int32 Price; };
	static const TArray<FPrebuiltTier>& PrebuiltTiers();
	bool BuyPrebuilt(int32 Index);
	// you only do the mini-game once per kind of machine: tower PC, open rig, server
	bool KnowsBuild(const APCBuildActor* B) const;
	// puts up to MaxParts loose parts from around the case into it, best first; returns how many went in
	int32 AutoAssemble(APCBuildActor* B, int32 MaxParts);
	bool Upgrade();
	bool BuyBreaker();
	void ResetBreaker();
	void AutoWorkload(APCBuildActor* M);
	void CycleWorkload(APCBuildActor* M);
	float EvalWorkload(const FMachineStats& S, int32 Idx, float& OutWatts, int32 CoinIdx = -1) const;
	int32 CoinFor(const class APCBuildActor* M) const;
	bool PlaceMachineAt(APCBuildActor* M, const FVector& Loc, const FRotator& Rot);
	void Unplug(APCBuildActor* M);
	// works out what has power and internet from the cables that are plugged in
	void SyncCables();
	bool ConnectRack(class ARackActor* R, bool bQuiet = false);
	void RefreshOutlet(ATycoonProp* P);
	TArray<FPendingDelivery> Pending;
	// servers the player designed, and the one on the drawing board
	TArray<FServerDesign> Servers;
	FServerDesign Draft;
	bool OrderServers(const FServerDesign& D, int32 Count);
	int32 KitCounter = 0;
	bool SpawnKit(FPendingDelivery& P); // false if the loading bays are full
	// what the engineers are short of, in words; empty when they have all they need
	FString StaffNeed;
	struct FCrewCount { int32 Coming = 0, Boxes = 0, Building = 0, Waiting = 0, Slots = 0, Ready = 0; int32 Switches = 0, Power = 0, Fiber = 0, NoPower = 0; } Crew;
	// switches, power feeds and fibers the racks still need before this many more servers can run; FCrewCount holds what is in stock
	void RackNeeds(int32 More, int32& Switches, int32& Power, int32& Fiber) const;
	void TickCrew(float DT);
	TMap<FName, int32> RackKit(int32 More) const;
	int32 NewlyRacked = 0;
	float CrewT = 0.f, NeedT = 0.f;
	// one workbench for each engineer
	UPROPERTY() TArray<class ARoomActor*> Benches;
	int32 BenchesOwned = 1;
	FVector BenchAt(int32 i) const;
	void SyncBenches();
	bool BenchFree(int32 i, const AActor* Ignore = nullptr) const;
	// the cables that fill up the trays in the hot aisles, and the lights on the servers
	UPROPERTY() TArray<class ARoomActor*> AisleCables;
	TArray<uint32> AisleHash;
	void SyncAisles();
	void BlinkServers(float DT);
	void TurnFans(float DT);
	float BlinkT = 0.f;
	UPROPERTY() TArray<class ADockDoor*> Docks;
	bool bUnboxed = false;
	TArray<APCBuildActor*> GetMachines() const;
	FString Objective() const;
	void ApplyExposure();
	void ApplyLook();
	bool bCheapLight = true;
	UPROPERTY() class APostProcessVolume* LookVolume = nullptr;
	void TeleportPlayers();
	FString StageName() const;
	float MenuView(class ACameraActor* Cam, double T) const; // returns the fade

private:
	void BuildRoom(int32 S);
	void BuildGarage();
	void BuildWarehouse();
	void BuildDatacenter();
	void MakeFurniture(FRoom& R, FPrimBatch& B, FVector Bench, FVector Laptop, FVector Deliv, FVector Breaker, FLinearColor Wood, bool bBenchAlongY = false);
	ATycoonProp* AddOutlet(FRoom& R, FVector Loc, FVector Facing, float Cap, int32 Sockets, bool bPedestal);
	ATycoonProp* AddNet(FRoom& R, FVector Loc, FVector Facing, int32 Ports, bool bFiber = false);
	void SpawnDelivery(const TArray<FName>& Items);
	bool SpawnPrebuilt(const FBuildState& Design);
	void AddRect(FVector Loc, float W, float Hh, float Cd, FLinearColor Col, float Atten);
	void AddPoint(FVector Loc, float Cd, FLinearColor Col, float Atten);
	void MoveEverything(int32 From, int32 To);
	float Accum = 0.f;
	bool bAutoTest = false;
	float AutoT = 0.f;
	int32 AutoIdx = 0;
	TArray<TPair<float, TFunction<void()>>> AutoSteps;
	APCBuildActor* BuildTestPC(bool bFrame, bool bFinish, FVector Loc, FRotator Rot);
	void SetupAutoTest();
	void SetupFeelTest();
	void SetupRoomShots();
	void SetupUITest();
	void SetupSaveTest(int32 Phase);
	void SetupServerTest(int32 Phase);
	void SetupHeatTest(int32 Phase);
	void SetupEcoTest();
	void SetupRulesTest();
	void SetupLateTest(int32 Phase);
	void SetupLookTest(const FString& Label);
	void SetupLayoutTest();
	void SetupRound4Test();
	void SetupRound5Test();
	void SetupRound6Test();
	void SetupRound9Test(int32 Phase); void SetupRoom9Shots(); void SetupHallTest(int32 Want); void SetupRound10Test(int32 Phase); void SetupRound7Test(); void SetupRound8Test(bool bSaved); void SetupInnerShots(); void SetupHudShots();
	void SetupMenuArt();
	void SetupMenuShots();
	void SetupOpenTest();
	void TickLookTest(float DT);
	class ACameraActor* TestCamActor = nullptr;
public:
	void TestCam(FVector Loc, float Yaw, float Pitch);
	void TestLook(FVector Loc, FVector At);
	void TestShot(const FString& Name);
};
