#include "TycoonStaff.h"
#include "TycoonProf.h"
#include "TycoonCables.h"
#include "TycoonBoxes.h"
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"

namespace
{
	const float kLift = 0.8f, kHandOver = 0.45f, kWork = 4.5f;

	bool Claimed(UWorld* W, const AStaffActor* Me, const APCBuildActor* M)
	{
		for (TActorIterator<AStaffActor> It(W); It; ++It)
			if (*It != Me && It->Job.Get() == M) return true;
		return false;
	}

	int32 SlotsPromised(UWorld* W, const AStaffActor* Me, const ARackActor* R)
	{
		int32 N = 0;
		for (TActorIterator<AStaffActor> It(W); It; ++It)
			if (*It != Me && It->ToRack.Get() == R) N++;
		return N;
	}
}

AStaffActor::AStaffActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Person = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Person"));
	Person->SetupAttachment(Pivot);
	Person->SetRelativeRotation(FRotator(0, -90.f, 0)); // the model faces +Y
	Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AStaffActor::Play(UAnimSequence* A, bool bLoop, float Rate)
{
	if (!A || Person->AnimationData.AnimToPlay == A) return;
	Person->PlayAnimation(A, bLoop);
	Person->AnimationData.AnimToPlay = A;
	Person->SetPlayRate(Rate);
}

void AStaffActor::FaceTowards(const FVector& P, float DT)
{
	const FVector D = P - GetActorLocation();
	if (D.SizeSquared2D() < 1.f) return;
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, D.Rotation().Yaw, 0), DT, 8.f));
}

AStaffActor* AStaffActor::Spawn(UWorld* W, int32 InStage, int32 Index)
{
	const ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>();
	const FRoom& R = GM->Rooms[InStage];
	const FVector At(R.Start.X + 60.f, R.Start.Y + (Index - 2) * 75.f, R.Origin.Z);
	AStaffActor* A = W->SpawnActor<AStaffActor>(AStaffActor::StaticClass(), FTransform(At));
	A->Stage = InStage;
	A->Wait = 1.f + Index;
	A->Index = Index;
	if (InStage == 2) A->Speed = 250.f;
	// five different people, in hiring order
	const int32 Who = Index % 5;
	// OldEngineers=True under [Hyperscaler] in Config/DefaultGame.ini brings the first look back
	bool bOld = false;
	GConfig->GetBool(TEXT("Hyperscaler"), TEXT("OldEngineers"), bOld, GGameIni);
	auto Path = [Who, bOld](const TCHAR* Suffix)
	{
		const FString Set = FString::Printf(TEXT("%s%d"), bOld ? TEXT("tech") : TEXT("crew"), Who), N = Set + Suffix;
		return FString::Printf(TEXT("/Game/Characters/%s/%s/SkeletalMeshes/%s.%s"), bOld ? TEXT("Tech") : TEXT("Crew"), *Set, *N, *N);
	};
	A->Person->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, *Path(TEXT(""))));
	A->AnimIdle = LoadObject<UAnimSequence>(nullptr, *Path(TEXT("Idle")));
	A->AnimWalk = LoadObject<UAnimSequence>(nullptr, *Path(TEXT("Walk")));
	A->AnimCarry = LoadObject<UAnimSequence>(nullptr, *Path(TEXT("Carry")));
	A->AnimPickUp = LoadObject<UAnimSequence>(nullptr, *Path(TEXT("PickUp")));
	A->AnimFix = LoadObject<UAnimSequence>(nullptr, *Path(TEXT("Fix")));
	A->AnimWork = bOld ? A->AnimFix : LoadObject<UAnimSequence>(nullptr, *Path(TEXT("Work")));
	A->Play(A->AnimIdle, true);
	return A;
}

void AStaffActor::Drop()
{
	if (APCBuildActor* M = Job.Get())
		if (M->GetAttachParentActor() == this)
		{
			M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			M->SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z + 0.5f));
			M->SetActorEnableCollision(true);
		}
	if (ACardboardActor* K = Box.Get())
		if (K->GetAttachParentActor() == this)
		{
			K->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			K->SetActorLocation(GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0, 0, 0.5f));
			K->SetActorEnableCollision(true);
		}
	for (const TWeakObjectPtr<APartActor>& W : Parts)
		if (APartActor* P = W.Get())
			if (P->GetAttachParentActor() == this)
			{
				P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
				FTransform Home;
				const ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
				if (GM && TyLayout::PutAway(GetWorld(), GM->CurRoom(), P, Home)) P->SetActorTransform(Home);
				else P->SetActorLocation(GetActorLocation() + FVector(0, 0, 0.5f));
				P->SetActorEnableCollision(true);
			}
	Box.Reset();
	FitRack.Reset();
	Parts.Reset();
	InHand = 0;
	Bench = -1;
	Job.Reset();
	ToRack.Reset();
	ToOutlet.Reset();
	Doing = EDoing::Idle;
	Act = 0.f;
	bHandled = false;
	Path.Reset();
}

