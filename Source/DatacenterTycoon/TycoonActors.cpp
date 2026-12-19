#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonSound.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Math/RotationMatrix.h"
#include "EngineUtils.h"

// Height of the top face of the i-th card in a tower case: each card sits in its own slot, below the one before.
static float TowerGpuZ(const TArray<FName>& Gpus, int32 Index, const FPartDef& D)
{
	float Z = 19.7f;
	for (int32 i = 0; i < Index && i < Gpus.Num(); i++)
		if (const FPartDef* G = FCatalog::Find(Gpus[i])) Z -= FMath::Max(GpuThick(*G) + 0.3f, 4.6f);
	return FMath::Max(Z, 9.4f + GpuThick(D));
}

static float DisplayScale(const FPartDef& D)
{
	switch (D.Cat)
	{
	case EPartCat::CPU: return 2.2f;
	case EPartCat::RAM: return 1.4f;
	case EPartCat::Storage: return D.Tag1 == TEXT("NVMe") ? 1.8f : 1.1f;
	case EPartCat::Motherboard: return 0.9f;
	default: return 1.f;
	}
}

static FVector LooseHalfExtent(const FPartDef& D, float S)
{
	return PartHalfExtent(D) * S;
}

// ---------------------------------------------------------------- APartActor

APartActor::APartActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Pivot);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void APartActor::Init(FName InId, bool bInBoxed)
{
	PartId = InId;
	bBoxed = bInBoxed;
	const FPartDef* D = FCatalog::Find(InId);
	if (!D) return;
	Vis.Init(this, Pivot, true);
	if (bBoxed)
	{
		const FVector H = BoxHalfExtent(*D);
		Box->SetBoxExtent(H);
		Box->SetRelativeLocation(FVector(0, 0, H.Z));
		BuildBoxVisual(Vis, *D);
		return;
	}
	const float S = DisplayScale(*D);
	const FVector H = LooseHalfExtent(*D, S);
	Box->SetBoxExtent(H);
	Box->SetRelativeLocation(FVector(0, 0, H.Z));
	const float Zoff = D->Cat == EPartCat::RAM ? 0.4f * S : 0.f;
	BuildPartVisual(Vis, *D, FTransform(FRotator::ZeroRotator, FVector(0, 0, Zoff), FVector(S)), true);
}

void APartActor::Unbox()
{
	TySfx::Play(GetWorld(), TEXT("unbox"));
	if (!bBoxed) return;
	// the part comes out, the box stays behind
	if (const FPartDef* D = FCatalog::Find(PartId))
		ACardboardActor::Spawn(GetWorld(), ECardboard::Empty, GetActorLocation(), GetActorRotation(), BoxHalfExtent(*D));
	Vis.Clear();
	Init(PartId, false);
}

APartActor* APartActor::Spawn(UWorld* W, FName Id, const FVector& Loc, const FRotator& Rot, bool bInBoxed)
{
	APartActor* A = W->SpawnActorDeferred<APartActor>(APartActor::StaticClass(), FTransform(Rot, Loc));
	A->FinishSpawning(FTransform(Rot, Loc));
	A->Init(Id, bInBoxed);
	return A;
}

// ---------------------------------------------------------------- APCBuildActor

APCBuildActor::APCBuildActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Pivot);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

APCBuildActor* APCBuildActor::Spawn(UWorld* W, FName CaseId, const FVector& Loc, const FRotator& Rot)
{
	APCBuildActor* A = W->SpawnActorDeferred<APCBuildActor>(APCBuildActor::StaticClass(), FTransform(Rot, Loc));
	A->FinishSpawning(FTransform(Rot, Loc));
	A->State.Case = CaseId;
	A->Vis.Init(A, A->Pivot, true);
	if (const FPartDef* D = FCatalog::Find(CaseId))
	{
		const FVector H = LooseHalfExtent(*D, 1.f);
		A->Box->SetBoxExtent(H);
		A->Box->SetRelativeLocation(FVector(0, 0, H.Z));
	}
	A->Rebuild();
	return A;
}

bool APCBuildActor::IsOpenFrame() const
{
	const FPartDef* C = FCatalog::Find(State.Case);
	return C && C->Tag3 == TEXT("Open");
}

bool APCBuildActor::IsNode() const
{
	const FPartDef* C = FCatalog::Find(State.Case);
	return C && C->Tag3 == TEXT("Node");
}

// Memory goes in the order a manual tells you: slot 2, then 4, then 1, then 3.
int32 APCBuildActor::RamSlot(int32 Slots, int32 Index)
{
	static const int32 Four[] = {1, 3, 0, 2}, Eight[] = {1, 5, 3, 7, 0, 4, 2, 6};
	if (Slots == 4 && Index >= 0 && Index < 4) return Four[Index];
	if (Slots == 8 && Index >= 0 && Index < 8) return Eight[Index];
	return Index;
}

// A card on a mining frame: standing on the two rails above the board, centred between its clips, fans facing along the frame.
static FTransform RigGpu(const FPartDef& G, float L, int32 Index)
{
	const float Fit = FMath::Min(1.f, 5.3f / FMath::Max(1.f, GpuThick(G)));
	const FRotator R = FRotationMatrix::MakeFromXZ(FVector(0, 1, 0), FVector(1, 0, 0)).Rotator();
	return FTransform(R, FVector(-L * 0.5f + 30.75f + Index * 6.f - GpuThick(G) * Fit * 0.5f, 0, 25.4f), FVector(1, 1, Fit));
}

bool APCBuildActor::IsLive() const
{
	const bool bPower = Rack ? Rack->bSwitch && (Patch & 1) && Rack->Outlet != nullptr : Outlet != nullptr;
	return bFinished && bOn && bPower && !(Outlet && Outlet->bTripped);
}

int32 APCBuildActor::LookNow() const
{
	const bool bPower = Rack ? Rack->bSwitch && (Patch & 1) && Rack->Outlet != nullptr : Outlet != nullptr;
	return (bRunning ? 1 : 0) | (bPower ? 2 : 0) | (bOn ? 4 : 0);
}

