// Deliveries that don't fit wait in the truck, racks are ordered ready made, and the warehouse's cooling bays fill themselves.
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHall.h"
#include "TycoonHeat.h"
#include "TycoonLayout.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// ---------------------------------------------------------------- the truck

// A free piece of floor as close to a point as possible, always inside the building.
bool ATycoonGameMode::FreeFloor(const FVector& Near, const FVector& Half, FVector& Out) const
{
	const FRoom& R = CurRoom();
	const float Side = FMath::Max(Half.X, Half.Y) + 12.f;
	auto Inside = [&](const FVector& P)
	{
		return P.X > R.Origin.X - R.HX + Side && P.X < R.Origin.X + R.HX - Side && P.Y > R.Origin.Y - R.HY + Side && P.Y < R.Origin.Y + R.Far() - Side;
	};
	for (int32 Ring = 0; Ring < 8; Ring++)
		for (int32 x = -Ring; x <= Ring; x++)
			for (int32 y = -Ring; y <= Ring; y++)
			{
				if (FMath::Max(FMath::Abs(x), FMath::Abs(y)) != Ring) continue;
				const FVector P(Near.X + x * 45.f, Near.Y + y * 45.f, R.Origin.Z + 0.5f);
				if (!Inside(P)) continue;
				bool bRackSpace = false;
				if (Stage == 2) for (const ATycoonProp* O : R.Outlets) bRackSpace |= O->bRackFeed && FVector::Dist2D(O->GetActorLocation(), P) < Side + 50.f;
				if (bRackSpace || !TyLayout::RoomFor(GetWorld(), P, FRotator::ZeroRotator, Half + FVector(4.f, 4.f, 0.f), nullptr)) continue;
				Out = P;
				return true;
			}
	return false;
}

// Puts one thing where it belongs: racks in the row, liquid cooling on a rack, coolers in their bays, parts on the shelves.
// Says no when there is nowhere to put it.
bool ATycoonGameMode::PlaceGoods(FName Id, const FVector& From, int32 Nth)
{
	const FPartDef* D = FCatalog::Find(Id);
	if (!D) return true;
	UWorld* W = GetWorld();
	if (Stage == 2 && D->Cat == EPartCat::Rack && D->Tag3 == TEXT("Rack")) return StandRack(false) != nullptr;
	if (Stage == 2 && D->Cat == EPartCat::Rack && D->Tag3 == TEXT("Liquid")) return FitLiquid();
	if (D->Cat == EPartCat::Cooling && Stage == 2) return false; // the hall has its own
	if (Stage == 1 && (D->Id == FName("fan_drum") || D->Id == FName("ac_floor")) && InstallCooler(Id)) return true;
	APartActor* P = APartActor::Spawn(W, Id, From + FVector(0, 0, 500.f));
	if (!P) return true;
	FTransform To;
	if (!TyLayout::PutAway(W, CurRoom(), P, To))
	{
		FVector At;
		if ((TyLayout::Storable(Id) && D->Cat != EPartCat::Case) || !FreeFloor(From, P->Box->GetUnscaledBoxExtent(), At)) { P->Destroy(); return false; }
		To = FTransform(FRotator::ZeroRotator, At);
	}
	P->SetActorTransform(To);
	if (ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController()))
	{
		FTween T;
		T.A = P;
		T.From = FTransform(To.GetRotation(), From + FVector(0, 0, 30.f));
		T.To = To;
		T.Dur = 0.4f + FMath::Min(Nth, 12) * 0.05f;
		PC->Tweens.Add(MoveTemp(T));
	}
	return true;
}

void ATycoonGameMode::ToTruck(FName Id, int32 Count)
{
	if (Count <= 0 || !FCatalog::Find(Id)) return;
	Truck.FindOrAdd(Id) += Count;
	TruckWait.FindOrAdd(Id) = GetWorld()->GetTimeSeconds() + 4.0;
}

// As soon as there is room for it, the next thing comes off the truck by itself.
void ATycoonGameMode::TickTruck(float DT)
{
	TruckT += DT;
	if (TruckT < 0.35f || Truck.Num() == 0) return;
	TruckT = 0.f;
	const FRoom& R = CurRoom();
	const FVector From = R.Delivery.Num() > 0 ? R.Delivery[0] : R.Start;
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<FName> Ids;
	Truck.GetKeys(Ids);
	for (FName Id : Ids)
	{
		double& Next = TruckWait.FindOrAdd(Id);
		if (Now < Next) continue;
		if (!PlaceGoods(Id, From, 0)) { Next = Now + 4.0 + FMath::FRand(); return; }
		if (--Truck.FindChecked(Id) <= 0) { Truck.Remove(Id); TruckWait.Remove(Id); }
		return;
	}
}