void AStaffActor::WalkTo(const FVector& To)
{
	const FVector From = GetActorLocation();
	Path.Reset();
	TArray<FVector> Found;
	if (TyCable::FloorPath(GetWorld(), From, To, 20000.f, Found))
		for (const FVector& P : Found) Path.Add(FVector(P.X, P.Y, From.Z));
	Path.Add(FVector(To.X, To.Y, From.Z));
}

bool AStaffActor::Walk(float DT)
{
	float Left = Speed * DT;
	FVector P = GetActorLocation();
	while (Path.Num() > 0 && Left > 0.f)
	{
		const FVector D = Path[0] - P;
		const float L = D.Size2D();
		if (L <= Left) { P = Path[0]; Left -= L; Path.RemoveAt(0); continue; }
		P += D / L * Left;
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, D.Rotation().Yaw, 0), DT, 10.f));
		Left = 0.f;
	}
	SetActorLocation(P);
	return Path.Num() == 0;
}

bool AStaffActor::FindJob(ATycoonGameMode* GM)
{
	UWorld* W = GetWorld();
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController());
	// a case you asked them to build comes first
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
	{
		APCBuildActor* M = *It;
		if (!M->bStaffBuild || M->bFinished || M->GetAttachParentActor() || M->IsActorBeingDestroyed()) continue;
		if ((PC && (M == PC->Held || M == PC->Ghost || M == PC->Build.PC.Get())) || Claimed(W, this, M)) continue;
		Job = M;
		Doing = EDoing::Going;
		WalkTo(M->GetActorLocation() + (GetActorLocation() - M->GetActorLocation()).GetSafeNormal2D() * 72.f);
		return true;
	}
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
	{
		APCBuildActor* M = *It;
		if (!M->bStaffJob || !M->bFinished || M->Rack || M->GetAttachParentActor() || M->IsActorBeingDestroyed()) continue;
		if ((PC && (M == PC->Held || M == PC->Ghost)) || Claimed(W, this, M)) continue;
		if (M->IsNode())
		{
			if (!ChooseRack(GM, M)) continue;
		}
		else
		{
			if (TyCable::Find(W, M, EPort::Power)) continue;
			for (ATycoonProp* O : GM->Rooms[GM->Stage].Outlets)
			{
				if (O->bRackFeed || O->bTripped || TyCable::FreePort(W, O, O->GetActorLocation()) < 0) continue;
				// leave room on the main breaker for what this machine draws
				if (GM->PotentialDraw + M->State.Stats().Watts > GM->Capacity()) continue;
				bool bTaken = false;
				for (TActorIterator<AStaffActor> S(W); S; ++S) bTaken |= *S != this && S->ToOutlet.Get() == O;
				if (!bTaken) { ToOutlet = O; break; }
			}
			bool bPort = false;
			for (ATycoonProp* N : GM->Rooms[GM->Stage].Net)
				bPort |= TyCable::PropKind(N) == EPort::Ethernet && TyCable::FreePort(W, N, N->GetActorLocation()) >= 0;
			if (!ToOutlet.IsValid() || !bPort) { ToOutlet.Reset(); continue; }
		}
		Job = M;
		Doing = EDoing::Fetching;
		WalkTo(M->GetActorLocation() + (GetActorLocation() - M->GetActorLocation()).GetSafeNormal2D() * 58.f);
		return true;
	}
	return false;
}

void AStaffActor::PickUp()
{
	APCBuildActor* M = Job.Get();
	TySfx::Play(GetWorld(), TEXT("pickup"), 0.4f, 0.1f);
	M->SetActorEnableCollision(false);
	const float Fwd = M->IsNode() ? 52.f : 42.f;
	M->SetActorLocationAndRotation(GetActorTransform().TransformPosition(FVector(Fwd, 0, 92)), FRotator(0, GetActorRotation().Yaw + 90.f, 0));
	M->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
}

