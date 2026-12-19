#include "TycoonCrew.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonGame.h"
#include "TycoonHall.h"
#include "TycoonLayout.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// ---------------------------------------------------------------- ADockDoor

ADockDoor::ADockDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Leaf = CreateDefaultSubobject<USceneComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Pivot);
	Leaf->SetMobility(EComponentMobility::Movable);
	Block = CreateDefaultSubobject<UBoxComponent>(TEXT("Block"));
	Block->SetupAttachment(Pivot);
	Block->SetCollisionProfileName(TEXT("BlockAll"));
}

ADockDoor* ADockDoor::Spawn(UWorld* W, const FVector& Loc, int32 k)
{
	ADockDoor* A = W->SpawnActor<ADockDoor>(ADockDoor::StaticClass(), FTransform(Loc));
	A->Number = k + 1;
	const float HW = Wide * 0.5f;
	const FLinearColor White(0.92f, 0.93f, 0.95f), Metal(0.5f, 0.52f, 0.55f), Steel(0.3f, 0.31f, 0.33f), Rubber(0.02f, 0.02f, 0.022f), Tube(0.97f, 0.99f, 1.f);
	// always shut as far as your feet are concerned
	A->Block->SetBoxExtent(FVector(HW + 10, 8, High * 0.5f));
	A->Block->SetRelativeLocation(FVector(0, 8, High * 0.5f));
	FPrimBatch& B = A->Frame;
	B.Init(A, A->Pivot, true);
	for (int32 s = -1; s <= 1; s += 2)
	{
		B.Box(FVector(s * (HW + 9), -4, High * 0.5f), FVector(18, 14, High), Metal, 0.9f, 0.3f);          // frame
		B.Box(FVector(s * (HW - 5), -6, High * 0.5f), FVector(10, 8, High), Steel, 0.8f, 0.4f);           // the rail the door runs in
		B.Box(FVector(s * (HW - 38), -12, 26), FVector(26, 14, 44), Rubber, 0.f, 0.9f);                   // bumpers
		B.Add(EShape::Cylinder, FVector(s * (HW + 42), -46, 50), FVector(13, 13, 100), FRotator::ZeroRotator, White, 0.1f, 0.4f, 0.f, true); // posts that keep trucks and trolleys off the frame
		B.Add(EShape::Cylinder, FVector(s * (HW + 42), -46, 82), FVector(13.4f, 13.4f, 9), FRotator::ZeroRotator, Metal, 0.9f, 0.3f);
	}
	B.Box(FVector(0, -4, High + 9), FVector(Wide + 36, 14, 18), Metal, 0.9f, 0.3f);
	B.Box(FVector(0, -20, High + 34), FVector(Wide + 10, 42, 32), White, 0.1f, 0.4f);                      // the drum the door rolls up on
	B.Box(FVector(0, -42, High + 34), FVector(Wide - 60, 1.5f, 5), Tube, 0.f, 0.3f, 4.f);
	// its number, in lights over the drum
	for (int32 i = 0; i <= k; i++) B.Box(FVector((i - k * 0.5f) * 22.f, -9, High + 84), FVector(9, 3, 46), Tube, 0.f, 0.3f, 5.f);
	// the trailer behind it
	const float In = 620.f;
	B.Box(FVector(0, 20 + In * 0.5f, -2), FVector(Wide - 40, In, 4), Steel, 0.6f, 0.5f);
	B.Box(FVector(0, 20 + In * 0.5f, High - 22), FVector(Wide - 40, In, 4), White, 0.f, 0.7f);
	B.Box(FVector(0, 20 + In, High * 0.5f), FVector(Wide, 4, High), White, 0.f, 0.7f);
	B.Box(FVector(0, 22 + In * 0.5f, High - 26), FVector(16, In - 60, 2), Tube, 0.f, 0.3f, 5.f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		B.Box(FVector(s * (HW - 18), 20 + In * 0.5f, High * 0.5f), FVector(4, In, High), White, 0.f, 0.7f);
		for (int32 j = 0; j < 9; j++) B.Box(FVector(s * (HW - 21), 60 + j * 66, High * 0.5f), FVector(3, 5, High - 30), Metal, 0.8f, 0.4f);
	}
	// the door: hung from the top, so scaling it is rolling it up
	A->Leaf->SetRelativeLocation(FVector(0, -2, High));
	A->LeafVis.Init(A, A->Leaf, true);
	const int32 Slats = 15;
	const float SH = High / Slats;
	for (int32 i = 0; i < Slats; i++)
	{
		A->LeafVis.Box(FVector(0, 0, -(i + 0.5f) * SH), FVector(Wide - 12, 5, SH - 1.2f), White, 0.15f, 0.38f);
		A->LeafVis.Box(FVector(0, 1, -(i + 1) * SH), FVector(Wide - 12, 4, 2), Metal, 0.9f, 0.35f);
	}
	for (int32 i = -1; i <= 1; i++) A->LeafVis.Box(FVector(i * 95.f, -3, -High + 8.5f * SH), FVector(62, 2, SH * 0.9f), FLinearColor(0.5f, 0.6f, 0.68f), 0.5f, 0.12f);
	A->LeafVis.Box(FVector(0, -2, -High + 5), FVector(Wide - 12, 8, 10), Steel, 0.8f, 0.4f);
	A->ShowLamp(false);
	A->bLampOn = false;
	return A;
}