// What never got off the truck goes back for what you paid.
void ATycoonGameMode::SendBack(FName Id)
{
	const FPartDef* D = FCatalog::Find(Id);
	const int32 N = Truck.FindRef(Id);
	if (!D || N <= 0) return;
	const double Back = (double)D->Price * N;
	Cash += Back;
	Truck.Remove(Id);
	TruckWait.Remove(Id);
	TySfx::Play(GetWorld(), TEXT("coins"));
	Notify(FString::Printf(TEXT("%d x %s went back. You got $%.0f."), N, *D->Label(), Back));
}

// ---------------------------------------------------------------- cooling bays

bool ATycoonGameMode::InstallCooler(FName Id)
{
	if (Stage != 1) return false;
	const FPartDef* D = FCatalog::Find(Id);
	if (!D) return false;
	const FVector P = PartHalfExtent(*D), Half(FMath::Min(P.X, P.Y), FMath::Max(P.X, P.Y), P.Z);
	FRoom& R = Rooms[1];
	int32 Bay = 0;
	for (const FLevel& L : R.Levels)
	{
		if (L.Kind != ELevel::Cooling) continue;
		Bay++;
		const FVector At = L.A + L.Dir * (L.Len * 0.5f) + FVector(0, 0, 0.3f);
		const FRotator Rot(0, L.Out.Rotation().Yaw, 0);
		if (!TyLayout::RoomFor(GetWorld(), At, Rot, Half, nullptr)) continue;
		ACoolerActor* C = ACoolerActor::Spawn(GetWorld(), Id, At, Rot);
		if (!C) return false;
		TySfx::Play(GetWorld(), TEXT("putdown"));
		if (PotentialDraw + D->Watts > Capacity())
		{
			Notify(FString::Printf(TEXT("%s stands in cooling bay %d, but there isn't enough power to plug it in."), *D->Label(), Bay));
			return true;
		}
		ATycoonProp* Own = nullptr;
		for (ATycoonProp* O : R.Outlets) if (!O->bStrip && FVector::Dist2D(O->GetActorLocation(), At) < 70.f) Own = O;
		TyCable::Auto(this, C, EPort::Power, Own);
		SyncCables();
		PotentialDraw += D->Watts;
		Notify(FString::Printf(TEXT("%s is running in cooling bay %d."), *D->Label(), Bay));
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- whole racks

int32 ATycoonGameMode::FreeSpaces() const
{
	if (Stage != 2) return 0;
	int32 N = TyDC::Pods * 2 * TyDC::Spaces;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) N -= It->IsActorBeingDestroyed() ? 0 : 1;
	for (const FPendingDelivery& P : Pending)
	{
		N -= P.Racks;
		if (P.Kits == 0) for (FName Id : P.Items) N -= Id == FName("rack_42") ? 1 : 0;
	}
	return FMath::Max(0, N - Truck.FindRef(FName("rack_42")));
}

// the rack itself, what makes it work, and the servers in it
int64 ATycoonGameMode::RackPrice(const FServerDesign& D, bool bFactory) const
{
	auto Price = [](FName Id) { const FPartDef* P = FCatalog::Find(Id); return P ? P->Price : 0; };
	const int64 Servers_ = (int64)DesignPrice(D.Make()) * D.PerRack;
	return Price(FName("rack_42")) + Price(D.Switch) + (D.bLiquid ? Price(FName("rack_liquid")) : 0) + Price(FName("cable_rack_3")) + Price(FName("cable_fiber_3"))
		+ (bFactory ? Servers_ * 103 / 100 : Servers_);
}

// A design needs a name before anything is built from it: racks and servers find each other by it.
void ATycoonGameMode::SaveDraft()
{
	auto Saved = [this](const FString& N) { return Servers.FindByPredicate([&N](const FServerDesign& X) { return X.Name == N; }); };
	if (Draft.Name.IsEmpty())
		for (int32 i = 0; i < 999 && (Draft.Name.IsEmpty() || Saved(Draft.Name)); i++)
			Draft.Name = i < 26 ? FString::Printf(TEXT("Server %c"), TEXT('A') + i) : FString::Printf(TEXT("Server %d"), i);
	if (FServerDesign* Old = Saved(Draft.Name)) *Old = Draft;
	else
	{
		if (Servers.Num() >= 24) Servers.RemoveAt(0);
		Servers.Add(Draft);
	}
}

bool ATycoonGameMode::OrderRacks(int32 Count, bool bFactory)
{
	auto No = [this](const FString& Why) { TySfx::Play(GetWorld(), TEXT("error")); Notify(Why); return false; };
	if (Stage < 2) return No(TEXT("Racks need a datacenter."));
	Count = FMath::Clamp(Count, 1, TyDC::Pods * 2 * TyDC::Spaces);
	const FBuildState B = Draft.Make();
	const FString Err = B.CheckBoot();
	if (!Err.IsEmpty()) return No(Err);
	const int32 Free = FreeSpaces();
	if (Count > Free) return No(Free == 0 ? FString(TEXT("Every rack space in the hall is taken.")) : FString::Printf(TEXT("There is only room for %d more rack%s."), Free, Free == 1 ? TEXT("") : TEXT("s")));
	const int64 Price = RackPrice(Draft, bFactory) * Count;
	if (Cash < Price) return No(TEXT("Not enough cash."));
	SaveDraft();
	Cash -= Price;
	bBoughtAny = true;
	FPendingDelivery P;
	P.Racks = Count;
	P.bFactory = bFactory;
	P.Design = Draft;
	P.Due = GetWorld()->GetTimeSeconds() + 3.f;
	Pending.Add(P);
	TySfx::Play(GetWorld(), TEXT("order"));
	Notify(FString::Printf(TEXT("Ordered %d rack%s of %s.%s"), Count, Count == 1 ? TEXT("") : TEXT("s"), *Draft.Name,
		bFactory ? TEXT(" They arrive ready to run.") : Techs > 0 ? TEXT(" Your engineers build the servers.") : TEXT(" Hire an engineer in CrewUp to build the servers.")));
	return true;
}

// One rack of an order: stands it in the row with everything it needs, and the servers either in it or on their way in parts.
bool ATycoonGameMode::SpawnRack(FPendingDelivery& P)
{
	ARackActor* Rk = StandRack(true);
	if (!Rk) return false;
	const FServerDesign& D = P.Design;
	Rk->bSwitch = true;
	Rk->SwitchId = D.Switch;
	Rk->bLiquid = D.bLiquid;
	Rk->Plan = D.Name;
	Rk->PlanCount = D.PerRack;
	TyCable::Auto(this, Rk, EPort::RackPower, Rk->Space);
	TyCable::Auto(this, Rk, EPort::Fiber);
	P.Racks--;
	if (P.bFactory)
	{
		const FBuildState B = D.Make();
		LearnDesign(B);
		for (int32 i = 0; i < D.PerRack; i++)
		{
			APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), B.Case, Rk->GetActorLocation() + FVector(0, 0, 400.f));
			M->State = B;
			M->bFinished = true;
			M->bOn = false;
			M->bWaitPower = true;
			M->Patch = 3;
			M->Design = D.Name;
			EnsureName(M);
			M->Rebuild();
			Rk->Mount(M, i);
			AutoWorkload(M);
		}
		bBooted = bPlaced = true;
	}
	SyncCables();
	Rk->Rebuild();
	TySfx::Play(GetWorld(), TEXT("putdown"));
	return true;
}