FVector APCBuildActor::PowerButton() const
{
	FVector P(23.3f, 6.5f, 44.f);
	if (IsNode()) P = FVector(19.95f, 36.2f, 15.3f);
	else if (IsOpenFrame())
	{
		const FPartDef* C = FCatalog::Find(State.Case);
		P = FVector((50.f + (C ? C->Extra : 8) * 6.f) * 0.5f - 7.f, 17.4f, 10.f);
	}
	return GetActorTransform().TransformPosition(P);
}

// Where things sit inside a server chassis (X width, Y depth with the front at +Y).
static FTransform NodeSlot(const FPartDef& D, int32 Index, int32 RamIndex)
{
	const FTransform BF(FRotator::ZeroRotator, FVector(0, -20.f, 1.2f));
	const float Top = -6.1f;
	switch (D.Cat)
	{
	case EPartCat::Motherboard: return BF;
	case EPartCat::CPU:
	case EPartCat::Cooler: return FTransform(FVector(0, Top, 0.85f)) * BF;
	case EPartCat::RAM:
		return FTransform(FRotationMatrix::MakeFromXY(FVector(0, 1, 0), FVector(0, 0, 1)).Rotator(),
			APCBuildActor::RamSlot(8, RamIndex) < 4 ? FVector(-5.2f - APCBuildActor::RamSlot(8, RamIndex) * 1.25f, Top + 0.4f, 2.45f)
				: FVector(6.588f + (APCBuildActor::RamSlot(8, RamIndex) - 4) * 1.3f, Top, 2.45f)) * BF;
	case EPartCat::Storage: // on its edge in its own bay, plug towards the inside
		return FTransform(FRotationMatrix::MakeFromXY(FVector(0, -1, 0), FVector(0, 0, 1)).Rotator(), FVector(-18.f + Index * 4.55f, 29.7f, 12.3f), FVector(0.84f));
	case EPartCat::GPU: return FTransform(FRotationMatrix::MakeFromXZ(FVector(0, 1, 0), FVector(1, 0, 0)).Rotator(), FVector(-20.8f + Index * 5.2f, 11.8f, 6.8f));
	case EPartCat::PSU: return FTransform(FRotator(0, 90, 0), FVector(Index % 2 ? 17.f : -17.f, -26.f, 1.f + (Index / 2) * 5.6f), FVector(0.58f));
	default: return FTransform::Identity;
	}
}

// Where the next SSD or hard drive of a PC goes. BF is where the motherboard is, L how long an open frame is.
// The numbers are the ones in Art/blender/part_misc.py: the M.2 slots of the boards and the two sleds of the case.
static FTransform DriveSlot(const FPartDef& D, int32 Index, const FString& BoardTag, const FTransform& BF, bool bOpen, float L)
{
	if (D.Tag1 != TEXT("HDD"))
	{
		if (BoardTag == TEXT("Mining")) return FTransform(FRotator(0, 90, 0), FVector(-12.2f, 2.f, 0.93f)) * BF;
		return FTransform(FRotator::ZeroRotator, FVector(-3.9f, BoardTag == TEXT("ATX") ? 1.7f + Index * 8.f : 2.9f, 0.93f)) * BF;
	}
	// on a frame they lie on the floor plate under the cards, side by side
	if (bOpen) return FTransform(FRotator::ZeroRotator, FVector(L * 0.5f - 27.f, Index ? -6.5f : 6.5f, 5.5f));
	return FTransform(FRotator(0, -90, 0), FVector(12.6f, 0.f, 1.5f + Index * 4.3f));
}

// A soft cable through a few control points (Catmull-Rom), in the batch's local space.
static void InnerCable(FPrimBatch& B, const TArray<FVector>& P, float Thick, FLinearColor Col)
{
	auto At = [&P](int32 i) { return P[FMath::Clamp(i, 0, P.Num() - 1)]; };
	FVector Prev = P[0];
	for (int32 s = 0; s + 1 < P.Num(); s++)
		for (int32 k = 1; k <= 6; k++)
		{
			const float u = k / 6.f, u2 = u * u, u3 = u2 * u;
			const FVector A = At(s - 1), Bq = At(s), C = At(s + 1), D = At(s + 2);
			const FVector Q = 0.5f * (2.f * Bq + (C - A) * u + (2.f * A - 5.f * Bq + 4.f * C - D) * u2 + (3.f * Bq - A - 3.f * C + D) * u3);
			const FVector Dir = Q - Prev;
			if (Dir.Size() > 0.05f)
				B.Add(EShape::Cylinder, (Q + Prev) * 0.5f, FVector(Thick, Thick, Dir.Size() + Thick * 0.5f), FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator(), Col, 0.f, 0.7f, 0.f, false);
			Prev = Q;
		}
}

// A small metal push button with a status ring round it. Out is the way it faces, in the machine's own space.
// The ring is dark without power, white when it can be switched on, amber while on with no internet, green while working.
static void DrawPowerButton(FPrimBatch& B, const APCBuildActor* M, const FVector& Out)
{
	const FVector At = M->GetActorTransform().InverseTransformPosition(M->PowerButton());
	const FRotator Rot = FRotationMatrix::MakeFromZ(Out).Rotator();
	const int32 Look = M->LookNow();
	FLinearColor Ring(0.09f, 0.095f, 0.1f);
	float Glow = 0.f;
	if (M->bRunning) { Ring = FLinearColor(0.1f, 1.f, 0.3f); Glow = 3.f; }
	else if (M->IsLive()) { Ring = FLinearColor(1.f, 0.5f, 0.04f); Glow = 3.f; }
	else if (Look & 2) { Ring = FLinearColor(0.75f, 0.85f, 1.f); Glow = 1.6f; }
	B.Add(EShape::Cylinder, At + Out * 0.1f, FVector(2.7f, 2.7f, 0.5f), Rot, FLinearColor(0.012f, 0.012f, 0.014f), 0.3f, 0.45f);
	B.Add(EShape::Cylinder, At + Out * 0.25f, FVector(2.2f, 2.2f, 0.4f), Rot, Ring, 0.f, 0.35f, Glow);
	B.Add(EShape::Cylinder, At + Out * 0.42f, FVector(1.72f, 1.72f, 0.5f), Rot, FLinearColor(0.3f, 0.31f, 0.33f), 0.95f, 0.28f);
}