void ADockDoor::ShowLamp(bool bOn)
{
	Lamp.Clear();
	Lamp.Init(this, Pivot, true);
	for (int32 s = -1; s <= 1; s += 2)
	{
		const FVector At(s * (Wide * 0.5f + 34.f), -8, 190);
		Lamp.Box(At, FVector(16, 8, 34), FLinearColor(0.05f, 0.05f, 0.055f), 0.4f, 0.5f);
		Lamp.Add(EShape::Cylinder, At + FVector(0, -4, 8), FVector(11, 11, 3), FRotator(0, 0, 90), bOn ? FLinearColor(0.1f, 1.f, 0.35f) : FLinearColor(0.03f, 0.07f, 0.04f), 0.f, 0.3f, bOn ? 7.f : 0.f);
		Lamp.Add(EShape::Cylinder, At + FVector(0, -4, -8), FVector(11, 11, 3), FRotator(0, 0, 90), bOn ? FLinearColor(0.09f, 0.03f, 0.02f) : FLinearColor(1.f, 0.1f, 0.05f), 0.f, 0.3f, bOn ? 0.f : 5.f);
	}
}

void ADockDoor::Bring(AActor* Box)
{
	Stay = 5.f;
	ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Box || !PC) return;
	FTween T;
	T.A = Box;
	T.To = Box->GetActorTransform();
	T.From = FTransform(T.To.GetRotation(), FVector(GetActorLocation().X + FMath::FRandRange(-60.f, 60.f), GetActorLocation().Y + 230.f, GetActorLocation().Z + 4.f));
	T.Dur = 1.3f;
	Box->SetActorEnableCollision(false); // the tween turns it on again when the box is down
	Box->SetActorTransform(T.From);
	PC->Tweens.Add(MoveTemp(T));
}

void ADockDoor::Tick(float DT)
{
	Super::Tick(DT);
	Stay = FMath::Max(0.f, Stay - DT);
	const bool bWant = Stay > 0.f;
	if (bWant != bLampOn) { bLampOn = bWant; ShowLamp(bWant); }
	const float Was = Open;
	Open = FMath::FInterpConstantTo(Open, bWant ? 1.f : 0.f, DT, bWant ? 1.8f : 0.8f);
	if (Open == Was) return;
	if (Was == 0.f || Was == 1.f) TySfx::Play(GetWorld(), TEXT("move_door"), 0.6f, 0.03f);
	const float E = Open * Open * (3.f - 2.f * Open);
	Leaf->SetRelativeScale3D(FVector(1, 1, 1.f - 0.94f * E));
}

// ---------------------------------------------------------------- server designs