bool ATycoonGameMode::FitLiquid()
{
	// the fullest rack that is still cooled by air
	ARackActor* Best = nullptr;
	int32 Most = -1;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		if (It->IsActorBeingDestroyed() || It->bLiquid || !It->Space) continue;
		const int32 N = It->Nodes().Num();
		if (N > Most) { Most = N; Best = *It; }
	}
	if (!Best) return false;
	Best->bLiquid = true;
	Best->Rebuild();
	TySfx::Play(GetWorld(), TEXT("install"), 0.5f, 0.1f);
	return true;
}

TArray<ATycoonGameMode::FRackGroup> ATycoonGameMode::RackGroups() const
{
	TMap<const ARackActor*, TArray<const APCBuildActor*>> In;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (It->Rack && !It->IsActorBeingDestroyed()) In.FindOrAdd(It->Rack).Add(*It);
	TArray<FRackGroup> Out;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		ARackActor* R = *It;
		if (R->IsActorBeingDestroyed() || !R->Space) continue;
		FRackGroup G;
		float Draw = 0.f;
		bool bMixed = false;
		if (const TArray<const APCBuildActor*>* Ms = In.Find(R))
		{
			G.Servers = Ms->Num();
			for (const APCBuildActor* M : *Ms)
			{
				const FPartDef* D = M->State.Gpus.Num() > 0 ? FCatalog::Find(M->State.Gpus[0]) : nullptr;
				const FString Text = D ? FString::Printf(TEXT("%d x %s"), M->State.Gpus.Num(), *D->Label()) : FString(TEXT("no graphics cards"));
				bMixed |= !G.Holds.IsEmpty() && G.Holds != Text;
				G.Holds = Text;
				Draw += M->Watts;
			}
		}
		if (bMixed) G.Holds = TEXT("different servers");
		G.Plan = R->Plan;
		G.PlanCount = R->Plan.IsEmpty() ? ARackActor::NumSlots : R->PlanCount;
		G.Switch = R->bSwitch ? R->SwitchId : NAME_None;
		G.bLiquid = R->bLiquid;
		G.Key = FString::Printf(TEXT("%08x"), GetTypeHash(FString::Printf(TEXT("%s|%s|%d|%d|%s|%d"), *G.Plan, *G.Holds, G.Servers, G.PlanCount, *G.Switch.ToString(), G.bLiquid ? 1 : 0)));
		FRackGroup* Same = Out.FindByPredicate([&G](const FRackGroup& X) { return X.Key == G.Key; });
		if (!Same) Same = &Out[Out.Add(G)];
		Same->Racks.Add(R);
		Same->Watts += Draw;
		Same->bSlow |= R->NetFactor < 0.97f;
	}
	Out.Sort([](const FRackGroup& A, const FRackGroup& B) { return A.Racks.Num() * 10 + A.Servers > B.Racks.Num() * 10 + B.Servers; });
	return Out;
}