void AStaffActor::Deliver(ATycoonGameMode* GM)
{
	APCBuildActor* M = Job.Get();
	UWorld* W = GetWorld();
	if (ARackActor* R = ToRack.Get())
	{
		const int32 Slot = R->FreeSlot();
		if (Slot < 0) { Drop(); Wait = 3.f; return; }
		bHandled = true;
		M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		M->bStaffJob = false;
		M->bOn = false;
		M->bWaitPower = true; // they press the button as soon as the rack is live and there is power to spare
		M->Patch = 3; // an engineer cables it up too
		R->Mount(M, Slot);
		if (M->WorkloadIdx < 0) GM->AutoWorkload(M);
		GM->bPlaced = true;
		TySfx::Play(W, TEXT("install"), 0.5f);
		GM->NewlyRacked++;
	}
	else if (ATycoonProp* O = ToOutlet.Get())
	{
		bHandled = true;
		const FRoom& Room = GM->Rooms[GM->Stage];
		FVector At = O->GetActorLocation() + O->Facing * 75.f;
		At.Z = Room.Origin.Z + 0.5f;
		// step sideways until the spot is free of other machines
		const FVector Side = FVector::CrossProduct(FVector::UpVector, O->Facing);
		for (float Off : {0.f, 65.f, -65.f, 130.f, -130.f, 195.f, -195.f})
		{
			bool bFree = true;
			for (APCBuildActor* Other : GM->GetMachines()) bFree &= Other == M || FVector::Dist2D(Other->GetActorLocation(), At + Side * Off) > 55.f;
			if (bFree) { At += Side * Off; break; }
		}
		M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		M->bStaffJob = false;
		M->bOn = true; // an engineer switches it on
		FRotator Turn(0, FMath::RadiansToDegrees(FMath::Atan2(-O->Facing.X, O->Facing.Y)), 0);
		TyLayout::FreeMachineSpot(W, Room, M, At, Turn);
		GM->PlaceMachineAt(M, At, Turn);
		TyCable::Auto(GM, M, EPort::Power, O);
		TyCable::Auto(GM, M, EPort::Ethernet);
		GM->SyncCables();
		GM->Notify(M->Outlet && M->Net ? FString::Printf(TEXT("An engineer set up %s and cabled it in."), *M->MachineName) : FString::Printf(TEXT("An engineer put %s down, but couldn't get a cable to it."), *M->MachineName));
	}
	Job.Reset();
	ToRack.Reset();
	ToOutlet.Reset();
	Wait = 1.f;
}

void AStaffActor::Think(ATycoonGameMode* GM)
{
	if (Stage == 2 ? FindHallJob(GM) : FindJob(GM)) return;
	// nothing to carry: go and look at a machine for a while
	TArray<APCBuildActor*> Ms = GM->GetMachines();
	if (Ms.Num() > 0)
	{
		APCBuildActor* M = Ms[FMath::RandRange(0, Ms.Num() - 1)];
		const FVector To = M->Rack ? M->Rack->GetActorTransform().TransformPosition(FVector(0, 115, 0)) : M->GetActorTransform().TransformPosition(FVector(0, 90, 0));
		WalkTo(To);
	}
	else
	{
		const FRoom& R = GM->Rooms[GM->Stage];
		WalkTo(R.Start + FVector(FMath::FRandRange(-60.f, 220.f), FMath::FRandRange(-160.f, 160.f), 0));
	}
	Wait = Stage == 2 ? FMath::FRandRange(1.5f, 4.f) : FMath::FRandRange(4.f, 9.f);
}

// ---------------------------------------------------------------- the datacenter

void AStaffActor::WalkNear(const AActor* A, float Dist)
{
	const FVector At = A->GetActorLocation();
	WalkTo(At + (GetActorLocation() - At).GetSafeNormal2D() * Dist);
}

FString AStaffActor::Says() const
{
	switch (Doing)
	{
	case EDoing::ToKit: case EDoing::LiftKit: case EDoing::CarryKit: case EDoing::PutKit: return TEXT("Fetching a server from the docks");
	case EDoing::Going: case EDoing::Assembling: return TEXT("Building a server");
	case EDoing::Fetching: case EDoing::Lifting: case EDoing::Carrying: case EDoing::Placing: return Job.IsValid() ? FString::Printf(TEXT("Racking %s"), *Job->MachineName) : FString(TEXT("Racking a server"));
	case EDoing::ToBox: case EDoing::OpenBox: return TEXT("Putting a delivery on the shelves");
	case EDoing::ToPart: case EDoing::GrabPart: return TEXT("Getting parts for a rack from the shelves");
	case EDoing::ToFit: case EDoing::Fit: return TEXT("Cabling up a rack");
	default: return TEXT("Keeping an eye on things");
	}
}