FBuildState FServerDesign::Make() const
{
	FBuildState B;
	auto Put = [&B](FName Id)
	{
		const FPartDef* D = FCatalog::Find(Id);
		if (!D || !B.CanInstall(*D).IsEmpty()) return false;
		B.Install(*D);
		return true;
	};
	if (const FPartDef* ChassisD = FCatalog::Find(Chassis)) B.Install(*ChassisD);
	for (FName Id : {Board, Cpu, Cooler}) Put(Id);
	for (int32 i = 0; i < FMath::Clamp(Rams, 1, 8); i++) Put(Ram);
	for (int32 i = 0; i < FMath::Clamp(Drives, 1, 4); i++) Put(Drive);
	// the first supply goes in before the cards, then as many as the whole thing needs with some to spare, unless you picked a number
	for (int32 i = 0; i < FMath::Max(1, Psus); i++) Put(Psu);
	for (int32 i = 0; i < FMath::Clamp(Gpus, 1, 8); i++)
	{
		const FPartDef* D = FCatalog::Find(Gpu);
		if (!D) break;
		for (int32 k = 0; k < 4 && Psus == 0 && B.Stats().Watts + D->Watts > B.Stats().PsuWatts * 0.9f; k++) if (!Put(Psu)) break;
		Put(Gpu);
	}
	return B;
}

bool ATycoonGameMode::OrderServers(const FServerDesign& D, int32 Count)
{
	Count = FMath::Clamp(Count, 1, MaxCart);
	const FBuildState B = D.Make();
	const FString Err = B.CheckBoot();
	if (!Err.IsEmpty()) { Notify(Err); return false; }
	if (Stage < 2) { Notify(TEXT("Servers need a datacenter.")); return false; }
	const int64 Price = (int64)DesignPrice(B) * Count;
	if (Cash < Price) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash.")); return false; }
	TySfx::Play(GetWorld(), TEXT("order"));
	Cash -= Price;
	bBoughtAny = true;
	FPendingDelivery P;
	P.Items = {B.Case};
	P.Items.Append(B.History);
	P.Kits = Count;
	P.KitName = D.Name.IsEmpty() ? FString(TEXT("Server")) : D.Name;
	P.Due = GetWorld()->GetTimeSeconds() + 3.f;
	Pending.Add(P);
	Notify(Techs > 0 ? FString::Printf(TEXT("Ordered %d x %s. Your engineers take it from the loading docks."), Count, *P.KitName)
		: FString::Printf(TEXT("Ordered %d x %s. Hire an engineer in CrewUp to build them."), Count, *P.KitName));
	return true;
}

bool ATycoonGameMode::SpawnKit(FPendingDelivery& P)
{
	const FRoom& R = Rooms[2];
	const int32 Num = 3 * TyDC::KitRows * TyDC::KitCols;
	TArray<int32> High;
	High.SetNumZeroed(Num);
	auto Spot = [&R](int32 i)
	{
		const int32 Dock = i % 3, Row = i / 3 / TyDC::KitCols, Col = i / 3 % TyDC::KitCols;
		return R.Origin + FVector(TyDC::DockX(Dock) + (Col - (TyDC::KitCols - 1) * 0.5f) * TyDC::KitDX, R.Far() + TyDC::KitY(Row), 0.f);
	};
	const FVector Half(46.f, 36.f, 28.f);
	for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It)
	{
		if (It->Kit.IsEmpty() || It->GetAttachParentActor() || It->IsActorBeingDestroyed()) continue;
		FVector At = It->GetActorLocation();
		if (const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()))
			for (const FTween& T : PC->Tweens) if (T.A.Get() == *It) At = T.To.GetLocation();
		for (int32 i = 0; i < Num; i++)
			if (FVector::Dist2D(Spot(i), At) < 40.f) { High[i]++; break; }
	}
	// nearest the doors first, one layer at a time
	int32 Best = -1;
	for (int32 Layer = 0; Layer < TyDC::KitHigh && Best < 0; Layer++)
		for (int32 i = 0; i < Num && Best < 0; i++) if (High[i] == Layer) Best = i;
	if (Best < 0)
	{
		if (StaffNeed.IsEmpty()) StaffNeed = TEXT("The loading docks are full. The next boxes wait in the truck.");
		return false;
	}
	ACardboardActor* Box = ACardboardActor::Spawn(GetWorld(), ECardboard::Package, Spot(Best) + FVector(0, 0, 0.3f + High[Best] * (Half.Z * 2.f + 0.3f)), FRotator::ZeroRotator, Half, 1, P.Items);
	Box->Kit = P.KitName;
	Box->Rebuild();
	if (Docks.IsValidIndex(Best % 3) && Docks[Best % 3]) Docks[Best % 3]->Bring(Box);
	if (KitCounter++ % 3 == 0) TySfx::Play(GetWorld(), TEXT("putdown"), 0.4f, 0.1f);
	P.Kits--;
	return true;
}

// ---------------------------------------------------------------- workbenches