void ATycoonGameMode::RackAction(const FString& What, const FString& Key, const FString& Arg)
{
	TArray<FRackGroup> All = RackGroups();
	FRackGroup* G = All.FindByPredicate([&Key](const FRackGroup& X) { return X.Key == Key; });
	if (!G) return;
	auto Poor = [this]() { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash.")); };
	if (What == TEXT("liquid") && !G->bLiquid)
	{
		const FPartDef* Kit = FCatalog::Find(FName("rack_liquid"));
		int32 N = 0;
		for (ARackActor* R : G->Racks)
		{
			// kits you already own go first
			if (int32* Own = Truck.Find(Kit->Id)) { if (--*Own <= 0) Truck.Remove(Kit->Id); }
			else if (Cash >= Kit->Price) Cash -= Kit->Price;
			else break;
			R->bLiquid = true;
			R->Rebuild();
			N++;
		}
		if (N == 0) { Poor(); return; }
		TySfx::Play(GetWorld(), TEXT("install"));
		Notify(FString::Printf(TEXT("%d rack%s liquid cooled now."), N, N == 1 ? TEXT(" is") : TEXT("s are")));
	}
	else if (What == TEXT("switch"))
	{
		const FPartDef* New = FCatalog::Find(FName(*Arg));
		if (!New || New->Tag3 != TEXT("Switch") || New->Id == G->Switch) return;
		const FPartDef* Old = FCatalog::Find(G->Switch);
		const int32 Each = New->Price - (Old ? SellPrice(*Old) : 0);
		int32 N = 0;
		for (ARackActor* R : G->Racks)
		{
			if (Cash < Each) break;
			Cash -= Each;
			R->bSwitch = true;
			R->SwitchId = New->Id;
			R->Rebuild();
			N++;
		}
		if (N == 0) { Poor(); return; }
		SyncCables();
		TySfx::Play(GetWorld(), TEXT("install"));
		Notify(FString::Printf(TEXT("%s is in %d rack%s now."), *New->Label(), N, N == 1 ? TEXT("") : TEXT("s")));
	}
	else if (What == TEXT("fill"))
	{
		// what the rack was ordered for, or what is on the drawing board if it has no plan
		const FServerDesign* Own = G->Plan.IsEmpty() ? nullptr : Servers.FindByPredicate([G](const FServerDesign& X) { return X.Name == G->Plan; });
		if (!Own) SaveDraft();
		const FServerDesign D = Own ? *Own : Draft;
		const int32 Gap = (ARackActor::NumSlots - G->Servers) * G->Racks.Num();
		// servers of this kind that are on their way already
		int32 Coming = 0;
		for (const FPendingDelivery& P : Pending) if (P.KitName == D.Name) Coming += P.Kits;
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) if (It->Kit == D.Name && !It->IsActorBeingDestroyed()) Coming++;
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (!It->Rack && It->Design == D.Name && !It->IsActorBeingDestroyed()) Coming++;
		if (Gap - Coming <= 0) { Notify(TEXT("The servers for these racks are already on their way.")); return; }
		if (!OrderServers(D, Gap - Coming)) return;
		for (ARackActor* R : G->Racks) { R->Plan = D.Name; R->PlanCount = ARackActor::NumSlots; }
	}
	else if (What == TEXT("free")) for (ARackActor* R : G->Racks) { R->Plan.Empty(); R->PlanCount = ARackActor::NumSlots; }
	else if (What == TEXT("plan"))
	{
		SaveDraft();
		for (ARackActor* R : G->Racks) { R->Plan = Draft.Name; R->PlanCount = ARackActor::NumSlots; }
		Notify(FString::Printf(TEXT("Your engineers only put %s in %s from now on."), *Draft.Name, G->Racks.Num() == 1 ? TEXT("that rack") : TEXT("those racks")));
	}
}