void APCBuildActor::Rebuild()
{
	Vis.Clear();
	if (InnerLight) { InnerLight->DestroyComponent(); InnerLight = nullptr; }
	const FPartDef* CaseD = FCatalog::Find(State.Case);
	if (!CaseD) return;
	Vis.bShadow = !Rack;
	if (CaseD->Tag3 == TEXT("Node"))
	{
		BuildPartVisual(Vis, *CaseD, FTransform::Identity, bFinished);
		// a closed server hides its insides
		if (!bFinished)
		{
			auto Put = [this](FName Id, int32 Index, int32 RamIndex)
			{
				if (const FPartDef* D = FCatalog::Find(Id)) BuildPartVisual(Vis, *D, NodeSlot(*D, Index, RamIndex), false);
			};
			Put(State.Board, 0, 0);
			Put(State.Cpu, 0, 0);
			Put(State.Cooler, 0, 0);
			for (int32 i = 0; i < State.Rams.Num(); i++) Put(State.Rams[i], i, i);
			for (int32 i = 0; i < State.Storages.Num(); i++) Put(State.Storages[i], i, 0);
			for (int32 i = 0; i < State.Gpus.Num(); i++) Put(State.Gpus[i], i, 0);
			for (int32 i = 0; i < State.Psus.Num(); i++) Put(State.Psus[i], i, 0);
		}
		else
		{
			DrawPowerButton(Vis, this, FVector(0, 1, 0));
			// the lights on the front, like on a real one: green is fine, amber wants something, dark is off
			if (IsLive() || bRunning)
			{
				const FLinearColor Good(0.1f, 1.f, 0.3f), Wait(1.f, 0.45f, 0.03f), Col = bRunning ? Good : Wait;
				for (int32 k = 0; k < 2; k++) Vis.Box(FVector(19.95f, 35.5f, 11.8f - k * 1.7f), FVector(0.9f, 0.3f, 0.9f), Col, 0.f, 0.3f, 8.f);
				for (int32 k = 0; k < 8; k++) Vis.Box(FVector(-19.9f + k * 4.55f, 35.68f, 10.f), FVector(0.5f, 0.14f, 0.5f), Col * 0.6f, 0.f, 0.3f, bRunning ? 2.f : 1.f);
				// a strip along the top edge, so you can see across the hall which ones are on
				Vis.Box(FVector(0, 35.5f, 17.15f), FVector(36.f, 0.4f, 0.5f), Col, 0.f, 0.3f, bRunning ? 6.f : 3.f);
			}
		}
		bShownRunning = bRunning;
		ShownLook = LookNow();
		return;
	}
	const bool bOpen = CaseD->Tag3 == TEXT("Open");
	const float L = 50.f + CaseD->Extra * 6.f;
	BuildPartVisual(Vis, *CaseD, FTransform::Identity, bFinished);

	const FPartDef* Board = FCatalog::Find(State.Board);
	const FPartDef* Cpu = FCatalog::Find(State.Cpu);
	const FPartDef* Cool = FCatalog::Find(State.Cooler);

	FTransform BF;
	if (bOpen) BF = FTransform(FRotator::ZeroRotator, FVector(-L * 0.5f + 28.f, 0, 5.5f));
	else BF = FTransform(FRotationMatrix::MakeFromXZ(FVector(1, 0, 0), FVector(0, 1, 0)).Rotator(), FVector(-9.5f, -9.f, 26.f));
	auto OnBoard = [&](FVector Local, FRotator R = FRotator::ZeroRotator) { return FTransform(R, Local) * BF; };

	if (Board)
	{
		const float H = Board->Tag3 == TEXT("ATX") ? 30.5f : 24.4f;
		const float W = 24.4f;
		const float Top = -H * 0.2f;
		const bool bMining = Board->Tag3 == TEXT("Mining");
		const FVector CpuAt = bMining ? FVector(-20.6f, -3.7f, 0.85f) : FVector(0, Top, 0.85f);
		const float RamX = bMining ? -15.6f : W * 0.27f;
		const float RamY = bMining ? -1.2f : Top;
		BuildPartVisual(Vis, *Board, BF);
		if (Cpu) BuildPartVisual(Vis, *Cpu, OnBoard(CpuAt));
		if (Cool)
		{
			BuildPartVisual(Vis, *Cool, OnBoard(CpuAt), false);
			if (Cool->Name.Contains(TEXT("AIO")) && !bOpen)
			{
				FTransform Rad(FRotator::ZeroRotator, FVector(-2.f, 0.f, 42.f));
				BuildRadiatorVisual(Vis, *Cool, Rad);
				// the two tubes, from the fittings on the pump up to the radiator
				for (int32 s = -1; s <= 1; s += 2)
				{
					const FTransform A0 = OnBoard(CpuAt + FVector(-6.4f, s * 1.5f, 2.8f));
					const FVector P0 = A0.GetLocation();
					InnerCable(Vis, {P0, P0 + FVector(-2.6f, 2.6f, 0.f), FVector(-13.6f - s * 0.8f, 2.6f, 36.f), FVector(-9.5f - s * 1.6f, 1.6f, 39.6f), FVector(-6.5f - s * 1.9f, 0.6f, 42.6f)}, 1.25f, FLinearColor(0.02f, 0.02f, 0.024f));
				}
			}
		}
		const FRotator Stand = FRotationMatrix::MakeFromXY(FVector(0, 1, 0), FVector(0, 0, 1)).Rotator();
		for (int32 i = 0; i < State.Rams.Num(); i++)
			if (const FPartDef* R = FCatalog::Find(State.Rams[i]))
				BuildPartVisual(Vis, *R, OnBoard(FVector(RamX + RamSlot(bMining ? 2 : Board->Extra, i) * (bMining ? 1.5f : 1.3f), RamY, 0.9f + 1.55f), Stand));
		int32 Placed[2] = {0, 0};
		for (FName Id : State.Storages)
		{
			const FPartDef* S = FCatalog::Find(Id);
			if (!S) continue;
			const int32 bHdd = S->Tag1 == TEXT("HDD") ? 1 : 0;
			const FTransform At = DriveSlot(*S, Placed[bHdd]++, Board->Tag3, BF, bOpen, L);
			BuildPartVisual(Vis, *S, At);
			if (!bHdd) continue;
			// its data and power plugs, with the leads going off behind the tray (or under the board of a frame)
			for (int32 k = 0; k < 2; k++)
			{
				const float Side = k ? -1.1f : 2.5f, Wide = k ? 3.3f : 1.7f;
				const FVector P = At.TransformPosition(FVector(7.95f, Side, 1.f)), Out = At.TransformVector(FVector(1, 0, 0));
				Vis.Box(P, At.TransformVector(FVector(1.1f, Wide, 0.9f)).GetAbs(), FLinearColor(0.02f, 0.02f, 0.024f), 0.f, 0.5f);
				InnerCable(Vis, {P + Out * 0.4f, P + Out * 1.1f, P + Out * 1.5f + FVector(0, 0, -0.5f)}, 0.55f, FLinearColor(0.012f, 0.012f, 0.015f));
			}
		}
	}
	for (int32 i = 0; i < State.Gpus.Num(); i++)
	{
		const FPartDef* G = FCatalog::Find(State.Gpus[i]);
		if (!G) continue;
		if (bOpen)
		{
			BuildPartVisual(Vis, *G, RigGpu(*G, L, i));
		}
		else
		{
			BuildPartVisual(Vis, *G, FTransform(FRotator::ZeroRotator, FVector(-21.5f + GpuLength(*G) * 0.5f, -2.95f, TowerGpuZ(State.Gpus, i, *G)), FVector(1, 1, -1)));
		}
	}
	for (int32 i = 0; i < State.Psus.Num(); i++)
	{
		const FPartDef* P = FCatalog::Find(State.Psus[i]);
		if (!P) continue;
		if (bOpen)
		{
			const float Y = i % 2 ? 9.f : -9.f;
			const float Z = i >= 2 ? 5.5f + 8.6f : 5.5f;
			BuildPartVisual(Vis, *P, FTransform(FRotator::ZeroRotator, FVector(L * 0.5f - 9.f, Y, Z)));
		}
		else BuildPartVisual(Vis, *P, FTransform(FRotator::ZeroRotator, FVector(-13.5f, 0.f, 0.8f)));
	}
	if (!bOpen && Board && State.Psus.Num() > 0)
	{
		// sleeved cables: rows of wires with a plug on the end and a comb holding them straight. Every plug sits on a
		// socket of the models and goes out through one of the case's rubber cable holes, so the numbers here are the ones
		// in Art/blender/part_misc.py and part_gpu.py.
		const FLinearColor Loom(0.012f, 0.012f, 0.015f), Plug(0.04f, 0.04f, 0.046f);
		// Path[0] is the face of the socket and Off the way out of it; Wide is the long side of the plug, Tall the short one
		auto Run = [this, Loom, Plug](const TArray<FVector>& Path, FVector Off, FVector Wide, FVector Tall, int32 Wires, int32 Rows)
		{
			const float Deep = 1.5f, Gap = (Wide.Size() - 0.5f) / Wires, RowGap = Tall.Size() * 0.42f;
			for (int32 r = 0; r < Rows; r++)
				for (int32 k = 0; k < Wires; k++)
				{
					const FVector Side = Wide.GetSafeNormal() * ((k - (Wires - 1) * 0.5f) * Gap) + Tall.GetSafeNormal() * ((r - (Rows - 1) * 0.5f) * RowGap);
					TArray<FVector> Q;
					Q.Add(Path[0] + Off * (Deep - 0.2f) + Side);
					for (int32 i = 1; i < Path.Num(); i++) Q.Add(Path[i] + Side * (i == 1 ? 1.f : 0.9f));
					InnerCable(Vis, Q, FMath::Min(Gap * 0.9f, 0.5f), Loom);
				}
			Vis.Box(Path[0] + Off * (Deep * 0.5f - 0.15f), (Wide + Tall + Off * Deep).GetAbs(), Plug, 0.f, 0.5f);
			// the clip that holds it
			Vis.Box(Path[0] + Off * (Deep * 0.45f) + Tall * 0.53f, (Wide.GetSafeNormal() * 1.f + Tall.GetSafeNormal() * 0.25f + Off * 1.1f).GetAbs(), Plug * 1.6f, 0.f, 0.5f);
		};
		const float BoardH = Board->Tag3 == TEXT("ATX") ? 30.5f : 24.4f;
		auto On = [&BF](float X, float Y, float Z) { return BF.TransformPosition(FVector(X, Y, Z)); };
		const FVector Out(0, 1, 0), AX(1, 0, 0), AZ(0, 0, 1); // the board stands against the far side: out of it is +Y
		// 24-pin, on the front edge of the board
		{
			const FVector P = On(11.3f, 1.f, 2.55f);
			Run({P, P + Out * 2.3f + AX * 0.2f, FVector(4.1f, -3.7f, 25.f), FVector(5.5f, -5.9f, 25.f), FVector(5.6f, -9.8f, 25.f)}, Out, AZ * 6.4f, AX * 1.5f, 12, 2);
		}
		// processor power, along the top edge
		{
			const FVector P = On(-2.93f, -BoardH * 0.5f + 1.f, 2.3f);
			Run({P, P + Out * 2.1f + AZ * 0.4f, FVector(FMath::Lerp(P.X, -15.f, 0.7f), P.Y + 1.1f, 42.2f), FVector(-15.f, -7.2f, 43.2f), FVector(-15.f, -9.8f, 43.2f)}, Out, AX * 4.8f, AZ * 1.6f, 8, 2);
		}
		// one data cable for every drive that isn't on the board itself
		int32 Sata = 0;
		for (FName Id : State.Storages)
		{
			const FPartDef* Sd = FCatalog::Find(Id);
			if (!Sd || Sd->Tag1 != TEXT("HDD") || Sata >= 4) continue;
			const FVector P = On(12.2f - 6.f + (3 - Sata) * 1.1f, BoardH * 0.5f - 1.3f, 1.4f);
			Run({P, P + Out * 2.2f, FVector(4.2f, P.Y + 1.2f, 15.4f), FVector(5.6f, -7.9f, 15.5f), FVector(5.6f, -9.8f, 15.5f)}, Out, AZ * 1.8f, AX * 0.85f, 3, 1);
			Sata++;
		}
		// a cable to every power socket of every graphics card, down through the shroud
		for (int32 i = 0; i < State.Gpus.Num(); i++)
			if (const FPartDef* G = FCatalog::Find(State.Gpus[i]))
			{
				const float T = GpuThick(*G), Z = TowerGpuZ(State.Gpus, i, *G) - T + 1.02f;
				const int32 N = T > 5.f ? 3 : T > 4.f ? 2 : 1;
				// cards higher up pass outside the ones below
				const float Clear = 2.9f + 0.7f * (State.Gpus.Num() - 1 - i);
				for (int32 k = 0; k < N; k++)
				{
					const FVector P(-21.5f + GpuLength(*G) - 3.4f - k * 4.4f, 3.1f, Z);
					Run({P, P + Out * Clear + AZ * -0.2f, FVector(P.X + 0.3f, P.Y + Clear, FMath::Lerp(Z, 10.2f, 0.55f)), FVector(P.X + 0.4f, P.Y + Clear * 0.75f, 9.9f)}, Out, AX * 3.9f, AZ * 2.2f, 7, 2);
					// the rubber lined hole in the cover it goes down through
					Vis.Box(FVector(P.X + 0.4f, P.Y + Clear * 0.75f, 10.68f), FVector(4.3f, 2.3f, 0.14f), FLinearColor(0.008f, 0.008f, 0.01f), 0.f, 0.85f);
				}
			}
	}
	if (bFinished)
	{
		DrawPowerButton(Vis, this, bOpen ? FVector(0, 1, 0) : FVector(1, 0, 0));
	}
	bShownRunning = bRunning;
	ShownLook = LookNow();
}