FVector ATycoonGameMode::BenchAt(int32 i) const
{
	const FRoom& R = Rooms[2];
	return R.Origin + FVector(-R.HX + 38.f, TyDC::BenchY(i), 88.f);
}

bool ATycoonGameMode::BenchFree(int32 i, const AActor* Ignore) const
{
	const FVector B = BenchAt(i);
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
	{
		if (*It == Ignore || It->IsActorBeingDestroyed() || It->Rack || It->GetAttachParentActor()) continue;
		const FVector D = It->GetActorLocation() - B;
		if (FMath::Abs(D.X) < 60.f && FMath::Abs(D.Y) < 130.f && D.Z > -20.f && D.Z < 90.f) return false;
	}
	return true;
}

void ATycoonGameMode::SyncBenches()
{
	if (Stage != 2 || !Rooms[2].bBuilt) return;
	// you keep a bench you have been given, also if you let someone go
	BenchesOwned = FMath::Clamp(FMath::Max3(1, Techs, BenchesOwned), 1, 5);
	while (Benches.Num() < BenchesOwned)
	{
		const FVector At = BenchAt(Benches.Num());
		ARoomActor* A = GetWorld()->SpawnActor<ARoomActor>();
		FPrimBatch& B = A->Vis;
		B.Init(A, A->Pivot, false);
		B.AddMesh(TEXT("/Game/Props/SM_P_BenchDC.SM_P_BenchDC"), FTransform(FRotator(0, 90.f, 0), At), TMap<FName, FLinearColor>());
		B.Solid(At + FVector(0, 0, -2.f), FVector(70, 220, 5));
		for (int32 sx = -1; sx <= 1; sx += 2)
			for (int32 sy = -1; sy <= 1; sy += 2) B.Solid(At + FVector(sx * 30.f, sy * 104.f, -46.f), FVector(7, 7, 88));
		B.Solid(At + FVector(0, 0, -62.f), FVector(60, 204, 3));
		TyLayout::AddLevel(Rooms[2], ELevel::Bench, At + FVector(0, -105, 0.6f), FVector(0, 1, 0), FVector(1, 0, 0), 210.f, 66.f, 110.f);
		Benches.Add(A);
	}
}

// ---------------------------------------------------------------- keeping the engineers busy