// The rack a finished server goes in: one that is ready to run it if there is one, and fill one up before starting on the next.
bool AStaffActor::ChooseRack(ATycoonGameMode* GM, const APCBuildActor* M)
{
	UWorld* W = GetWorld();
	TMap<const ARackActor*, int32> In;
	for (TActorIterator<APCBuildActor> It(W); It; ++It) if (It->Rack && !It->IsActorBeingDestroyed()) In.FindOrAdd(It->Rack)++;
	ARackActor* Best = nullptr;
	int32 BestScore = -1;
	for (TActorIterator<ARackActor> R(W); R; ++R)
	{
		if (!R->Space || R->IsActorBeingDestroyed()) continue;
		const int32 N = In.FindRef(*R) + SlotsPromised(W, this, *R);
		const bool bPlanned = !R->Plan.IsEmpty();
		if (N >= (bPlanned ? R->PlanCount : ARackActor::NumSlots) || (bPlanned && R->Plan != M->Design)) continue;
		const int32 Score = (bPlanned ? 200 : 0) + (R->bSwitch ? 40 : 0) + (R->Outlet ? 20 : 0) + (R->Net ? 20 : 0) + N;
		if (Score > BestScore) { BestScore = Score; Best = *R; }
	}
	ToRack = Best;
	return Best != nullptr;
}

bool AStaffActor::FindHallJob(ATycoonGameMode* GM)
{
	UWorld* W = GetWorld();
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController());
	// a kit someone started on
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
	{
		APCBuildActor* M = *It;
		if (!M->IsNode() || M->bFinished || (M->Kit.Num() == 0 && !M->bStaffBuild) || M->GetAttachParentActor() || M->IsActorBeingDestroyed()) continue;
		if ((PC && (M == PC->Held || M == PC->Ghost || M == PC->Build.PC.Get())) || Claimed(W, this, M)) continue;
		M->bStaffBuild = true;
		Job = M;
		Doing = EDoing::Going;
		WalkTo(M->GetActorLocation() + FVector(88.f, 0, 0));
		return true;
	}
	// deliveries for the shelves: the cables and switches in them are what everyone else is waiting for
	for (TActorIterator<ACardboardActor> It(W); It; ++It)
	{
		ACardboardActor* K = *It;
		if (K->Kind != ECardboard::Package || !K->Kit.IsEmpty() || K->IsActorBeingDestroyed() || K->GetAttachParentActor() || !K->GetActorEnableCollision()) continue;
		bool bTaken = false;
		for (TActorIterator<AStaffActor> S(W); S; ++S) bTaken |= *S != this && S->Box.Get() == K;
		if (bTaken) continue;
		Box = K;
		Doing = EDoing::ToBox;
		WalkNear(K, 70.f + K->Half.Y * 0.4f);
		return true;
	}
	if (FindJob(GM)) return true; // a finished server that isn't in a rack yet
	// half of them would rather build, the other half would rather cable
	return Index % 2 ? FindFitting(GM) || FindKit(GM) : FindKit(GM) || FindFitting(GM);
}

bool AStaffActor::FindKit(ATycoonGameMode* GM)
{
	UWorld* W = GetWorld();
	// a bench first: their own if it is free
	auto Usable = [&](int32 b)
	{
		if (!GM->BenchFree(b)) return false;
		for (TActorIterator<AStaffActor> S(W); S; ++S) if (*S != this && S->Bench == b) return false;
		return true;
	};
	int32 B = -1;
	if (Index < GM->Benches.Num() && Usable(Index)) B = Index;
	for (int32 i = 0; i < GM->Benches.Num() && B < 0; i++) if (Usable(i)) B = i;
	if (B < 0) return false;
	ACardboardActor* Best = nullptr;
	float BestY = BIG_NUMBER;
	for (TActorIterator<ACardboardActor> It(W); It; ++It)
	{
		ACardboardActor* K = *It;
		if (K->Kit.IsEmpty() || K->IsActorBeingDestroyed() || K->GetAttachParentActor() || !K->GetActorEnableCollision()) continue;
		bool bTaken = false;
		for (TActorIterator<AStaffActor> S(W); S; ++S) bTaken |= *S != this && S->Box.Get() == K;
		if (bTaken) continue;
		// the row nearest the hall, and the top of the pile; between those, whatever is closest
		const FVector P = K->GetActorLocation();
		const float Score = P.Y * 10.f - P.Z * 3.f + FVector::Dist2D(P, GetActorLocation()) * 0.02f;
		if (Score < BestY) { BestY = Score; Best = K; }
	}
	if (!Best) return false;
	Bench = B;
	Box = Best;
	Doing = EDoing::ToKit;
	WalkTo(Best->GetActorLocation() - FVector(0, 78.f, 0));
	return true;
}