void APCBuildActor::ShowBlink(bool bShow)
{
	if (!bShow && !bBlinking) return;
	if (bShow && !bBlinking)
	{
		for (int32 b = 0; b < 2; b++)
		{
			Blink[b].Init(this, Pivot, true);
			for (int32 k = b; k < 8; k += 2) Blink[b].Box(FVector(-19.9f + k * 4.55f, 35.76f, 10.f), FVector(0.75f, 0.16f, 0.75f), FLinearColor(0.15f, 1.f, 0.35f), 0.f, 0.3f, 11.f);
		}
		Blink[1].Box(FVector(19.95f, 35.6f, 8.4f), FVector(0.8f, 0.3f, 0.8f), FLinearColor(0.2f, 0.6f, 1.f), 0.f, 0.3f, 7.f);
	}
	bBlinking = bShow;
	if (!bShow) { for (FPrimBatch& B : Blink) B.Clear(); return; }
	for (FPrimBatch& B : Blink)
	{
		if (FMath::FRand() > 0.45f) continue;
		const bool bLit = FMath::FRand() < 0.6f;
		for (auto& KV : B.Comps) if (KV.Value) KV.Value->SetVisibility(bLit);
	}
}

FTransform APCBuildActor::SlotFor(const FPartDef& D) const
{
	// Mirrors the layout in Rebuild(), for the slot the next part will take.
	const FPartDef* CaseD = FCatalog::Find(State.Case);
	const FPartDef* Board = FCatalog::Find(State.Board);
	if (IsNode())
	{
		const int32 Index = D.Cat == EPartCat::Storage ? State.Storages.Num() : D.Cat == EPartCat::GPU ? State.Gpus.Num() : D.Cat == EPartCat::PSU ? State.Psus.Num() : 0;
		return NodeSlot(D, Index, State.Rams.Num());
	}
	const bool bOpen = IsOpenFrame();
	const float L = 50.f + (CaseD ? CaseD->Extra : 1) * 6.f;
	FTransform BF;
	if (bOpen) BF = FTransform(FRotator::ZeroRotator, FVector(-L * 0.5f + 28.f, 0, 5.5f));
	else BF = FTransform(FRotationMatrix::MakeFromXZ(FVector(1, 0, 0), FVector(0, 1, 0)).Rotator(), FVector(-9.5f, -9.f, 26.f));
	auto OnBoard = [&](FVector Local, FRotator R = FRotator::ZeroRotator) { return FTransform(R, Local) * BF; };
	const FString Tag = Board ? Board->Tag3 : FString(TEXT("ATX"));
	const float H = Tag == TEXT("ATX") ? 30.5f : 24.4f;
	const float W = 24.4f;
	const float Top = -H * 0.2f;
	const bool bMining = Tag == TEXT("Mining");
	const FVector CpuAt = bMining ? FVector(-20.6f, -3.7f, 0.85f) : FVector(0, Top, 0.85f);
	switch (D.Cat)
	{
	case EPartCat::Motherboard: return BF;
	case EPartCat::CPU:
	case EPartCat::Cooler: return OnBoard(CpuAt);
	case EPartCat::RAM:
		return OnBoard(FVector((bMining ? -15.6f : W * 0.27f) + RamSlot(bMining || !Board ? 2 : Board->Extra, State.Rams.Num()) * (bMining ? 1.5f : 1.3f), bMining ? -1.2f : Top, 2.45f), FRotationMatrix::MakeFromXY(FVector(0, 1, 0), FVector(0, 0, 1)).Rotator());
	case EPartCat::Storage:
		return DriveSlot(D, State.DriveCount(D.Tag1 == TEXT("HDD")), Tag, BF, bOpen, L);
	case EPartCat::GPU:
		if (bOpen) return RigGpu(D, L, State.Gpus.Num());
		return FTransform(FRotator::ZeroRotator, FVector(-21.5f + GpuLength(D) * 0.5f, -2.95f, TowerGpuZ(State.Gpus, State.Gpus.Num(), D)), FVector(1, 1, -1));
	case EPartCat::PSU:
	{
		const int32 i = State.Psus.Num();
		if (bOpen) return FTransform(FRotator::ZeroRotator, FVector(L * 0.5f - 9.f, i % 2 ? 9.f : -9.f, i >= 2 ? 14.1f : 5.5f));
		return FTransform(FRotator::ZeroRotator, FVector(-13.5f, 0.f, 0.8f));
	}
	default: return FTransform::Identity;
	}
}