void ATycoonGameMode::TickCrew(float DT)
{
	CrewT += DT;
	if (Stage != 2) { StaffNeed.Empty(); Crew = FCrewCount(); return; }
	if (CrewT < 1.f) return;
	CrewT = 0.f;
	UWorld* W = GetWorld();
	FCrewCount C;
	for (const FPendingDelivery& P : Pending) C.Coming += P.Kits;
	for (TActorIterator<ACardboardActor> It(W); It; ++It) if (!It->Kit.IsEmpty() && !It->IsActorBeingDestroyed()) C.Boxes++;
	// servers go in racks that were ordered for them, or in racks without a plan
	TMap<FString, int32> Want, Gaps;
	int32 Spare = 0;
	for (const FPendingDelivery& P : Pending) if (P.Kits > 0) Want.FindOrAdd(P.KitName) += P.Kits;
	for (TActorIterator<ACardboardActor> It(W); It; ++It) if (!It->Kit.IsEmpty() && !It->IsActorBeingDestroyed()) Want.FindOrAdd(It->Kit)++;
	TMap<const ARackActor*, int32> In;
	float Draw = CrahWatts();
	TArray<APCBuildActor*> Dark;
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
	{
		APCBuildActor* M = *It;
		if (M->IsActorBeingDestroyed() || !M->IsNode()) continue;
		if (!M->bFinished) { if (M->Kit.Num() > 0) { C.Building++; Want.FindOrAdd(M->Design)++; } continue; }
		if (!M->Rack) { if (!M->IsHidden()) { C.Waiting++; Want.FindOrAdd(M->Design)++; } continue; }
		In.FindOrAdd(M->Rack)++;
		const float Watts = M->State.Stats().Watts;
		if (M->bOn && M->Outlet) Draw += Watts;
		if (M->bWaitPower) Dark.Add(M);
		if (M->bRunning) C.Ready++;
	}
	// engineers switch a server on when there is power for it, so they never trip the main breaker
	for (APCBuildActor* M : Dark)
	{
		if (!M->Outlet || !M->Net) continue;
		const float Watts = M->State.Stats().Watts;
		if (bTripped || Draw + Watts > Capacity() * 0.99f) { C.NoPower++; continue; }
		Draw += Watts;
		M->bWaitPower = false;
		M->bOn = true;
		if (M->WorkloadIdx < 0) AutoWorkload(M);
		if (KitCounter++ % 2 == 0) TySfx::Play(W, TEXT("boot"), 0.25f, 0.1f);
	}
	for (TActorIterator<ARackActor> It(W); It; ++It)
	{
		if (It->IsActorBeingDestroyed() || !It->Space) continue;
		const int32 N = In.FindRef(*It);
		if (It->Plan.IsEmpty()) Spare += ARackActor::NumSlots - N;
		else Gaps.FindOrAdd(It->Plan) += FMath::Max(0, It->PlanCount - N);
	}
	for (const auto& KV : Want) Spare -= FMath::Max(0, KV.Value - Gaps.FindRef(KV.Key));
	C.Slots = FMath::Max(0, C.Coming + C.Boxes + C.Building + C.Waiting + Spare);
	// what is on the shelves already or on its way
	auto Have = [&C](FName Id, int32 N)
	{
		const FPartDef* D = FCatalog::Find(Id);
		if (!D) return;
		if (D->Cat == EPartCat::Rack && D->Tag3 == TEXT("Switch")) C.Switches += N;
		else if (D->Cat == EPartCat::Cable && CableKind(*D) == EPort::RackPower) C.Power += N;
		else if (D->Cat == EPartCat::Cable && CableKind(*D) == EPort::Fiber) C.Fiber += N;
	};
	for (TActorIterator<APartActor> It(W); It; ++It) if (!It->IsActorBeingDestroyed()) Have(It->PartId, 1);
	for (TActorIterator<ACardboardActor> It(W); It; ++It) if (It->Kit.IsEmpty() && !It->IsActorBeingDestroyed()) for (FName Id : It->Contents) Have(Id, 1);
	for (const FPendingDelivery& P : Pending) if (P.Kits == 0) for (FName Id : P.Items) Have(Id, 1);
	for (const auto& KV : Truck) Have(KV.Key, KV.Value);
	Crew = C;
	{
		int32 Sw, Pw, Fb;
		RackNeeds(0, Sw, Pw, Fb);
		C.Switches = FMath::Max(0, Sw - C.Switches);
		C.Power = FMath::Max(0, Pw - C.Power);
		C.Fiber = FMath::Max(0, Fb - C.Fiber);
	}

	FString Need;
	const int32 Servers_ = C.Coming + C.Boxes + C.Building + C.Waiting;
	if (Techs == 0) { if (Servers_ > 0) Need = TEXT("There is nobody to build your servers. Hire an engineer in CrewUp."); }
	else if (Servers_ > C.Slots) Need = FString::Printf(TEXT("Your engineers need room for %d more servers. Order %d more racks."), Servers_ - C.Slots, FMath::DivideAndRoundUp(Servers_ - C.Slots, ARackActor::NumSlots));
	else if (C.Switches + C.Power + C.Fiber > 0)
	{
		TArray<FString> L;
		if (C.Switches > 0) L.Add(FString::Printf(TEXT("%d network switch%s"), C.Switches, C.Switches == 1 ? TEXT("") : TEXT("es")));
		if (C.Power > 0) L.Add(FString::Printf(TEXT("%d rack power cable%s"), C.Power, C.Power == 1 ? TEXT("") : TEXT("s")));
		if (C.Fiber > 0) L.Add(FString::Printf(TEXT("%d fiber cable%s"), C.Fiber, C.Fiber == 1 ? TEXT("") : TEXT("s")));
		FString Kinds_ = C.Switches > 0 ? TEXT("switches") : TEXT("");
		if (C.Power + C.Fiber > 0) Kinds_ += Kinds_.IsEmpty() ? TEXT("cables") : TEXT(" or cables");
		FString S = L[0];
		for (int32 i = 1; i < L.Num(); i++) S += (i == L.Num() - 1 ? TEXT(" and ") : TEXT(", ")) + L[i];
		Need = FString::Printf(TEXT("There are no more %s on the shelves, and the racks need %s."), *Kinds_, *S);
	}
	else if (C.NoPower > 0) Need = FString::Printf(TEXT("%d server%s waiting for power. Order more from the electrician."), C.NoPower, C.NoPower == 1 ? TEXT(" is") : TEXT("s are"));
	NeedT -= 1.f;
	// said out loud when it starts, then it stays on the laptop
	if (!Need.IsEmpty() && StaffNeed.IsEmpty() && NeedT <= 0.f) { Notify(Need); NeedT = 45.f; }
	StaffNeed = Need;
	if (NewlyRacked > 0 && Servers_ == 0)
	{
		Notify(FString::Printf(TEXT("All your servers are in the racks. %d new one%s."), NewlyRacked, NewlyRacked == 1 ? TEXT("") : TEXT("s")));
		NewlyRacked = 0;
	}
}

