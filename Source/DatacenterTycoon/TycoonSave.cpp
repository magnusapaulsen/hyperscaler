// Autosave and load. The whole game is a small JSON file in Saved/SaveGames.
#include "TycoonGame.h"
#include "TycoonLayout.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "TycoonPlayer.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

FVector DeliverySpot(UWorld* W, FRoom& R); // TycoonGame.cpp

namespace TySave
{
	// Outlet numbers from before the wire rack: bench, wall, 2 shelf, window, 4-6 shelf, then extension cords.
	static int32 OldGarageOutlet(int32 i) { return i == 2 || (i >= 4 && i <= 6) ? -1 : i >= 7 ? i + 2 : i; }

	using FObj = TSharedPtr<FJsonObject>;
	using FVals = TArray<TSharedPtr<FJsonValue>>;

	static FString Path()
	{
		FString P;
		if (FParse::Value(FCommandLine::Get(), TEXT("DtSave="), P)) return P;
		return FPaths::ProjectSavedDir() / TEXT("SaveGames/tycoon.json");
	}

	static void PutPlace(const FObj& O, const FVector& L, float Yaw)
	{
		O->SetNumberField(TEXT("x"), L.X);
		O->SetNumberField(TEXT("y"), L.Y);
		O->SetNumberField(TEXT("z"), L.Z);
		O->SetNumberField(TEXT("yaw"), Yaw);
	}
	static FVector GetLoc(const FObj& O) { return FVector(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y")), O->GetNumberField(TEXT("z"))); }
	static FRotator GetRot(const FObj& O) { return FRotator(0, O->GetNumberField(TEXT("yaw")), 0); }

	static void PutNames(const FObj& O, const TCHAR* Key, const TArray<FName>& In)
	{
		FVals A;
		for (FName N : In) A.Add(MakeShared<FJsonValueString>(N.ToString()));
		O->SetArrayField(Key, A);
	}
	static TArray<FName> GetNames(const FObj& O, const TCHAR* Key)
	{
		TArray<FName> Out;
		const FVals* A = nullptr;
		if (O->TryGetArrayField(Key, A)) for (const auto& V : *A) Out.Add(FName(*V->AsString()));
		return Out;
	}
	static FName ReadName(const FObj& O, const TCHAR* Key)
	{
		FString S;
		return O->TryGetStringField(Key, S) && !S.IsEmpty() ? FName(*S) : NAME_None;
	}
	static void PutName(const FObj& O, const TCHAR* Key, FName N) { O->SetStringField(Key, N.IsNone() ? FString() : N.ToString()); }

	static FObj PutBuild(const FBuildState& B)
	{
		FObj O = MakeShared<FJsonObject>();
		PutName(O, TEXT("case"), B.Case);
		PutName(O, TEXT("board"), B.Board);
		PutName(O, TEXT("cpu"), B.Cpu);
		PutName(O, TEXT("cooler"), B.Cooler);
		PutNames(O, TEXT("rams"), B.Rams);
		PutNames(O, TEXT("gpus"), B.Gpus);
		PutNames(O, TEXT("storages"), B.Storages);
		PutNames(O, TEXT("psus"), B.Psus);
		PutNames(O, TEXT("history"), B.History);
		return O;
	}
	static FBuildState GetBuild(const FObj& O)
	{
		FBuildState B;
		B.Case = ReadName(O, TEXT("case"));
		B.Board = ReadName(O, TEXT("board"));
		B.Cpu = ReadName(O, TEXT("cpu"));
		B.Cooler = ReadName(O, TEXT("cooler"));
		B.Rams = GetNames(O, TEXT("rams"));
		B.Gpus = GetNames(O, TEXT("gpus"));
		B.Storages = GetNames(O, TEXT("storages"));
		B.Psus = GetNames(O, TEXT("psus"));
		B.History = GetNames(O, TEXT("history"));
		B.DropExtraDrives();
		return B;
	}

	static FObj PutPlan(const TyLab::FPlan& P)
	{
		FObj O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("node"), P.N().Key);
		O->SetNumberField(TEXT("want"), P.Want);
		O->SetNumberField(TEXT("data"), P.Data);
		O->SetBoolField(TEXT("moe"), P.bMoe);
		O->SetStringField(TEXT("name"), P.Name);
		return O;
	}
	static void GetPlan(const FObj& O, TyLab::FPlan& P)
	{
		FString Key;
		if (O->TryGetStringField(TEXT("node"), Key)) P.Node = FMath::Max(0, TyLab::Find(Key));
		else
		{
			// before there was a map, a model was a kind and a size
			int32 Kind = 0, Size = 0;
			O->TryGetNumberField(TEXT("kind"), Kind);
			O->TryGetNumberField(TEXT("size"), Size);
			P.Node = TyLab::FromOld(Kind, Size);
		}
		O->TryGetNumberField(TEXT("want"), P.Want);
		O->TryGetNumberField(TEXT("data"), P.Data);
		O->TryGetBoolField(TEXT("moe"), P.bMoe);
		O->TryGetStringField(TEXT("name"), P.Name);
		P.bMoe &= P.N().bMoe;
		P.Data = FMath::Clamp(P.Data, 0, TyLab::Datas - 1);
	}
	static FObj PutDesign(const FServerDesign& D)
	{
		FObj O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("name"), D.Name);
		PutName(O, TEXT("gpu"), D.Gpu);
		PutName(O, TEXT("ram"), D.Ram);
		O->SetNumberField(TEXT("gpus"), D.Gpus);
		O->SetNumberField(TEXT("rams"), D.Rams);
		PutName(O, TEXT("cpu"), D.Cpu);
		PutName(O, TEXT("cooler"), D.Cooler);
		PutName(O, TEXT("drive"), D.Drive);
		PutName(O, TEXT("switch"), D.Switch);
		O->SetNumberField(TEXT("drives"), D.Drives);
		O->SetNumberField(TEXT("psus"), D.Psus);
		O->SetNumberField(TEXT("perRack"), D.PerRack);
		O->SetBoolField(TEXT("liquid"), D.bLiquid);
		return O;
	}
	static FServerDesign GetDesign(const FObj& O)
	{
		FServerDesign D;
		O->TryGetStringField(TEXT("name"), D.Name);
		if (FCatalog::Find(ReadName(O, TEXT("gpu")))) D.Gpu = ReadName(O, TEXT("gpu"));
		if (FCatalog::Find(ReadName(O, TEXT("ram")))) D.Ram = ReadName(O, TEXT("ram"));
		O->TryGetNumberField(TEXT("gpus"), D.Gpus);
		O->TryGetNumberField(TEXT("rams"), D.Rams);
		auto Id = [&O](const TCHAR* Key, FName& To) { const FName N = ReadName(O, Key); if (FCatalog::Find(N)) To = N; };
		Id(TEXT("cpu"), D.Cpu);
		Id(TEXT("cooler"), D.Cooler);
		Id(TEXT("drive"), D.Drive);
		Id(TEXT("switch"), D.Switch);
		O->TryGetNumberField(TEXT("drives"), D.Drives);
		O->TryGetNumberField(TEXT("psus"), D.Psus);
		O->TryGetNumberField(TEXT("perRack"), D.PerRack);
		O->TryGetBoolField(TEXT("liquid"), D.bLiquid);
		D.PerRack = FMath::Clamp(D.PerRack, 1, 8);
		return D;
	}