FString APCBuildActor::TryInstall(FName PartId)
{
	const FPartDef* D = FCatalog::Find(PartId);
	if (!D) return TEXT("Unknown part.");
	if (bFinished) return TEXT("The case is closed. Press R to open it first.");
	const FString Err = State.CanInstall(*D);
	if (!Err.IsEmpty()) return Err;
	State.Install(*D);
	Rebuild();
	return FString();
}

bool APCBuildActor::RemoveLast(FName& OutId)
{
	if (bFinished) return false;
	if (!State.RemoveLast(OutId)) return false;
	Rebuild();
	return true;
}

FString APCBuildActor::TryBoot()
{
	if (bFinished) return TEXT("Already built.");
	const FString Err = State.CheckBoot();
	if (!Err.IsEmpty()) return Err;
	bFinished = true;
	bOn = false;
	Rebuild();
	return FString();
}

void APCBuildActor::OpenCase()
{
	bFinished = false;
	bRunning = false;
	Income = 0; Watts = 0;
	Rebuild();
}

// ---------------------------------------------------------------- ARackActor

// A patch lead as one smooth curve through a few points.
static void DrawLead(FPrimBatch& B, const TArray<FVector>& P, float Thick, FLinearColor Col)
{
	auto At = [&P](int32 i) { return P[FMath::Clamp(i, 0, P.Num() - 1)]; };
	FVector Prev = P[0];
	for (int32 s = 0; s + 1 < P.Num(); s++)
		for (int32 k = 1; k <= 8; k++)
		{
			const float u = k / 8.f, u2 = u * u, u3 = u2 * u;
			const FVector A = At(s - 1), Bq = At(s), C = At(s + 1), D = At(s + 2);
			const FVector Q = 0.5f * (2.f * Bq + (C - A) * u + (2.f * A - 5.f * Bq + 4.f * C - D) * u2 + (3.f * Bq - A - 3.f * C + D) * u3);
			const FVector Dir = Q - Prev;
			if (Dir.Size() > 0.05f)
				B.Add(EShape::Cylinder, (Q + Prev) * 0.5f, FVector(Thick, Thick, Dir.Size() + Thick * 0.5f), FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator(), Col, 0.f, 0.5f);
			Prev = Q;
		}
}