void ATycoonGameMode::RackNeeds(int32 More, int32& Switches, int32& Power, int32& Fiber) const
{
	Switches = Power = Fiber = 0;
	TMap<const ARackActor*, int32> In;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (It->Rack && !It->IsActorBeingDestroyed()) In.FindOrAdd(It->Rack)++;
	int32 Servers_ = More + Crew.Coming + Crew.Boxes + Crew.Building + Crew.Waiting;
	TArray<const ARackActor*> Empty;
	auto Count = [&](const ARackActor* R) { Switches += R->bSwitch ? 0 : 1; Power += R->Outlet ? 0 : 1; Fiber += R->Net ? 0 : 1; };
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		if (It->IsActorBeingDestroyed() || !It->Space) continue;
		const int32 N = In.FindRef(*It);
		if (N == 0) { Empty.Add(*It); continue; }
		Servers_ -= ARackActor::NumSlots - N;
		Count(*It);
	}
	// the racks closest to ready are filled first; racks nobody needs yet can wait
	auto Lacks = [](const ARackActor& R) { return (R.bSwitch ? 0 : 1) + (R.Outlet ? 0 : 1) + (R.Net ? 0 : 1); };
	Empty.Sort([&Lacks](const ARackActor& A, const ARackActor& B) { return Lacks(A) < Lacks(B); });
	for (int32 i = 0; i < Empty.Num() && Servers_ > 0; i++, Servers_ -= ARackActor::NumSlots) Count(Empty[i]);
}

// What to put in the cart so this many more servers have somewhere to go, on top of everything already ordered or in the cart.
TMap<FName, int32> ATycoonGameMode::RackKit(int32 More) const
{
	TMap<FName, int32> Out;
	const FName Rack("rack_42");
	int32 Ahead = Cart.FindRef(Rack);
	for (const FPendingDelivery& P : Pending) if (P.Kits == 0) for (FName Id : P.Items) Ahead += Id == Rack ? 1 : 0;
	const int32 Short = More + Crew.Coming + Crew.Boxes + Crew.Building + Crew.Waiting - Crew.Slots - Ahead * ARackActor::NumSlots;
	int32 Free = TyDC::Pods * 2 * TyDC::Spaces - Ahead;
	Free -= Truck.FindRef(Rack);
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) Free--;
	const int32 Racks = FMath::Clamp(FMath::DivideAndRoundUp(FMath::Max(0, Short), ARackActor::NumSlots), 0, FMath::Max(0, Free));
	int32 NeedSwitch, NeedPower, NeedFiber;
	RackNeeds(More, NeedSwitch, NeedPower, NeedFiber);
	NeedSwitch += Ahead + Racks - Crew.Switches;
	NeedPower += Ahead + Racks - Crew.Power;
	NeedFiber += Ahead + Racks - Crew.Fiber;
	// the cheapest switch that keeps up with a rack full of AI servers, and the shortest cables: the tap is right over the rack
	const FPartDef *Sw = nullptr, *Pw = nullptr, *Fb = nullptr;
	float Want = 0.f;
	for (int32 i = 0; i < Workloads().Num(); i++) Want = FMath::Max(Want, TyNet::ServerNeeds(i));
	Want = FMath::Max(Want, TyNet::TrainingNeeds) * ARackActor::NumSlots;
	for (const FPartDef& D : FCatalog::All())
	{
		if (D.Stage > 2) continue;
		const int32 InCart = Cart.FindRef(D.Id);
		if (D.Cat == EPartCat::Rack && D.Tag3 == TEXT("Switch"))
		{
			NeedSwitch -= InCart;
			const bool bOk = TyNet::SwitchGbps(D.Id) >= Want, bHad = Sw && TyNet::SwitchGbps(Sw->Id) >= Want;
			if (!Sw || (bOk && (!bHad || D.Price < Sw->Price)) || (!bOk && !bHad && TyNet::SwitchGbps(D.Id) > TyNet::SwitchGbps(Sw->Id))) Sw = &D;
		}
		else if (D.Cat == EPartCat::Cable && CableKind(D) == EPort::RackPower) { NeedPower -= InCart; if (!Pw || D.Price < Pw->Price) Pw = &D; }
		else if (D.Cat == EPartCat::Cable && CableKind(D) == EPort::Fiber) { NeedFiber -= InCart; if (!Fb || D.Price < Fb->Price) Fb = &D; }
	}
	if (Racks > 0) Out.Add(Rack, Racks);
	if (NeedSwitch > 0 && Sw) Out.Add(Sw->Id, NeedSwitch);
	if (NeedPower > 0 && Pw) Out.Add(Pw->Id, NeedPower);
	if (NeedFiber > 0 && Fb) Out.Add(Fb->Id, NeedFiber);
	return Out;
}