	static FObj Read(const FString& File)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *File)) return nullptr;
		FObj O;
		auto R = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(R, O) || !O.IsValid()) return nullptr;
		double V = 0;
		if (!O->TryGetNumberField(TEXT("version"), V) || !O->HasField(TEXT("cash"))) return nullptr;
		return O;
	}
}

void ATycoonGameMode::SaveGame()
{
	using namespace TySave;
	if (!bSaveEnabled) return;
	ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!PC || !PC->GetPawn()) return;
	const FVector Feet = PC->GetPawn()->GetActorLocation() - FVector(0, 0, 85);

	FObj Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("version"), 1);
	Root->SetNumberField(TEXT("layout"), 2);
	Root->SetNumberField(TEXT("hall"), 3);
	Root->SetNumberField(TEXT("benches"), BenchesOwned);
	Root->SetNumberField(TEXT("kevAt"), KevAt);
	for (int32 c = 0; c < TyCoin::Num; c++) Root->SetNumberField(FString::Printf(TEXT("sellAt%d"), c), SellAt[c]);
	Root->SetNumberField(TEXT("cash"), Cash);
	Root->SetNumberField(TEXT("stage"), Stage);
	Root->SetNumberField(TEXT("shelves"), 2);
	Root->SetNumberField(TEXT("garage"), 2);
	for (int32 i = 0; i < 3; i++) Root->SetNumberField(FString::Printf(TEXT("elecJobs%d"), i), ElecJobs[i]);
	Root->SetNumberField(TEXT("coins"), Coins);
	Root->SetNumberField(TEXT("mineCoin"), MineCoin);
	Root->SetBoolField(TEXT("autoMine"), bAutoMine);
	Root->SetBoolField(TEXT("autoSell"), bAutoSell);
	for (int32 c = 1; c < TyCoin::Num; c++)
	{
		Root->SetNumberField(FString::Printf(TEXT("coins%d"), c), Coin[c].Held);
		Root->SetNumberField(FString::Printf(TEXT("market%d"), c), Coin[c].Market);
	}
	Root->SetNumberField(TEXT("market"), Market);
	Root->SetNumberField(TEXT("lifetime"), Lifetime);
	Root->SetNumberField(TEXT("techs"), Techs);
	Root->SetBoolField(TEXT("trader"), bTrader);
	Root->SetStringField(TEXT("news"), News);
	Root->SetBoolField(TEXT("boughtAny"), bBoughtAny);
	Root->SetBoolField(TEXT("unboxed"), bUnboxed);
	Root->SetBoolField(TEXT("casePlaced"), bCasePlaced);
	Root->SetBoolField(TEXT("booted"), bBooted);
	Root->SetBoolField(TEXT("placed"), bPlaced);
	Root->SetNumberField(TEXT("pcCounter"), PcCounter);
	Root->SetNumberField(TEXT("serverCounter"), ServerCounter);
	Root->SetNumberField(TEXT("sens"), PC->Sens);
	Root->SetNumberField(TEXT("temp"), RoomTemp);
	Root->SetNumberField(TEXT("crah"), CrahOn);
	for (int32 i = 0; i < 3; i++)
		Root->SetNumberField(FString::Printf(TEXT("netPlan%d"), i), NetPlan[i]);
	{
		FVals Ms, Rs, Ds;
		for (const TyLab::FOut& M : Models)
		{
			FObj O = PutPlan(M);
			O->SetNumberField(TEXT("quality"), M.Quality);
			O->SetBoolField(TEXT("open"), M.bOpen);
			Ms.Add(MakeShared<FJsonValueObject>(O));
		}
		for (const TyLab::FRun& M : Runs)
		{
			FObj O = PutPlan(M);
			O->SetNumberField(TEXT("done"), M.Done);
			O->SetNumberField(TEXT("base"), M.Base);
			O->SetBoolField(TEXT("told"), M.bTold);
			Rs.Add(MakeShared<FJsonValueObject>(O));
		}
		Root->SetArrayField(TEXT("models"), Ms);
		Root->SetArrayField(TEXT("runs"), Rs);
		Root->SetObjectField(TEXT("plan"), PutPlan(Plan));
		for (const FServerDesign& D : Servers) Ds.Add(MakeShared<FJsonValueObject>(PutDesign(D)));
		Root->SetArrayField(TEXT("servers"), Ds);
		Root->SetObjectField(TEXT("draft"), PutDesign(Draft));
	}
	Root->SetStringField(TEXT("company"), Company);
	Root->SetNumberField(TEXT("companyTheme"), CompanyTheme);
	Root->SetNumberField(TEXT("kevTotal"), KevMonth);
	Root->SetNumberField(TEXT("whouse"), 2);
	{
		FObj T = MakeShared<FJsonObject>();
		for (const auto& KV : Truck) T->SetNumberField(KV.Key.ToString(), KV.Value);
		Root->SetObjectField(TEXT("truck"), T);
	}

	FObj Player = MakeShared<FJsonObject>();
	PutPlace(Player, PC->GetPawn()->GetActorLocation(), PC->GetControlRotation().Yaw);
	Root->SetObjectField(TEXT("player"), Player);

	FVals Hist;
	for (float V : PriceHist) Hist.Add(MakeShared<FJsonValueNumber>(V));
	Root->SetArrayField(TEXT("priceHist"), Hist);

	FVals Orders;
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FPendingDelivery& P : Pending)
	{
		FObj O = MakeShared<FJsonObject>();
		PutNames(O, TEXT("items"), P.Items);
		if (P.bPrebuilt) O->SetObjectField(TEXT("prebuilt"), PutBuild(P.Prebuilt));
		O->SetNumberField(TEXT("kits"), P.Kits);
		O->SetStringField(TEXT("kitName"), P.KitName);
		if (P.Racks > 0)
		{
			O->SetNumberField(TEXT("racks"), P.Racks);
			O->SetBoolField(TEXT("factory"), P.bFactory);
			O->SetObjectField(TEXT("rack"), PutDesign(P.Design));
		}
		O->SetNumberField(TEXT("left"), FMath::Max(0.0, P.Due - Now));
		Orders.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("orders"), Orders);

	FVals DesignVals;
	for (const FBuildState& D : Designs) DesignVals.Add(MakeShared<FJsonValueObject>(PutBuild(D)));
	Root->SetArrayField(TEXT("designs"), DesignVals);

	FVals Tripped;
	for (ATycoonProp* O : Rooms[Stage].Outlets) Tripped.Add(MakeShared<FJsonValueBoolean>(O->bTripped));
	Root->SetArrayField(TEXT("tripped"), Tripped);

	FVals Parts;
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
	{
		APartActor* A = *It;
		if (A == PC->Ghost || A == PC->Build.Anim.Get() || A->IsActorBeingDestroyed() || !FCatalog::Find(A->PartId)) continue;
		FObj O = MakeShared<FJsonObject>();
		PutName(O, TEXT("id"), A->PartId);
		O->SetBoolField(TEXT("boxed"), A->bBoxed);
		FTransform X = A->GetActorTransform();
		for (const FTween& T : PC->Tweens) if (T.A.Get() == A) X = T.To;
		if (A == PC->Held || (PC->Build.Rack.IsValid() && A == PC->Build.Src.Get())) X = FTransform(FRotator(0, PC->GetControlRotation().Yaw, 0), Feet);
		PutPlace(O, X.GetLocation(), X.Rotator().Yaw);
		Parts.Add(MakeShared<FJsonValueObject>(O));
	}
	if (ACableActor* Half = PC->Route.Get())
		if (Half->Start)
		{
			FObj O = MakeShared<FJsonObject>();
			PutName(O, TEXT("id"), Half->PartId);
			O->SetBoolField(TEXT("boxed"), false);
			PutPlace(O, Feet, 0.f);
			Parts.Add(MakeShared<FJsonValueObject>(O));
		}
	Root->SetArrayField(TEXT("parts"), Parts);

	FVals Boxes;
	for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It)
	{
		ACardboardActor* A = *It;
		if (A->IsActorBeingDestroyed()) continue;
		FObj O = MakeShared<FJsonObject>();
		O->SetNumberField(TEXT("kind"), (int32)A->Kind);
		O->SetNumberField(TEXT("count"), A->Count);
		O->SetNumberField(TEXT("hx"), A->Half.X);
		O->SetNumberField(TEXT("hy"), A->Half.Y);
		O->SetNumberField(TEXT("hz"), A->Half.Z);
		O->SetStringField(TEXT("kit"), A->Kit);
		PutNames(O, TEXT("items"), A->Contents);
		FTransform X = A->GetActorTransform();
		if (A == PC->Held) X = FTransform(FRotator(0, PC->GetControlRotation().Yaw, 0), Feet);
		PutPlace(O, X.GetLocation(), X.Rotator().Yaw);
		Boxes.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("cardboard"), Boxes);

	TArray<ARackActor*> Racks;
	FVals RackVals;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		ARackActor* A = *It;
		if (A->IsActorBeingDestroyed()) continue;
		FObj O = MakeShared<FJsonObject>();
		FTransform X = A->GetActorTransform();
		PutPlace(O, X.GetLocation(), X.Rotator().Yaw);
		O->SetBoolField(TEXT("switch"), A->bSwitch);
		PutName(O, TEXT("switchId"), A->SwitchId);
		O->SetBoolField(TEXT("liquid"), A->bLiquid);
		O->SetStringField(TEXT("plan"), A->Plan);
		O->SetNumberField(TEXT("planCount"), A->PlanCount);
		O->SetNumberField(TEXT("outlet"), Rooms[Stage].Outlets.IndexOfByKey(A->Space));
		Racks.Add(A);
		RackVals.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("racks"), RackVals);

	TArray<APCBuildActor*> SavedBuilds;
	FVals Builds;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
	{
		APCBuildActor* B = *It;
		if (B == PC->Ghost || B->IsActorBeingDestroyed() || !FCatalog::Find(B->State.Case)) continue;
		FObj O = MakeShared<FJsonObject>();
		PutName(O, TEXT("case"), B->State.Case);
		PutName(O, TEXT("board"), B->State.Board);
		PutName(O, TEXT("cpu"), B->State.Cpu);
		PutName(O, TEXT("cooler"), B->State.Cooler);
		PutNames(O, TEXT("rams"), B->State.Rams);
		PutNames(O, TEXT("gpus"), B->State.Gpus);
		PutNames(O, TEXT("storages"), B->State.Storages);
		PutNames(O, TEXT("psus"), B->State.Psus);
		PutNames(O, TEXT("history"), B->State.History);
		O->SetBoolField(TEXT("finished"), B->bFinished);
		O->SetBoolField(TEXT("on"), B->bOn);
		O->SetBoolField(TEXT("staffJob"), B->bStaffJob);
		O->SetBoolField(TEXT("staffBuild"), B->bStaffBuild);
		O->SetBoolField(TEXT("waitPower"), B->bWaitPower);
		PutNames(O, TEXT("kit"), B->Kit);
		O->SetStringField(TEXT("name"), B->MachineName);
		O->SetStringField(TEXT("design"), B->Design);
		O->SetNumberField(TEXT("job"), B->WorkloadIdx);
		O->SetNumberField(TEXT("coin"), B->CoinPick);
		O->SetNumberField(TEXT("patch"), B->Patch);
		O->SetNumberField(TEXT("rack"), Racks.IndexOfByKey(B->Rack));
		O->SetNumberField(TEXT("rackSlot"), B->RackSlot);
		FTransform X = B->GetActorTransform();
		for (const FTween& T : PC->Tweens) if (T.A.Get() == B) X = T.To;
		if (B == PC->Held || B == PC->Build.Node.Get()) X = FTransform(FRotator(0, PC->GetControlRotation().Yaw, 0), Feet);
		PutPlace(O, X.GetLocation(), X.Rotator().Yaw);
		O->SetNumberField(TEXT("outlet"), B == PC->Held ? -1 : Rooms[Stage].Outlets.IndexOfByKey(B->Outlet));
		Builds.Add(MakeShared<FJsonValueObject>(O));
		SavedBuilds.Add(B);
	}
	Root->SetArrayField(TEXT("builds"), Builds);

	TArray<ACoolerActor*> Coolers;
	FVals CoolerVals;
	// extension cords go in the order their sockets are listed in, so cables find the right one again
	TArray<ACoolerActor*> Standing;
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) if (!It->IsActorBeingDestroyed()) Standing.Add(*It);
	Standing.StableSort([this](const ACoolerActor& X, const ACoolerActor& Y) { return Rooms[Stage].Outlets.IndexOfByKey(X.Strip) < Rooms[Stage].Outlets.IndexOfByKey(Y.Strip); });
	for (ACoolerActor* It : Standing)
	{
		FObj O = MakeShared<FJsonObject>();
		PutName(O, TEXT("id"), It->PartId);
		PutPlace(O, It->GetActorLocation(), It->GetActorRotation().Yaw);
		Coolers.Add(It);
		CoolerVals.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("coolers"), CoolerVals);

	FVals Cables;
	for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
	{
		ACableActor* C = *It;
		if (C->IsActorBeingDestroyed() || !IsValid(C->From)) continue;
		const int32 AsBuild = SavedBuilds.IndexOfByKey(Cast<APCBuildActor>(C->From)), AsRack = Racks.IndexOfByKey(Cast<ARackActor>(C->From));
		const int32 AsCooler = Coolers.IndexOfByKey(Cast<ACoolerActor>(C->From));
		if (AsBuild < 0 && AsRack < 0 && AsCooler < 0) continue;
		FObj O = MakeShared<FJsonObject>();
		PutName(O, TEXT("id"), C->PartId);
		O->SetNumberField(TEXT("build"), AsBuild);
		O->SetNumberField(TEXT("rack"), AsRack);
		O->SetNumberField(TEXT("cooler"), AsCooler);
		O->SetNumberField(TEXT("out"), C->To ? Rooms[Stage].Outlets.IndexOfByKey(C->To) : -1);
		O->SetNumberField(TEXT("net"), C->To ? Rooms[Stage].Net.IndexOfByKey(C->To) : -1);
		O->SetNumberField(TEXT("port"), C->Port);
		O->SetNumberField(TEXT("max"), C->MaxLen);
		FVals Pins;
		for (const FVector& P : C->Trail)
		{
			Pins.Add(MakeShared<FJsonValueNumber>(P.X)); Pins.Add(MakeShared<FJsonValueNumber>(P.Y)); Pins.Add(MakeShared<FJsonValueNumber>(P.Z));
		}
		O->SetArrayField(TEXT("pins"), Pins);
		Cables.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("cables"), Cables);

	FString Text;
	auto W = TJsonWriterFactory<>::Create(&Text);
	if (!FJsonSerializer::Serialize(Root.ToSharedRef(), W)) return;

	// write to the side first, keep the previous good save as .bak, then swap
	const FString File = Path(), Tmp = File + TEXT(".tmp");
	IFileManager& FM = IFileManager::Get();
	if (!FFileHelper::SaveStringToFile(Text, *Tmp)) return;
	if (FM.FileExists(*File)) FM.Copy(*(File + TEXT(".bak")), *File, true);
	FM.Move(*File, *Tmp, true);
}