const float ARackActor::SwitchZ = 172.f;

ARackActor::ARackActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Pivot);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

ARackActor* ARackActor::Spawn(UWorld* W, const FVector& Loc, const FRotator& Rot)
{
	ARackActor* A = W->SpawnActorDeferred<ARackActor>(ARackActor::StaticClass(), FTransform(Rot, Loc));
	A->FinishSpawning(FTransform(Rot, Loc));
	A->Box->SetBoxExtent(FVector(30.f, 45.f, 100.f));
	A->Box->SetRelativeLocation(FVector(0, 0, 100.f));
	A->Rebuild();
	return A;
}

TArray<APCBuildActor*> ARackActor::Nodes() const
{
	TArray<APCBuildActor*> Out;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
		if (It->Rack == this && !It->IsActorBeingDestroyed()) Out.Add(*It);
	Out.Sort([](const APCBuildActor& A, const APCBuildActor& B) { return A.RackSlot < B.RackSlot; });
	return Out;
}

int32 ARackActor::FreeSlot() const
{
	const TArray<APCBuildActor*> N = Nodes();
	for (int32 i = 0; i < NumSlots; i++)
		if (!N.ContainsByPredicate([i](const APCBuildActor* X) { return X->RackSlot == i; })) return i;
	return -1;
}

FTransform ARackActor::SlotTransform(int32 i) const
{
	return FTransform(FRotator::ZeroRotator, FVector(0, 12.f, SlotZ(i))) * GetActorTransform();
}

FTransform ARackActor::SwitchTransform() const
{
	return FTransform(FRotator::ZeroRotator, FVector(0, 28.f, SwitchZ)) * GetActorTransform();
}

void ARackActor::Mount(APCBuildActor* Node, int32 Slot)
{
	Node->Rack = this;
	Node->RackSlot = Slot;
	Node->SetActorScale3D(FVector::OneVector);
	Node->SetActorTransform(SlotTransform(Slot));
	Node->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Node->SetActorEnableCollision(true);
	Node->Vis.SetShadow(false);
	Rebuild();
}

void ARackActor::Unmount(APCBuildActor* Node)
{
	Node->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Node->Rack = nullptr;
	Node->RackSlot = -1;
	Node->Patch = 0;
	Node->Outlet = nullptr;
	Node->Net = nullptr;
	Node->bRunning = false; Node->Income = 0; Node->Watts = 0;
	Node->Rebuild();
	Rebuild();
}