// ---------------------------------------------------------------- cables in the hot aisles

void ATycoonGameMode::SyncAisles()
{
	if (Stage != 2 || !Rooms[2].bBuilt) return;
	const FVector O = Rooms[2].Origin;
	const int32 Trays = TyDC::Pods * 2;
	struct FRun { int32 Space; int32 Servers; bool bPower, bFiber; };
	TArray<TArray<FRun>> On;
	On.SetNum(Trays);
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		if (!It->Space || It->IsActorBeingDestroyed() || (!It->Outlet && !It->Net)) continue;
		const FVector D = It->GetActorLocation() - O;
		const int32 p = FMath::Clamp(FMath::RoundToInt32((D.Y - TyDC::PodY(0)) / 600.f), 0, TyDC::Pods - 1);
		const int32 Side = D.Y > TyDC::PodY(p) ? 1 : 0;
		FRun R;
		R.Space = FMath::RoundToInt32((D.X - TyDC::FirstX) / TyDC::Pitch);
		R.Servers = It->Nodes().Num();
		R.bPower = It->Outlet != nullptr;
		R.bFiber = It->Net != nullptr;
		On[p * 2 + Side].Add(R);
	}
	if (AisleHash.Num() != Trays) { AisleHash.Init(0, Trays); AisleCables.SetNumZeroed(Trays); }
	for (int32 t = 0; t < Trays; t++)
	{
		// the ones that come from furthest away lie at the bottom
		On[t].Sort([](const FRun& A, const FRun& B) { return A.Space > B.Space; });
		uint32 Hash = 7;
		for (const FRun& R : On[t]) Hash = HashCombine(Hash, GetTypeHash(R.Space * 64 + R.Servers * 4 + (R.bPower ? 2 : 0) + (R.bFiber ? 1 : 0)));
		if (Hash == AisleHash[t]) continue;
		AisleHash[t] = Hash;
		if (!AisleCables[t])
		{
			AisleCables[t] = GetWorld()->SpawnActor<ARoomActor>();
			AisleCables[t]->Pivot->SetMobility(EComponentMobility::Movable);
		}
		FPrimBatch& B = AisleCables[t]->Vis;
		B.Clear();
		B.Init(AisleCables[t], AisleCables[t]->Pivot, true);
		const float s = t % 2 ? 1.f : -1.f, Y = O.Y + TyDC::PodY(t / 2), Mid = Y + s * TyDC::TrayY, Z0 = O.Z + TyDC::TrayZ;
		const float End = O.X + TyDC::FirstX - TyDC::Pitch * 0.5f + 14.f;
		auto Piece = [&B](const FVector& P, const FVector& Q, float Thick, const FLinearColor& Col)
		{
			const FVector D = Q - P;
			if (D.Size() > 0.1f) B.Add(EShape::Cylinder, (P + Q) * 0.5f, FVector(Thick, Thick, D.Size() + Thick * 0.5f), FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator(), Col, 0.f, 0.55f);
		};
		// one cable: out of the top of the rack's back, over the edge of the tray, and along it to the end of the aisle
		auto Run = [&](int32 Space, float Off, float Lane, float Up, float Thick, const FLinearColor& Col)
		{
			const float X = O.X + TyDC::FirstX + Space * TyDC::Pitch + Off;
			const float Ly = Mid + Lane, Lz = Z0 + Up + Thick * 0.5f;
			const FVector P0(X, Y + s * 71.f, O.Z + 186.f), P1(X, Y + s * 69.f, O.Z + 206.f), P2(X - 3.f, Y + s * 58.f, Z0 + 12.f + Up * 0.4f), P3(X - 10.f, (Ly + Y + s * 50.f) * 0.5f, Lz + 5.f), P4(X - 24.f, Ly, Lz);
			Piece(P0, P1, Thick, Col); Piece(P1, P2, Thick, Col); Piece(P2, P3, Thick, Col); Piece(P3, P4, Thick, Col);
			Piece(P4, FVector(End, Ly, Lz), Thick, Col);
			Piece(FVector(End, Ly, Lz), FVector(End, Ly, O.Z + 237.f), Thick, Col);
		};
		const FLinearColor Power(0.02f, 0.02f, 0.024f), Feed(0.85f, 0.26f, 0.03f), Fiber(0.95f, 0.66f, 0.04f);
		const FLinearColor Data[4] = {FLinearColor(0.04f, 0.5f, 0.52f), FLinearColor(0.03f, 0.2f, 0.75f), FLinearColor(0.6f, 0.62f, 0.64f), FLinearColor(0.04f, 0.5f, 0.52f)};
		int32 NPower = 0, NFiber = 0, NData = 0;
		for (const FRun& R : On[t])
		{
			if (R.bPower)
			{
				Run(R.Space, 21.f, s * (13.f - (NPower % 4) * 2.5f), (NPower / 4) * 2.3f, 2.3f, NPower % 5 == 2 ? Feed : Power);
				NPower++;
			}
			if (R.bFiber)
			{
				Run(R.Space, -23.f, s * (2.4f - (NFiber % 3) * 1.2f), (NFiber / 3) * 1.1f, 1.1f, Fiber);
				NFiber++;
				for (int32 k = 0; k < R.Servers; k++)
				{
					Run(R.Space, -18.f + k * 2.2f, s * (-2.4f - (NData % 12) * 0.95f), (NData / 12) * 0.9f, 0.9f, Data[(R.Space + k / 4) % 4]);
					NData++;
				}
			}
		}
		// tied down every metre or so where it is thick enough
		if (NData + NPower > 6)
			for (float X = End + 60.f; X < O.X + TyDC::FirstX + On[t].Last().Space * TyDC::Pitch - 20.f; X += 95.f)
				B.Box(FVector(X, Mid - s * 7.6f, Z0 + NData / 12 * 0.45f + 0.8f), FVector(2.f, 12.4f, NData / 12 * 0.9f + 1.8f), FLinearColor(0.015f, 0.015f, 0.017f), 0.f, 0.9f);
	}
}