// A rack without a switch, power, internet or with servers nobody has plugged in, and the parts on the shelves to do something about it.
bool AStaffActor::FindFitting(ATycoonGameMode* GM)
{
	UWorld* W = GetWorld();
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController());
	TArray<APartActor*> Loose;
	for (TActorIterator<APartActor> It(W); It; ++It)
	{
		APartActor* P = *It;
		const FPartDef* D = FCatalog::Find(P->PartId);
		if (!D || P->IsActorBeingDestroyed() || P->GetAttachParentActor() || !P->GetActorEnableCollision() || P->IsHidden()) continue;
		if (PC && (P == PC->Held || P == PC->Ghost || P == PC->Build.Anim.Get() || P == PC->Build.Src.Get())) continue;
		if (D->Cat == EPartCat::Rack ? D->Tag3 != TEXT("Switch") : D->Cat != EPartCat::Cable || (CableKind(*D) != EPort::RackPower && CableKind(*D) != EPort::Fiber)) continue;
		bool bTaken = false;
		for (TActorIterator<AStaffActor> S(W); S; ++S) bTaken |= *S != this && S->Parts.Contains(P);
		if (!bTaken) Loose.Add(P);
	}
	TMap<const ARackActor*, int32> In;
	TSet<const ARackActor*> Unpatched;
	for (TActorIterator<APCBuildActor> It(W); It; ++It)
		if (It->Rack && !It->IsActorBeingDestroyed()) { In.FindOrAdd(It->Rack)++; if (It->Patch != 3) Unpatched.Add(It->Rack); }
	auto Find = [&](TFunctionRef<bool(const FPartDef&)> Want) -> APartActor*
	{
		APartActor* Best = nullptr;
		float BestD = BIG_NUMBER;
		for (APartActor* P : Loose)
		{
			const FPartDef* D = FCatalog::Find(P->PartId);
			if (!Want(*D)) continue;
			// the best switch there is, otherwise what is closest
			const float Dd = FVector::Dist2D(P->GetActorLocation(), GetActorLocation()) - (D->Cat == EPartCat::Rack ? D->Price * 10.f : 0.f);
			if (Dd < BestD) { BestD = Dd; Best = P; }
		}
		return Best;
	};
	ARackActor* Best = nullptr;
	float BestScore = -1.f;
	TArray<TWeakObjectPtr<APartActor>> BestParts;
	for (TActorIterator<ARackActor> It(W); It; ++It)
	{
		ARackActor* R = *It;
		if (!R->Space || R->IsActorBeingDestroyed()) continue;
		const bool bPatch = Unpatched.Contains(R);
		if (R->bSwitch && R->Outlet && R->Net && !bPatch) continue;
		bool bTaken = PC && PC->Build.Rack.Get() == R;
		for (TActorIterator<AStaffActor> S(W); S; ++S) bTaken |= *S != this && S->FitRack.Get() == R;
		if (bTaken) continue;
		TArray<TWeakObjectPtr<APartActor>> Take;
		if (!R->bSwitch) if (APartActor* P = Find([](const FPartDef& D) { return D.Tag3 == TEXT("Switch"); })) Take.Add(P);
		if (!R->Outlet) if (APartActor* P = Find([](const FPartDef& D) { return D.Cat == EPartCat::Cable && CableKind(D) == EPort::RackPower; })) Take.Add(P);
		if (!R->Net) if (APartActor* P = Find([](const FPartDef& D) { return D.Cat == EPartCat::Cable && CableKind(D) == EPort::Fiber; })) Take.Add(P);
		if (Take.Num() == 0 && !bPatch) continue;
		// racks with servers in them first
		const float Score = In.FindRef(R) * 100.f + Take.Num() * 10.f + (bPatch ? 5.f : 0.f);
		if (Score > BestScore) { BestScore = Score; Best = R; BestParts = Take; }
	}
	if (!Best) return false;
	FitRack = Best;
	Parts = BestParts;
	InHand = 0;
	if (Parts.Num() > 0) { Doing = EDoing::ToPart; WalkNear(Parts[0].Get(), 62.f); }
	else { Doing = EDoing::ToFit; WalkTo(Best->GetActorTransform().TransformPosition(FVector(0, 100, 0))); }
	return true;
}