void ARackActor::Rebuild()
{
	Vis.Clear();
	Vis.Init(this, Pivot, true);
	Vis.bShadow = true;
	const FPartDef* RackD = FCatalog::Find(FName("rack_42"));
	if (RackD) BuildPartVisual(Vis, *RackD, FTransform::Identity);
	// only the big panels throw a shadow worth drawing
	for (auto& KV : Vis.Comps) if (KV.Value && KV.Value->Bounds.BoxExtent.GetMax() < 70.f) KV.Value->SetCastShadow(false);
	Vis.bShadow = false;
	const FPartDef* SwD = FCatalog::Find(SwitchId);
	if (bSwitch && SwD) BuildPartVisual(Vis, *SwD, FTransform(FRotator::ZeroRotator, FVector(0, 28.f, SwitchZ)));
	if (bLiquid)
	{
		// coolant manifolds up both sides of the front, blue in and red out, and a pump unit on top
		const FLinearColor In(0.02f, 0.25f, 0.95f), Out(0.85f, 0.05f, 0.02f), Steel(0.55f, 0.58f, 0.6f);
		Vis.Add(EShape::Cylinder, FVector(-31.6f, 44.f, 95.f), FVector(3.6f, 3.6f, 165.f), FRotator::ZeroRotator, In, 0.2f, 0.35f);
		Vis.Add(EShape::Cylinder, FVector(31.6f, 44.f, 95.f), FVector(3.6f, 3.6f, 165.f), FRotator::ZeroRotator, Out, 0.2f, 0.35f);
		for (int32 i = 0; i < NumSlots; i++)
			for (int32 s = -1; s <= 1; s += 2)
				Vis.Add(EShape::Cylinder, FVector(s * 31.6f, 44.f, SlotZ(i) + 14.f), FVector(5.2f, 5.2f, 3.f), FRotator::ZeroRotator, Steel, 0.9f, 0.3f);
		Vis.Box(FVector(0, -12.f, 207.f), FVector(48.f, 46.f, 14.f), FLinearColor(0.07f, 0.08f, 0.1f), 0.5f, 0.45f);
		Vis.Box(FVector(0, 11.4f, 207.f), FVector(30.f, 1.f, 3.f), FLinearColor(0.1f, 0.55f, 1.f), 0.f, 0.3f, 6.f);
	}
	// the leads the player has plugged in. Network runs up the left in one tidy bundle to the switch, power hooks into the strip on the right.
	bool bBundle = false;
	float Lowest = SwitchZ;
	for (APCBuildActor* N : Nodes())
	{
		const int32 S = N->RackSlot;
		const float Z = SlotZ(S);
		for (int32 Kind = 1; Kind <= 2; Kind++)
		{
			const FVector P = LeadPort(S, Kind);
			const bool bIn = (N->Patch & Kind) != 0;
			const FLinearColor Ring = bIn ? FLinearColor(0.02f, 0.02f, 0.025f) : Kind == 2 ? FLinearColor(0.1f, 0.5f, 1.f) : FLinearColor(1.f, 0.6f, 0.05f);
			Vis.Box(P + FVector(0, -0.2f, 0), Kind == 2 ? FVector(2.6f, 0.8f, 2.2f) : FVector(3.4f, 0.8f, 2.6f), Ring, 0.f, 0.4f, bIn ? 0.f : 4.f);
		}
		if (N->Patch & 2)
		{
			const float X = -26.4f - (S % 4) * 0.85f, Y = 51.f + (S / 4) * 0.9f, Px = -14.f + S * 1.4f;
			const FVector A = LeadPort(S, 2);
			DrawLead(Vis, {A, A + FVector(0, 3.5f, 0), FVector(-22.f, Y + 1.5f, Z + 4.f), FVector(X, Y, Z + 11.f)}, 0.62f, FLinearColor(0.03f, 0.25f, 0.95f));
			Vis.Add(EShape::Cylinder, FVector(X, Y, (Z + 11.f + SwitchZ - 9.f) * 0.5f), FVector(0.62f, 0.62f, FMath::Max(1.f, SwitchZ - 9.f - Z - 11.f)), FRotator::ZeroRotator, FLinearColor(0.03f, 0.25f, 0.95f), 0.f, 0.5f);
			DrawLead(Vis, {FVector(X, Y, SwitchZ - 9.f), FVector(X + 2.f, Y - 1.f, SwitchZ - 2.f), FVector(Px, 47.5f, SwitchZ + 1.5f), FVector(Px, 43.4f, SwitchZ + 1.5f)}, 0.62f, FLinearColor(0.03f, 0.25f, 0.95f));
			bBundle = true;
			Lowest = FMath::Min(Lowest, Z + 11.f);
		}
		if (N->Patch & 1)
		{
			const FVector A = LeadPort(S, 1);
			DrawLead(Vis, {A, A + FVector(0.5f, 4.f, -0.5f), FVector(25.5f, 53.f, Z), FVector(28.8f, 50.f, Z + 4.f), FVector(28.6f, 46.5f, Z + 7.f)}, 0.95f, FLinearColor(0.015f, 0.015f, 0.018f));
		}
	}
	if (bBundle)
		for (float Z = Lowest + 6.f; Z < SwitchZ - 12.f; Z += 32.f)
			Vis.Box(FVector(-27.7f, 51.45f, Z), FVector(4.4f, 2.6f, 1.6f), FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 0.9f);
}

FVector ARackActor::LeadPort(int32 Slot, int32 Kind)
{
	return FVector(Kind == 2 ? -19.f : 16.f, 48.1f, SlotZ(Slot) + 3.2f);
}

bool ARackActor::LeadFitsAt(int32 Kind, const FVector& Local)
{
	// the switch is across the top, the power strip runs up the right-hand side
	return Kind == 2 ? Local.Z > SwitchZ - 24.f : Local.X > 19.f;
}