bool ATycoonGameMode::LoadGame()
{
	using namespace TySave;
	const FString File = Path();
	IFileManager& FM = IFileManager::Get();
	FObj Root = Read(File);
	if (!Root && FM.FileExists(*File))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Save] %s is unreadable, setting it aside"), *File);
		FM.Move(*(File + TEXT(".corrupt")), *File, true);
	}
	if (!Root) Root = Read(File + TEXT(".bak"));
	if (!Root) return false;

	Cash = Root->GetNumberField(TEXT("cash"));
	Stage = FMath::Clamp((int32)Root->GetNumberField(TEXT("stage")), 0, 2);
	for (int32 i = 0; i < 3; i++) Root->TryGetNumberField(FString::Printf(TEXT("elecJobs%d"), i), ElecJobs[i]);
	Coins = Root->GetNumberField(TEXT("coins"));
	Root->TryGetNumberField(TEXT("mineCoin"), MineCoin);
	MineCoin = FMath::Clamp(MineCoin, 0, TyCoin::Num - 1);
	Root->TryGetBoolField(TEXT("autoMine"), bAutoMine);
	Root->TryGetBoolField(TEXT("autoSell"), bAutoSell);
	for (int32 c = 1; c < TyCoin::Num; c++)
	{
		Root->TryGetNumberField(FString::Printf(TEXT("coins%d"), c), Coin[c].Held);
		double M = 1.0;
		if (Root->TryGetNumberField(FString::Printf(TEXT("market%d"), c), M)) Coin[c].Market = M;
		Coin[c].Hist.Reset();
	}
	Market = Root->GetNumberField(TEXT("market"));
	Lifetime = Root->GetNumberField(TEXT("lifetime"));
	Techs = (int32)Root->GetNumberField(TEXT("techs"));
	Root->TryGetNumberField(TEXT("kevAt"), KevAt);
	for (int32 c = 0; c < TyCoin::Num; c++) Root->TryGetNumberField(FString::Printf(TEXT("sellAt%d"), c), SellAt[c]);
	// before they came with the engineers there were two benches in the datacenter
	if (!Root->TryGetNumberField(TEXT("benches"), BenchesOwned)) BenchesOwned = Stage == 2 ? 2 : 1;
	bTrader = Root->GetBoolField(TEXT("trader"));
	News = Root->GetStringField(TEXT("news"));
	bBoughtAny = Root->GetBoolField(TEXT("boughtAny"));
	bUnboxed = Root->GetBoolField(TEXT("unboxed"));
	bCasePlaced = Root->GetBoolField(TEXT("casePlaced"));
	bBooted = Root->GetBoolField(TEXT("booted"));
	bPlaced = Root->GetBoolField(TEXT("placed"));
	PcCounter = (int32)Root->GetNumberField(TEXT("pcCounter"));
	ServerCounter = (int32)Root->GetNumberField(TEXT("serverCounter"));

	// layout 2 rebuilt the datacenter around hot aisles; older saves get their machines re-placed
	int32 Layout = 1;
	Root->TryGetNumberField(TEXT("layout"), Layout);
	const bool bOldHall = Stage == 2 && Layout < 2;
	// hall 3 has the loading docks, more shelves and one bench per engineer
	int32 Hall = 2;
	Root->TryGetNumberField(TEXT("hall"), Hall);
	// garage 2 has the wire rack; before that there was one long shelf with its own outlets
	int32 Garage = 1;
	Root->TryGetNumberField(TEXT("garage"), Garage);
	const bool bOldGarage = Stage == 0 && Garage < 2;
	for (int32 i = 1; i <= Stage; i++) if (!Rooms[i].bBuilt) BuildRoom(i);
	SyncBenches();
	TeleportPlayers();
	ApplyExposure();
	if (ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->Sens = Root->GetNumberField(TEXT("sens"));
		const FObj P = Root->GetObjectField(TEXT("player"));
		if (PC->GetPawn() && !bOldHall) PC->GetPawn()->SetActorLocation(GetLoc(P));
		PC->SetControlRotation(GetRot(P));
	}

	PriceHist.Reset();
	for (const auto& V : Root->GetArrayField(TEXT("priceHist"))) PriceHist.Add(V->AsNumber());

	Pending.Reset();
	for (const auto& V : Root->GetArrayField(TEXT("orders")))
	{
		const FObj O = V->AsObject();
		FPendingDelivery P;
		P.Items = GetNames(O, TEXT("items"));
		// orders from before the shopping cart are a single part
		if (P.Items.Num() == 0 && !ReadName(O, TEXT("id")).IsNone()) P.Items.Add(ReadName(O, TEXT("id")));
		P.Items.RemoveAll([](FName N) { return FCatalog::Find(N) == nullptr; });
		P.Due = GetWorld()->GetTimeSeconds() + O->GetNumberField(TEXT("left"));
		O->TryGetNumberField(TEXT("kits"), P.Kits);
		O->TryGetStringField(TEXT("kitName"), P.KitName);
		O->TryGetNumberField(TEXT("racks"), P.Racks);
		O->TryGetBoolField(TEXT("factory"), P.bFactory);
		const TSharedPtr<FJsonObject>* RackD = nullptr;
		if (O->TryGetObjectField(TEXT("rack"), RackD)) P.Design = GetDesign(*RackD);
		const TSharedPtr<FJsonObject>* Pre = nullptr;
		if (O->TryGetObjectField(TEXT("prebuilt"), Pre)) { P.bPrebuilt = true; P.Prebuilt = GetBuild(*Pre); }
		if (P.bPrebuilt ? FCatalog::Find(P.Prebuilt.Case) != nullptr : P.Racks > 0 || P.Items.Num() > 0) Pending.Add(P);
	}

	Designs.Reset();
	const FVals* DesignVals = nullptr;
	if (Root->TryGetArrayField(TEXT("designs"), DesignVals))
		for (const auto& V : *DesignVals) LearnDesign(GetBuild(V->AsObject()));

	FRoom& R = Rooms[Stage];
	const FVals& Tripped = Root->GetArrayField(TEXT("tripped"));
	for (int32 i = 0; !bOldHall && !bOldGarage && i < R.Outlets.Num() && i < Tripped.Num(); i++)
	{
		R.Outlets[i]->bTripped = Tripped[i]->AsBool();
		bTripped |= R.Outlets[i]->bTripped;
		RefreshOutlet(R.Outlets[i]);
	}

	Truck.Reset();
	const TSharedPtr<FJsonObject>* TruckO = nullptr;
	if (Root->TryGetObjectField(TEXT("truck"), TruckO))
		for (const auto& KV : (*TruckO)->Values) ToTruck(FName(*FString(KV.Key)), (int32)KV.Value->AsNumber());
	TMap<FName, int32> Coils;
	int32 Shelves = 1;
	Root->TryGetNumberField(TEXT("shelves"), Shelves);
	for (const auto& V : Root->GetArrayField(TEXT("parts")))
	{
		const FObj O = V->AsObject();
		const FName Id = ReadName(O, TEXT("id"));
		const FPartDef* PartD = FCatalog::Find(Id);
		if (!PartD || TyHeat::IsCord(*PartD)) continue; // a cooler's own cord never lies around by itself
		// things used to pile up without end, on the shelves and out through the walls
		const FVector L = GetLoc(O);
		const bool bOutside = L.X < R.Origin.X - R.HX - 5.f || L.X > R.Origin.X + R.HX + 5.f || L.Y < R.Origin.Y - R.HY - 5.f || L.Y > R.Origin.Y + R.Far() + 5.f || L.Z > R.Origin.Z + 230.f;
		if (bOutside || (PartD->Cat == EPartCat::Cable && PartD->Tag1 != TEXT("Strip") && Coils.FindOrAdd(Id)++ >= TyLayout::MaxCoils) || (Stage == 2 && PartD->Tag3 == TEXT("Liquid"))) { ToTruck(Id, 1); continue; }
		APartActor* Loose = APartActor::Spawn(GetWorld(), Id, L, GetRot(O));
		FTransform Home;
		if (Loose && (Shelves < 2 || (Stage == 2 && Hall < 3)) && TyLayout::PutAway(GetWorld(), CurRoom(), Loose, Home)) Loose->SetActorTransform(Home);
	}

	const FVals* BoxVals = nullptr;
	if (Root->TryGetArrayField(TEXT("cardboard"), BoxVals))
		for (const auto& V : *BoxVals)
		{
			const FObj O = V->AsObject();
			const int32 Kind = FMath::Clamp((int32)O->GetNumberField(TEXT("kind")), 0, 2);
			if (Kind != (int32)ECardboard::Package) continue; // empty and flattened boxes are gone
			ACardboardActor* Bx = ACardboardActor::Spawn(GetWorld(), (ECardboard)Kind, GetLoc(O), GetRot(O), FVector(O->GetNumberField(TEXT("hx")), O->GetNumberField(TEXT("hy")), O->GetNumberField(TEXT("hz"))),
				(int32)O->GetNumberField(TEXT("count")), GetNames(O, TEXT("items")));
			if (O->TryGetStringField(TEXT("kit"), Bx->Kit) && !Bx->Kit.IsEmpty()) Bx->Rebuild();
		}

	// saves from before servers have no racks
	TArray<ARackActor*> Racks;
	const FVals* RackVals = nullptr;
	if (Root->TryGetArrayField(TEXT("racks"), RackVals))
		for (const auto& V : *RackVals)
		{
			const FObj O = V->AsObject();
			ARackActor* A = ARackActor::Spawn(GetWorld(), GetLoc(O), GetRot(O));
			A->bSwitch = O->GetBoolField(TEXT("switch"));
			if (!ReadName(O, TEXT("switchId")).IsNone()) A->SwitchId = ReadName(O, TEXT("switchId"));
			O->TryGetBoolField(TEXT("liquid"), A->bLiquid);
			O->TryGetStringField(TEXT("plan"), A->Plan);
			O->TryGetNumberField(TEXT("planCount"), A->PlanCount);
			const int32 Out = (int32)O->GetNumberField(TEXT("outlet"));
			if (!bOldHall && R.Outlets.IsValidIndex(Out) && R.Outlets[Out]->bRackFeed)
				A->Space = R.Outlets[Out];
			else if (bOldHall)
			{
				// put each old rack at its own space, then let it snap in
				int32 Space = 4 + Racks.Num();
				if (R.Outlets.IsValidIndex(Space)) A->SetActorLocation(R.Outlets[Space]->GetActorLocation());
				ConnectRack(A);
			}
			A->Rebuild();
			Racks.Add(A);
		}

	// saves from before heat have no fans
	Root->TryGetNumberField(TEXT("temp"), RoomTemp);
	HeatStage = Stage;
	Root->TryGetNumberField(TEXT("crah"), CrahOn);
	for (int32 i = 0; i < 3; i++)
		Root->TryGetNumberField(FString::Printf(TEXT("netPlan%d"), i), NetPlan[i]);
	Root->TryGetStringField(TEXT("company"), Company);
	Root->TryGetNumberField(TEXT("companyTheme"), CompanyTheme);
	Root->TryGetNumberField(TEXT("kevTotal"), KevMonth);
	Models.Reset();
	Runs.Reset();
	const FVals* Vals = nullptr;
	if (Root->TryGetArrayField(TEXT("models"), Vals))
	{
		for (const auto& V : *Vals)
		{
			const FObj O = V->AsObject();
			TyLab::FOut M;
			GetPlan(O, M);
			O->TryGetNumberField(TEXT("quality"), M.Quality);
			O->TryGetBoolField(TEXT("open"), M.bOpen);
			Models.Add(M);
		}
		if (Root->TryGetArrayField(TEXT("runs"), Vals))
			for (const auto& V : *Vals)
			{
				const FObj O = V->AsObject();
				TyLab::FRun M;
				GetPlan(O, M);
				O->TryGetNumberField(TEXT("done"), M.Done);
				O->TryGetNumberField(TEXT("base"), M.Base);
				O->TryGetBoolField(TEXT("told"), M.bTold);
				Runs.Add(M);
			}
	}
	else
	{
		// there used to be three models, one after the other: they are the three smallest language models now
		int32 Out = 0;
		bool bRun = false;
		double Done = 0.0;
		Root->TryGetNumberField(TEXT("modelsOut"), Out);
		Root->TryGetBoolField(TEXT("training"), bRun);
		Root->TryGetNumberField(TEXT("trainDone"), Done);
		Out = FMath::Clamp(Out, 0, 3);
		for (int32 i = 0; i < Out; i++)
		{
			TyLab::FOut M;
			M.Node = TyLab::FromOld(0, i);
			M.Name = NodeName(M.Node);
			Root->TryGetNumberField(FString::Printf(TEXT("quality%d"), i), M.Quality);
			Models.Add(M);
		}
		if (bRun && Out < 3)
		{
			TyLab::FRun M;
			M.Node = TyLab::FromOld(0, Out);
			M.Name = NodeName(M.Node);
			M.Done = Done;
			M.bTold = Done >= M.Work();
			Runs.Add(M);
		}
	}
	const TSharedPtr<FJsonObject>* Obj = nullptr;
	if (Root->TryGetObjectField(TEXT("plan"), Obj)) GetPlan(*Obj, Plan);
	Servers.Reset();
	if (Root->TryGetArrayField(TEXT("servers"), Vals)) for (const auto& V : *Vals) Servers.Add(GetDesign(V->AsObject()));
	if (Root->TryGetObjectField(TEXT("draft"), Obj)) Draft = GetDesign(*Obj);
	TArray<ACoolerActor*> Coolers;
	const FVals* CoolerVals = nullptr;
	if (Root->TryGetArrayField(TEXT("coolers"), CoolerVals))
		for (const auto& V : *CoolerVals)
		{
			const FObj O = V->AsObject();
			Coolers.Add(ACoolerActor::Spawn(GetWorld(), ReadName(O, TEXT("id")), GetLoc(O), GetRot(O)));
		}

	// the warehouse got three more outlets, for its cooling bays, in front of the ones on extension cords
	int32 House = 1;
	Root->TryGetNumberField(TEXT("whouse"), House);
	const bool bOldHouse = Stage == 1 && House < 2;

	// saves from before cabling get their machines cabled up once, the way they were
	const FVals* CableVals = nullptr;
	const bool bHasCables = Root->TryGetArrayField(TEXT("cables"), CableVals);
	TArray<APCBuildActor*> Loaded;
	TArray<TPair<APCBuildActor*, int32>> OldPlugs;
	double DriveRefund = 0.0;
	int32 DrivesOut = 0;
	for (const auto& V : Root->GetArrayField(TEXT("builds")))
	{
		Loaded.Add(nullptr);
		const FObj O = V->AsObject();
		const FName CaseId = ReadName(O, TEXT("case"));
		if (!FCatalog::Find(CaseId)) continue;
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), CaseId, GetLoc(O), GetRot(O));
		Loaded.Last() = B;
		B->State.Board = ReadName(O, TEXT("board"));
		B->State.Cpu = ReadName(O, TEXT("cpu"));
		B->State.Cooler = ReadName(O, TEXT("cooler"));
		B->State.Rams = GetNames(O, TEXT("rams"));
		B->State.Gpus = GetNames(O, TEXT("gpus"));
		B->State.Storages = GetNames(O, TEXT("storages"));
		B->State.Psus = GetNames(O, TEXT("psus"));
		B->State.History = GetNames(O, TEXT("history"));
		for (FName Extra : B->State.DropExtraDrives()) // there used to be room for four of anything
			if (const FPartDef* ExtraD = FCatalog::Find(Extra)) { DriveRefund += ExtraD->Price; DrivesOut++; }
		B->bFinished = O->GetBoolField(TEXT("finished"));
		if (!O->TryGetBoolField(TEXT("on"), B->bOn)) B->bOn = true;
		O->TryGetBoolField(TEXT("staffJob"), B->bStaffJob);
		O->TryGetBoolField(TEXT("staffBuild"), B->bStaffBuild);
		O->TryGetBoolField(TEXT("waitPower"), B->bWaitPower);
		B->Kit = GetNames(O, TEXT("kit"));
		B->MachineName = O->GetStringField(TEXT("name"));
		O->TryGetStringField(TEXT("design"), B->Design);
		B->WorkloadIdx = (int32)O->GetNumberField(TEXT("job"));
		if (!Workloads().IsValidIndex(B->WorkloadIdx)) B->WorkloadIdx = -1;
		O->TryGetNumberField(TEXT("coin"), B->CoinPick);
		B->Rebuild();
		if (B->bFinished) LearnDesign(B->State); // machines from before prebuilts existed
		int32 InRack = -1, InSlot = -1;
		O->TryGetNumberField(TEXT("rack"), InRack);
		O->TryGetNumberField(TEXT("rackSlot"), InSlot);
		if (B->bFinished && B->IsNode() && Racks.IsValidIndex(InRack) && InSlot >= 0 && InSlot < ARackActor::NumSlots)
		{
			int32 Patch = 3; // servers from older saves were cabled automatically
			O->TryGetNumberField(TEXT("patch"), Patch);
			B->Patch = (uint8)Patch;
			Racks[InRack]->Mount(B, InSlot);
			continue;
		}
		const int32 Out = (int32)O->GetNumberField(TEXT("outlet"));
		if (!bHasCables && B->bFinished && !B->IsNode() && !bOldHall && R.Outlets.IsValidIndex(Out))
			OldPlugs.Add({B, Out});
	}
	if (DrivesOut > 0)
	{
		Cash += DriveRefund;
		const FString Msg = FString::Printf(TEXT("%d drive%s had no place in your computers any more. You got $%.0f back."), DrivesOut, DrivesOut == 1 ? TEXT("") : TEXT("s"), DriveRefund);
		UE_LOG(LogTemp, Display, TEXT("[Save] %s"), *Msg);
		FTimerHandle Later;
		GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [this, Msg]() { Notify(Msg); }), 6.f, false);
	}
	if (bHasCables)
	{
		for (const auto& V : *CableVals)
		{
			const FObj O = V->AsObject();
			const int32 AsBuild = (int32)O->GetNumberField(TEXT("build")), AsRack = (int32)O->GetNumberField(TEXT("rack"));
			int32 AsCooler = -1;
			O->TryGetNumberField(TEXT("cooler"), AsCooler);
			AActor* From = Loaded.IsValidIndex(AsBuild) ? (AActor*)Loaded[AsBuild] : Racks.IsValidIndex(AsRack) ? (AActor*)Racks[AsRack] : Coolers.IsValidIndex(AsCooler) ? (AActor*)Coolers[AsCooler] : nullptr;
			ACableActor* C = ACableActor::Spawn(GetWorld(), ReadName(O, TEXT("id")), From);
			if (!C) continue;
			const FVals& Pins = O->GetArrayField(TEXT("pins"));
			for (int32 i = 0; i + 2 < Pins.Num(); i += 3) C->Trail.Add(FVector(Pins[i]->AsNumber(), Pins[i + 1]->AsNumber(), Pins[i + 2]->AsNumber()));
			C->MaxLen = FMath::Max(C->MaxLen, (float)O->GetNumberField(TEXT("max")));
			const int32 OutWas = (int32)O->GetNumberField(TEXT("out")), NetI = (int32)O->GetNumberField(TEXT("net"));
			const int32 Out = bOldGarage ? OldGarageOutlet(OutWas) : bOldHouse && OutWas >= 20 ? OutWas + 3 : OutWas;
			// its outlet went with the old shelf; RestackGarage runs a new one
			if (Out < 0 && OutWas >= 0) { C->From = nullptr; C->Destroy(); continue; }
			C->To = R.Outlets.IsValidIndex(Out) ? R.Outlets[Out] : R.Net.IsValidIndex(NetI) ? R.Net[NetI] : nullptr;
			C->Port = (int32)O->GetNumberField(TEXT("port"));
			// a socket that no longer exists (rooms have fewer than they used to): the machine comes back unplugged
			if (C->To && C->Port >= C->To->Sockets) { C->From = nullptr; C->To = nullptr; C->Destroy(); continue; }
			// runs saved by older versions followed the player's footsteps; lay them properly
			if (C->To) C->LayTo(C->To, C->Port);
			C->Rebuild();
		}
	}
	else if (!bOldHall)
	{
		for (const auto& Old : OldPlugs)
		{
			TyCable::Auto(this, Old.Key, EPort::Power, R.Outlets[Old.Value]);
			TyCable::Auto(this, Old.Key, EPort::Ethernet);
		}
		for (ARackActor* A : Racks) if (A->Space) { TyCable::Auto(this, A, EPort::RackPower, A->Space); TyCable::Auto(this, A, EPort::Fiber); }
	}
	if (bOldHall) for (ARackActor* A : Racks) TyCable::AutoAll(this, A);
	SyncCables();
	if (bOldHouse)
	{
		// fans and air conditioners that stand on the floor move into the bays
		TArray<ACoolerActor*> Move;
		for (ACoolerActor* C : Coolers) if (C && (C->PartId == FName("fan_drum") || C->PartId == FName("ac_floor"))) Move.Add(C);
		Move.StableSort([](const ACoolerActor& X, const ACoolerActor& Y) { return X.Watts() > Y.Watts(); });
		int32 Bays = 0;
		for (const FLevel& Lv : R.Levels) Bays += Lv.Kind == ELevel::Cooling ? 1 : 0;
		for (int32 i = 0; i < Move.Num() && i < Bays; i++)
		{
			const FName Id = Move[i]->PartId;
			TyCable::Disconnect(GetWorld(), Move[i], false);
			Move[i]->SetActorEnableCollision(false);
			Move[i]->Destroy();
			if (!InstallCooler(Id)) ToTruck(Id, 1);
		}
		SyncCables();
	}
	if (bOldHall) MoveEverything(2, 2);
	if (bOldGarage && Root->HasField(TEXT("layout"))) RestackGarage();
	if (!Root->HasField(TEXT("layout")))
	{
		// a save from before the shelves: put the parts away and stand the machines where there is room
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
		{
			FTransform To;
			if (!It->GetAttachParentActor() && TyLayout::PutAway(GetWorld(), CurRoom(), *It, To)) It->SetActorTransform(To);
		}
		for (APCBuildActor* M : GetMachines())
		{
			if (M->Rack || M->GetAttachParentActor()) continue;
			FVector L; FRotator Rt;
			if (!TyLayout::FreeMachineSpot(GetWorld(), CurRoom(), M, L, Rt)) continue;
			TyCable::Disconnect(GetWorld(), M, false);
			M->SetActorLocationAndRotation(L, Rt);
			TyCable::AutoAll(this, M);
		}
		SyncCables();
	}
	return true;
}