void AStaffActor::FitOut(ATycoonGameMode* GM)
{
	ARackActor* R = FitRack.Get();
	for (const TWeakObjectPtr<APartActor>& W : Parts)
	{
		APartActor* P = W.Get();
		const FPartDef* D = P ? FCatalog::Find(P->PartId) : nullptr;
		if (!D || P->GetAttachParentActor() != this) continue;
		bool bUsed = false;
		if (D->Cat == EPartCat::Rack && D->Tag3 == TEXT("Switch") && !R->bSwitch)
		{
			R->bSwitch = true;
			R->SwitchId = P->PartId;
			bUsed = true;
		}
		else if (D->Cat == EPartCat::Cable)
		{
			const EPort K = CableKind(*D);
			if (K == EPort::RackPower ? !R->Outlet : !R->Net)
				if (ACableActor* C = TyCable::Auto(GM, R, K, K == EPort::RackPower ? R->Space : nullptr))
				{
					// the one from the shelf, so it is the one you get back if you pull it out
					C->PartId = P->PartId;
					C->MaxLen = FMath::Max(C->MaxLen, D->Extra * 100.f);
					bUsed = true;
				}
		}
		if (bUsed) P->Destroy(); // what isn't used goes back on the shelf in Drop
	}
	for (APCBuildActor* M : R->Nodes())
	{
		if (M->Patch == 3) continue;
		M->Patch = 3;
		if (!M->bOn) M->bWaitPower = true;
	}
	GM->SyncCables();
	R->Rebuild();
	TySfx::Play(GetWorld(), TEXT("install"), 0.5f, 0.1f);
}

void AStaffActor::TickHall(ATycoonGameMode* GM, float DT, bool bThere)
{
	Act += DT;
	switch (Doing)
	{
	case EDoing::ToKit: case EDoing::LiftKit: case EDoing::CarryKit: case EDoing::PutKit:
	{
		ACardboardActor* K = Box.Get();
		const bool bMine = K && K->GetAttachParentActor() == this;
		if (Doing == EDoing::PutKit && bHandled)
		{
			if (Act >= kLift)
			{
				// the server is on the bench: start on it
				APCBuildActor* M = Job.Get();
				Box.Reset();
				if (!M) { Drop(); break; }
				Doing = EDoing::Assembling;
				Act = 0.f;
			}
			break;
		}
		// somebody else got to the box first
		if (!K || K->IsActorBeingDestroyed() || (!bMine && (K->GetAttachParentActor() || Doing == EDoing::CarryKit || Doing == EDoing::PutKit || (Doing == EDoing::LiftKit && bHandled)))) { Drop(); break; }
		if (Doing == EDoing::ToKit)
		{
			if (bThere) { Doing = EDoing::LiftKit; Act = 0.f; bHandled = false; }
		}
		else if (Doing == EDoing::LiftKit)
		{
			if (!bHandled) FaceTowards(K->GetActorLocation(), DT);
			if (!bHandled && Act >= kHandOver)
			{
				bHandled = true;
				TySfx::Play(GetWorld(), TEXT("pickup"), 0.35f, 0.1f);
				K->SetActorEnableCollision(false);
				K->SetActorLocationAndRotation(GetActorTransform().TransformPosition(FVector(62, 0, 78)), FRotator(0, GetActorRotation().Yaw + 90.f, 0));
				K->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
			}
			if (Act >= kLift) { Doing = EDoing::CarryKit; WalkTo(GM->BenchAt(Bench) + FVector(92.f, 0, 0)); }
		}
		else if (Doing == EDoing::CarryKit)
		{
			if (bThere) { Doing = EDoing::PutKit; Act = 0.f; bHandled = false; }
		}
		else
		{
			const FVector At = GM->BenchAt(Bench);
			FaceTowards(At, DT);
			if (Act < kHandOver) break;
			if (!GM->BenchFree(Bench)) { Drop(); Wait = 1.f; break; } // you put something on it in the meantime
			const TArray<FName> In = K->Contents;
			if (In.Num() == 0 || !FCatalog::Find(In[0])) { K->Destroy(); Drop(); break; }
			bHandled = true;
			const FString Design = K->Kit;
			K->Destroy();
			APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), In[0], At + FVector(0, 0, 0.6f), FRotator(0, -90.f, 0));
			M->Design = Design;
			M->bStaffBuild = true;
			for (int32 i = 1; i < In.Num(); i++) M->Kit.Add(In[i]);
			Job = M;
			TySfx::Play(GetWorld(), TEXT("unbox"), 0.4f, 0.1f);
		}
		break;
	}
	case EDoing::ToBox: case EDoing::OpenBox:
	{
		ACardboardActor* K = Box.Get();
		if (!K || K->IsActorBeingDestroyed() || K->GetAttachParentActor()) { Drop(); break; }
		if (Doing == EDoing::ToBox) { if (bThere) { Doing = EDoing::OpenBox; Act = 0.f; } break; }
		FaceTowards(K->GetActorLocation(), DT);
		if (Act < 1.6f) break;
		TyLayout::Unpack(GM, K, true);
		Drop();
		Wait = 0.4f;
		break;
	}
	default:
	{
		ARackActor* R = FitRack.Get();
		if (!R || R->IsActorBeingDestroyed()) { Drop(); break; }
		if (Doing == EDoing::ToPart || Doing == EDoing::GrabPart)
		{
			APartActor* P = Parts.IsValidIndex(InHand) ? Parts[InHand].Get() : nullptr;
			if (!P || P->GetAttachParentActor())
			{
				// you took it; get on with the rest
				if (Parts.IsValidIndex(InHand)) Parts.RemoveAt(InHand);
				P = nullptr;
			}
			else if (Doing == EDoing::ToPart)
			{
				if (bThere) { Doing = EDoing::GrabPart; Act = 0.f; }
				break;
			}
			else
			{
				FaceTowards(P->GetActorLocation(), DT);
				if (Act < 0.4f) break;
				TySfx::Play(GetWorld(), TEXT("pickup"), 0.25f, 0.1f);
				if (P->bBoxed) P->Unbox();
				P->SetActorEnableCollision(false);
				P->SetActorLocationAndRotation(GetActorTransform().TransformPosition(FVector(48, 0, 92.f + InHand * 7.f)), FRotator(0, GetActorRotation().Yaw + 90.f, 0));
				P->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
				InHand++;
			}
			if (Parts.IsValidIndex(InHand) && Parts[InHand].IsValid()) { Doing = EDoing::ToPart; WalkNear(Parts[InHand].Get(), 62.f); }
			else if (InHand == 0) Drop();
			else { Doing = EDoing::ToFit; WalkTo(R->GetActorTransform().TransformPosition(FVector(0, 100, 0))); }
			break;
		}
		if (Doing == EDoing::ToFit) { if (bThere) { Doing = EDoing::Fit; Act = 0.f; } break; }
		FaceTowards(R->GetActorLocation(), DT);
		if (Act < 0.9f + InHand * 0.6f) break;
		FitOut(GM);
		Drop();
		Wait = 0.2f;
		break;
	}
	}
}