void ARackActor::ShowLead(int32 Slot, int32 Kind, const FVector* LocalEnd)
{
	Lead.Clear();
	if (!LocalEnd) return;
	Lead.Init(this, Pivot, true);
	const FVector A = LeadPort(Slot, Kind), B = *LocalEnd;
	const FLinearColor Col = Kind == 2 ? FLinearColor(0.03f, 0.25f, 0.95f) : FLinearColor(0.015f, 0.015f, 0.018f);
	const float Sag = FMath::Min(18.f, FVector::Dist(A, B) * 0.18f);
	DrawLead(Lead, {A, A + FVector(0, 5.f, 0), (A + B) * 0.5f + FVector(0, 7.f, -Sag), B + FVector(0, 4.f, 0), B}, Kind == 2 ? 0.62f : 0.95f, Col);
	Lead.Box(B, FVector(1.8f, 3.f, 1.6f), LeadFitsAt(Kind, B) ? FLinearColor(0.1f, 1.f, 0.3f) : FLinearColor(0.7f, 0.7f, 0.72f), 0.f, 0.4f, LeadFitsAt(Kind, B) ? 5.f : 0.f);
}

// ---------------------------------------------------------------- ATycoonProp

ATycoonProp::ATycoonProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Pivot);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

ATycoonProp* ATycoonProp::Spawn(UWorld* W, EPropType InType, const FVector& Loc, const FVector& BoxHalf, const FVector& BoxOffset)
{
	ATycoonProp* A = W->SpawnActorDeferred<ATycoonProp>(ATycoonProp::StaticClass(), FTransform(FRotator::ZeroRotator, Loc));
	A->Type = InType;
	A->FinishSpawning(FTransform(FRotator::ZeroRotator, Loc));
	A->Box->SetBoxExtent(BoxHalf);
	A->Box->SetRelativeLocation(BoxOffset);
	A->Vis.Init(A, A->Pivot, true);
	return A;
}

ARoomActor::ARoomActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Static);
}

FString APCBuildActor::Handle() const
{
	FString Kind, Num;
	if (MachineName.Split(TEXT(" "), &Kind, &Num) && Num.IsNumeric() && (Kind == TEXT("PC") || Kind == TEXT("Server")))
		return Kind.ToLower() + FString::FromInt(FCString::Atoi(*Num));
	return MachineName.ToLower().Replace(TEXT(" "), TEXT(""));
}

// ---------------------------------------------------------------- ASlidingDoor

ASlidingDoor::ASlidingDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Leaf[0] = CreateDefaultSubobject<USceneComponent>(TEXT("LeafL"));
	Leaf[1] = CreateDefaultSubobject<USceneComponent>(TEXT("LeafR"));
	for (USceneComponent* L : Leaf) { L->SetupAttachment(Pivot); L->SetMobility(EComponentMobility::Movable); }
	Block = CreateDefaultSubobject<UBoxComponent>(TEXT("Block"));
	Block->SetupAttachment(Pivot);
	Block->SetCollisionProfileName(TEXT("BlockAll"));
}

ASlidingDoor* ASlidingDoor::Spawn(UWorld* W, const FVector& Loc, float Yaw)
{
	const FTransform X(FRotator(0, Yaw, 0), Loc);
	ASlidingDoor* A = W->SpawnActor<ASlidingDoor>(ASlidingDoor::StaticClass(), X);
	const FLinearColor White(0.92f, 0.93f, 0.95f), Steel(0.55f, 0.57f, 0.6f), Light(0.97f, 0.99f, 1.f), Glass(0.55f, 0.66f, 0.74f);
	A->Block->SetBoxExtent(FVector(65, 6, 110));
	A->Block->SetRelativeLocation(FVector(0, 0, 110));
	A->Frame.Init(A, A->Pivot, true);
	for (int32 s = -1; s <= 1; s += 2) A->Frame.Box(FVector(s * 70.f, 0, 118), FVector(10, 12, 236), White, 0.1f, 0.35f, 0.f, true);
	A->Frame.Box(FVector(0, 0, 223), FVector(150, 12, 26), White, 0.1f, 0.35f);
	A->Frame.Box(FVector(0, 0, 223), FVector(92, 13, 4), Light, 0.f, 0.3f, 4.f);
	for (int32 i = 0; i < 2; i++)
	{
		// each leaf hangs off its outer edge, so opening it is pulling it back into the frame
		const float s = i ? 1.f : -1.f;
		A->Leaf[i]->SetRelativeLocation(FVector(s * 65.f, 0, 0));
		A->LeafVis[i].Init(A, A->Leaf[i], true);
		A->LeafVis[i].Box(FVector(-s * 32.5f, 0, 105), FVector(65, 5, 210), White, 0.2f, 0.3f);
		A->LeafVis[i].Box(FVector(-s * 32.5f, 0, 142), FVector(46, 6, 112), Glass, 0.4f, 0.08f);
		A->LeafVis[i].Box(FVector(-s * 62.f, 0, 105), FVector(2, 6.5f, 190), Light, 0.f, 0.3f, 3.f);
		A->LeafVis[i].Box(FVector(-s * 32.5f, 0, 42), FVector(50, 6, 36), Steel, 0.9f, 0.3f);
	}
	return A;
}

void ASlidingDoor::Tick(float DT)
{
	Super::Tick(DT);
	float Near = 1e9f;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (APawn* P = It->IsValid() ? It->Get()->GetPawn() : nullptr)
			Near = FMath::Min(Near, (float)FVector::Dist2D(P->GetActorLocation(), GetActorLocation()));
	// a little further to close than to open, so it doesn't flutter on the edge
	const bool bWant = Near < (Open > 0.05f ? 290.f : 240.f);
	const float Was = Open;
	Open = FMath::FInterpConstantTo(Open, bWant ? 1.f : 0.f, DT, 2.6f);
	if (Open == Was) return;
	if (Was == 0.f || Was == 1.f) TySfx::Play(GetWorld(), TEXT("move_door"), 0.35f, 0.03f);
	const float E = Open * Open * (3.f - 2.f * Open);
	for (USceneComponent* L : Leaf) L->SetRelativeScale3D(FVector(1.f - 0.93f * E, 1, 1));
	Block->SetCollisionEnabled(Open > 0.35f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}