// The long shelf is gone: what stood on it goes on the wire rack, and what doesn't fit stands on the floor beside it.
void ATycoonGameMode::RestackGarage()
{
	UWorld* W = GetWorld();
	FRoom& R = Rooms[0];
	const FVector O = R.Origin;
	auto WasOnShelf = [&O](const FVector& P) { return P.X > O.X + 35.f && P.X < O.X + 325.f && P.Y < O.Y - 235.f; };
	auto IsClear = [&O](const FVector& P) { return P.Z < O.Z + 50.f && P.X < O.X + 118.f; }; // on the floor, left of the rack
	TArray<APCBuildActor*> Move;
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
	{
		if (It->IsActorBeingDestroyed() || It->Rack || !WasOnShelf(It->GetActorLocation())) continue;
		// already on an extension cord and out of the way: leave it
		if (It->Outlet && It->Outlet->bStrip && IsClear(It->GetActorLocation())) continue;
		Move.Add(*It);
	}
	for (int32 i = 0; i < Move.Num(); i++)
	{
		TyCable::Disconnect(W, Move[i], false);
		Move[i]->SetActorLocation(O + FVector(0, 0, 2000.f + i * 100.f));
	}
	SyncCables();
	for (APCBuildActor* M : Move)
	{
		FVector At; FRotator Rot;
		if (TyLayout::FreeMachineSpot(W, R, M, At, Rot)) { M->SetActorLocationAndRotation(At, Rot); continue; }
		const FVector Half = M->Box->GetUnscaledBoxExtent();
		bool bDone = false;
		for (float X : {58.5f, 86.5f, 114.5f, 264.f, 292.f, 320.f, 30.f})
		{
			At = O + FVector(X, -268.f, 0.8f);
			if (bDone || !TyLayout::RoomFor(W, At, FRotator(0, 90, 0), Half, M)) continue;
			M->SetActorLocationAndRotation(At, FRotator(0, 90, 0));
			bDone = true;
		}
		if (!bDone) M->SetActorLocation(DeliverySpot(W, R));
	}
	// extension cords that things are plugged into get their power back first
	for (TActorIterator<ACoolerActor> It(W); It; ++It)
	{
		bool bUsed = false;
		if (It->Strip) for (TActorIterator<ACableActor> C(W); C; ++C) bUsed |= C->To == It->Strip && !C->IsActorBeingDestroyed();
		if (bUsed && !TyCable::Find(W, *It, EPort::Power)) TyCable::Auto(this, *It, EPort::Power);
	}
	for (APCBuildActor* M : Move)
	{
		if (!M->bFinished) continue;
		TyCable::AutoAll(this, M);
		for (TActorIterator<ACoolerActor> It(W); It && !TyCable::Find(W, M, EPort::Power); ++It)
			if (It->Strip && It->Outlet) TyCable::Auto(this, M, EPort::Power, It->Strip);
	}
	for (TActorIterator<ACoolerActor> It(W); It; ++It) if (!TyCable::Find(W, *It, EPort::Power) && !It->IsStrip()) TyCable::Auto(this, *It, EPort::Power);
	// a network cable that no longer reaches is swapped for one that does
	for (APCBuildActor* M : GetMachines())
		if (ACableActor* C = TyCable::Find(W, M, EPort::Ethernet))
			if (C->To && !C->Reaches(TyCable::PropPort(C->To, C->Port).GetLocation()))
			{
				C->From = nullptr; C->To = nullptr; C->Destroy();
				TyCable::Auto(this, M, EPort::Ethernet);
			}
	for (TActorIterator<APartActor> It(W); It; ++It)
	{
		FTransform Home;
		if (!It->GetAttachParentActor() && WasOnShelf(It->GetActorLocation()) && It->GetActorLocation().Z > O.Z + 50.f && TyLayout::PutAway(W, R, *It, Home)) It->SetActorTransform(Home);
	}
	SyncCables();
}

void ATycoonGameMode::NewGame()
{
	const FString File = TySave::Path();
	IFileManager& FM = IFileManager::Get();
	bSaveEnabled = false;
	// the old run is kept next to the save, in case this was a mistake
	if (FM.FileExists(*File)) FM.Move(*(File + TEXT(".old")), *File, true);
	FM.Delete(*(File + TEXT(".bak")));
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