void AStaffActor::Tick(float DT)
{
	TyProf::FScope Prof(TEXT("Staff"));
	Super::Tick(DT);
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!GM || GM->Stage != Stage) return;
	// the player took the machine, or it is gone
	if (Doing != EDoing::Idle && Doing != EDoing::Working && Doing < EDoing::ToKit && !(Doing == EDoing::Placing && bHandled))
	{
		APCBuildActor* M = Job.Get();
		const bool bShouldHold = Doing == EDoing::Carrying || Doing == EDoing::Placing || (Doing == EDoing::Lifting && bHandled);
		const AActor* Parent = M ? M->GetAttachParentActor() : nullptr;
		if (!M || M->IsActorBeingDestroyed() || Parent != (bShouldHold ? this : nullptr)) { Job.Reset(); Drop(); }
	}
	const bool bThere = Walk(DT);
	if (Doing >= EDoing::ToKit) TickHall(GM, DT, bThere);
	else switch (Doing)
	{
	case EDoing::Going:
		if (bThere) { Doing = EDoing::Assembling; Act = 0.f; }
		break;
	case EDoing::Assembling:
	{
		APCBuildActor* M = Job.Get();
		if (!M || M->bFinished) { Drop(); break; }
		FaceTowards(M->GetActorLocation(), DT);
		Act += DT;
		const bool bKit = M->Kit.Num() > 0;
		if (Act < (bKit || Stage == 2 ? 0.3f : 1.3f)) break;
		Act = 0.f;
		if (bKit)
		{
			// everything in the box goes in, one part at a time
			const FName Id = M->Kit[0];
			M->Kit.RemoveAt(0);
			const FString No = M->TryInstall(Id);
			if (!No.IsEmpty()) APartActor::Spawn(GetWorld(), Id, GetActorLocation() + FVector(0, 0, 0.5f)); // can't happen with a design that was checked
			TySfx::Play(GetWorld(), TEXT("install"), 0.22f, 0.15f);
			break;
		}
		if (GM->AutoAssemble(M, 1) > 0) { TySfx::Play(GetWorld(), TEXT("install"), 0.35f, 0.1f); break; }
		const FString Err = M->TryBoot();
		if (Err.IsEmpty())
		{
			GM->EnsureName(M);
			M->bStaffBuild = false;
			M->bStaffJob = true;
			M->Rebuild();
			GM->bBooted = true;
			GM->LearnDesign(M->State);
			GM->AutoWorkload(M);
			Stuck.Empty();
			if (Stage != 2)
			{
				TySfx::Play(GetWorld(), TEXT("boot"), 0.6f);
				GM->Notify(FString::Printf(TEXT("An engineer finished building %s."), *M->MachineName));
			}
			Drop();
			Wait = 0.5f;
			// straight into a rack with it
			if (Stage == 2 && M->IsNode() && ChooseRack(GM, M)) { Job = M; Doing = EDoing::Lifting; Act = 0.f; bHandled = false; Path.Reset(); break; }
		}
		else
		{
			if (Stuck != Err) GM->Notify(TEXT("Your engineer is waiting for parts. ") + Err);
			Stuck = Err;
			Drop();
			Wait = 4.f;
		}
		break;
	}
	case EDoing::Fetching:
		if (bThere) { Doing = EDoing::Lifting; Act = 0.f; bHandled = false; }
		break;
	case EDoing::Lifting:
		if (Job.IsValid() && !bHandled) FaceTowards(Job->GetActorLocation(), DT);
		Act += DT;
		if (!bHandled && Act >= kHandOver) { bHandled = true; PickUp(); Doing = EDoing::Lifting; Path.Reset(); }
		if (Act >= kLift)
		{
			Doing = EDoing::Carrying;
			if (ARackActor* R = ToRack.Get()) WalkTo(R->GetActorTransform().TransformPosition(FVector(0, 105, 0)));
			else if (ATycoonProp* O = ToOutlet.Get()) WalkTo(O->GetActorLocation() + O->Facing * 135.f);
		}
		break;
	case EDoing::Carrying:
		if (bThere) { Doing = EDoing::Placing; Act = 0.f; bHandled = false; }
		break;
	case EDoing::Placing:
		if (ARackActor* R = ToRack.Get()) FaceTowards(R->GetActorLocation(), DT);
		else if (ATycoonProp* O = ToOutlet.Get()) FaceTowards(O->GetActorLocation(), DT);
		Act += DT;
		if (!bHandled && Act >= kHandOver)
		{
			Deliver(GM);
			if (!bHandled) break; // nowhere to put it after all
		}
		if (bHandled && Act >= kLift)
		{
			Job.Reset(); ToRack.Reset(); ToOutlet.Reset();
			Doing = EDoing::Working;
			Act = 0.f;
		}
		break;
	case EDoing::Working:
		Act += DT;
		if (Act >= (Stage == 2 ? 0.8f : kWork)) { Doing = EDoing::Idle; Wait = 1.f; }
		break;
	default:
		if (bThere)
		{
			Wait -= DT;
			if (Wait <= 0.f) Think(GM);
		}
		break;
	}

	switch (Doing)
	{
	case EDoing::Lifting: case EDoing::Placing: Play(AnimPickUp, false); break;
	case EDoing::Working: Play(AnimFix, true); break;
	case EDoing::Assembling: Play(AnimWork, true); break; // standing at the bench
	case EDoing::LiftKit: case EDoing::PutKit: case EDoing::GrabPart: Play(AnimPickUp, false); break;
	case EDoing::Fit: case EDoing::OpenBox: Play(AnimFix, true); break;
	case EDoing::Carrying: case EDoing::CarryKit: Play(AnimCarry, true, Speed / 140.f); break;
	case EDoing::ToFit: Play(InHand > 0 ? AnimCarry : AnimWalk, true, Speed / 140.f); break;
	default: Play(bThere ? AnimIdle : AnimWalk, true, bThere ? 1.f : Speed / 140.f); break;
	}
}

// ---------------------------------------------------------------- one actor per engineer on the payroll

void ATycoonGameMode::SyncStaff()
{
	TArray<AStaffActor*> Have;
	for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It)
		if (!It->IsActorBeingDestroyed()) Have.Add(*It);
	for (int32 i = Have.Num() - 1; i >= 0; i--)
		if (Have[i]->Stage != Stage || i >= Techs) { Have[i]->Drop(); Have[i]->Destroy(); Have.RemoveAt(i); }
	while (Have.Num() < Techs) Have.Add(AStaffActor::Spawn(GetWorld(), Stage, Have.Num()));
}