// ---------------------------------------------------------------- disk lights and fans

void ATycoonGameMode::TurnFans(float DT)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
	{
		APCBuildActor* M = *It;
		if (M->Vis.Fans.Num() == 0 || M->IsActorBeingDestroyed()) continue;
		const bool bOn = M->IsLive() || M->bRunning;
		if (!bOn && M->FanSpeed < 1.f) continue;
		if (FVector::DistSquared(M->GetActorLocation(), Eye) > FMath::Square(1100.f)) continue;
		// working hard they spin faster than when the machine is just on
		M->FanSpeed = FMath::FInterpTo(M->FanSpeed, M->bRunning ? 1080.f : bOn ? 420.f : 0.f, DT, bOn ? 1.6f : 0.9f);
		M->FanAngle = FMath::Fmod(M->FanAngle + M->FanSpeed * DT, 360.f);
		M->Vis.TurnFans(M->FanAngle);
	}
}

void ATycoonGameMode::BlinkServers(float DT)
{
	BlinkT += DT;
	if (Stage != 2 || BlinkT < 0.09f) return;
	BlinkT = 0.f;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
	{
		APCBuildActor* M = *It;
		if (!M->Rack || M->IsActorBeingDestroyed()) continue;
		const float D = FVector::DistSquared(M->GetActorLocation(), Eye);
		M->ShowBlink(M->bRunning && D < FMath::Square(M->bBlinking ? 900.f : 800.f));
	}
}
