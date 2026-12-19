#include "TycoonCables.h"
#include "TycoonProf.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TycoonGame.h"
#include "TycoonHeat.h"
#include "TycoonLayout.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RotationMatrix.h"

EPort CableKind(const FPartDef& D)
{
	if (D.Tag1 == TEXT("Ethernet")) return EPort::Ethernet;
	if (D.Tag1 == TEXT("RackPower")) return EPort::RackPower;
	if (D.Tag1 == TEXT("Fiber")) return EPort::Fiber;
	return EPort::Power;
}

const TCHAR* PortName(EPort K)
{
	switch (K)
	{
	case EPort::Ethernet: return TEXT("ethernet");
	case EPort::RackPower: return TEXT("rack power");
	case EPort::Fiber: return TEXT("fiber");
	default: return TEXT("power");
	}
}

static FLinearColor Jacket(EPort K)
{
	switch (K)
	{
	case EPort::Ethernet: return FLinearColor(0.03f, 0.22f, 0.9f);
	case EPort::RackPower: return FLinearColor(0.95f, 0.28f, 0.02f);
	case EPort::Fiber: return FLinearColor(1.f, 0.72f, 0.02f);
	default: return FLinearColor(0.018f, 0.018f, 0.02f);
	}
}

static float Thickness(EPort K)
{
	switch (K)
	{
	case EPort::Ethernet: return 0.95f;
	case EPort::RackPower: return 2.8f;
	case EPort::Fiber: return 0.82f;
	default: return 1.25f;
	}
}

void BuildCableCoil(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	const EPort K = CableKind(D);
	const FLinearColor Col = Jacket(K);
	const float T = K == EPort::RackPower ? 2.0f : 0.95f;
	const int32 Turns = K == EPort::RackPower ? 3 : 4 + FMath::Min(D.Extra / 5, 3);
	const int32 N = 28;
	for (int32 r = 0; r < Turns; r++)
		for (int32 i = 0; i < N; i++)
		{
			const float a0 = 2.f * PI * i / N, a1 = 2.f * PI * (i + 1) / N;
			const float R = 8.6f + (r % 2) * T * 0.8f;
			const float Z = T * 0.5f + r * T * 0.72f;
			const FVector A = F.TransformPosition(FVector(FMath::Cos(a0) * R, FMath::Sin(a0) * R, Z));
			const FVector C = F.TransformPosition(FVector(FMath::Cos(a1) * R, FMath::Sin(a1) * R, Z));
			B.Add(EShape::Cylinder, (A + C) * 0.5f, FVector(T, T, (C - A).Size() + T * 0.3f), FRotationMatrix::MakeFromZ((C - A).GetSafeNormal()).Rotator(), Col, 0.f, 0.55f, 0.f, false);
		}
	// velcro tie and the two plugs
	const float Top = Turns * T * 0.72f;
	auto Bx = [&](FVector At, FVector Size, FLinearColor C)
	{
		B.Add(EShape::Cube, F.TransformPosition(At), Size, F.Rotator(), C, 0.f, 0.6f, 0.f, false);
	};
	Bx(FVector(0, 9.f, Top * 0.5f + 0.3f), FVector(2.6f, 3.6f, Top + 1.f), FLinearColor(0.75f, 0.05f, 0.03f));
	const FLinearColor Plug = K == EPort::Ethernet ? FLinearColor(0.75f, 0.78f, 0.8f) : K == EPort::Fiber ? FLinearColor(0.03f, 0.55f, 0.2f) : FLinearColor(0.03f, 0.03f, 0.035f);
	if (K == EPort::Power || K == EPort::Ethernet)
	{
		const TCHAR* Near = K == EPort::Power ? TEXT("/Game/Props/SM_P_PlugPower.SM_P_PlugPower") : TEXT("/Game/Props/SM_P_PlugNet.SM_P_PlugNet");
		const TCHAR* Far = K == EPort::Power ? TEXT("/Game/Props/SM_P_PlugIEC.SM_P_PlugIEC") : Near;
		// lying next to the coil, pointing away from it
		B.AddMesh(Near, FTransform(FRotator(0, 80, 0), FVector(10.8f, -5.2f, 1.3f)) * F, TMap<FName, FLinearColor>());
		B.AddMesh(Far, FTransform(FRotator(0, 100, 0), FVector(-10.8f, -5.2f, 1.3f)) * F, TMap<FName, FLinearColor>());
		return;
	}
	Bx(FVector(10.5f, -3.f, T), FVector(2.2f, 5.f, T + 1.2f), Plug);
	Bx(FVector(-10.5f, -3.f, T), FVector(2.2f, 5.f, T + 1.2f), Plug);
}

ACableActor::ACableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
}

ACableActor* ACableActor::Spawn(UWorld* W, FName Id, AActor* From)
{
	const FPartDef* D = FCatalog::Find(Id);
	if (!D || !From) return nullptr;
	ACableActor* C = W->SpawnActor<ACableActor>();
	C->PartId = Id;
	C->Kind = CableKind(*D);
	C->MaxLen = D->Extra * 100.f;
	C->From = From;
	return C;
}

FTransform ACableActor::StartPort() const
{
	return Start ? TyCable::PropPort(Start, StartIndex) : TyCable::DevicePort(From, Kind);
}

float ACableActor::LengthTo(const FVector& End) const
{
	FVector Prev = StartPort().GetLocation();
	float L = 0.f;
	for (const FVector& P : Trail) { L += FVector::Dist(Prev, P); Prev = P; }
	return L + FVector::Dist(Prev, End);
}

bool ACableActor::Clear(const FVector& P0, const FVector& P1, const FVector& End) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CableClear), false, From);
	if (To) Q.AddIgnoredActor(To);
	if (Start) { Q.AddIgnoredActor(Start); if (Start->Cord) Q.AddIgnoredActor(Start->Cord); }
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	for (TActorIterator<ATycoonProp> It(GetWorld()); It; ++It)
		if (FVector::Dist(It->GetActorLocation(), End) < 90.f) { Q.AddIgnoredActor(*It); if (It->Cord) Q.AddIgnoredActor(It->Cord); }
	const float D = FVector::Dist(P0, P1);
	if (D < 1.f) return true;
	// stop a little short, so the wall a port is mounted on doesn't count as being in the way
	const FVector B = FVector::Dist(P1, End) < 1.f ? P1 - (P1 - P0) / D * FMath::Min(8.f, D * 0.5f) : P1;
	FHitResult H;
	return !GetWorld()->LineTraceSingleByChannel(H, P0, B, ECC_Visibility, Q);
}

bool ACableActor::Lay(const FVector& End)
{
	if (Kind == EPort::RackPower || Kind == EPort::Fiber) { Trail.Reset(); return true; } // these go up, not across the room
	if (FVector::Dist(End, LaidFor) < 4.f) return bLaid;
	LaidFor = End;
	const FTransform S = StartPort();
	const FVector Origin0 = S.GetLocation();
	if (Clear(Origin0, End, End)) { Trail.Reset(); bLaid = true; return true; }
	TArray<FVector> Found;
	const FVector A = Origin0 + S.GetRotation().GetForwardVector() * 18.f;
	if (!TyCable::FloorPath(GetWorld(), A, End, MaxLen * 1.6f + 300.f, Found)) { bLaid = false; return false; }

	// The floor path says which way round things to go. The cable itself doesn't have to drop to the floor,
	// so lift the corners to the straight line between the two heights and pull it tight.
	TArray<float> Along;
	Along.Add(0.f);
	for (int32 i = 1; i < Found.Num(); i++) Along.Add(Along.Last() + FVector::Dist2D(Found[i - 1], Found[i]));
	const float Total = FMath::Max(1.f, Along.Last());
	TArray<FVector> Pts;
	Pts.Add(Origin0);
	for (int32 i = 0; i < Found.Num(); i++)
	{
		FVector P = Found[i];
		P.Z = FMath::Lerp(A.Z, End.Z, Along[i] / Total);
		Pts.Add(P);
	}
	Pts.Add(End);
	Trail.Reset();
	int32 i = 0;
	while (i + 1 < Pts.Num())
	{
		int32 j = Pts.Num() - 1;
		while (j > i + 1 && !Clear(Pts[i], Pts[j], End)) j--;
		if (j < Pts.Num() - 1) Trail.Add(Pts[j]);
		i = j;
	}
	bLaid = true;
	return true;
}

bool ACableActor::LayTo(const ATycoonProp* P, int32 InPort)
{
	const FTransform E = TyCable::PropPort(P, InPort);
	LaidFor = FVector(BIG_NUMBER);
	const bool bOk = Lay(E.GetLocation() + E.GetRotation().GetForwardVector() * 6.f);
	return bOk;
}

bool ACableActor::Connect(ATycoonProp* P, int32 InPort)
{
	if (!P || InPort < 0 || TyCable::PropKind(P) != Kind) return false;
	if (P->bStrip)
		if (const ACoolerActor* Cord = Cast<ACoolerActor>(From ? From : nullptr)) { if (Cord->IsStrip()) return false; } // no cord into a cord
	if (!Reaches(TyCable::PropPort(P, InPort).GetLocation())) return false;
	To = P;
	Port = InPort;
	Rebuild();
	return true;
}

void ACableActor::Rebuild(const FVector* PreviewEnd, bool bOk)
{
	Vis.Clear();
	Vis.Init(this, Pivot, true);
	if (!IsValid(From) && !IsValid(Start)) { Path.Reset(); if (Tube) Tube->ClearInstances(); return; }

	Thick = Thickness(Kind);
	const ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	FloorZ = (GM ? GM->CurRoom().Origin.Z : 0.f) + Thick * 0.5f + 0.2f;

	// bWall: the end that goes in an outlet, an extension cord or a network port; otherwise the machine's end
	auto PlugAt = [&](const FTransform& X, bool bWall)
	{
		if (Kind == EPort::Power || Kind == EPort::Ethernet)
		{
			const bool bNet = Kind == EPort::Ethernet;
			// the cord of a fan, an AC or an extension cord grows straight out of it
			if (!bNet && !bWall && Cast<ACoolerActor>(From)) return X.GetLocation();
			const TCHAR* Mesh = bNet ? TEXT("/Game/Props/SM_P_PlugNet.SM_P_PlugNet") : bWall ? TEXT("/Game/Props/SM_P_PlugPower.SM_P_PlugPower") : TEXT("/Game/Props/SM_P_PlugIEC.SM_P_PlugIEC");
			Vis.AddMesh(Mesh, X, TMap<FName, FLinearColor>());
			return X.TransformPosition(FVector(bNet ? 3.7f : bWall ? 5.f : 5.2f, 0, 0));
		}
		const FQuat Q = X.GetRotation();
		const FVector O = X.GetLocation();
		FVector Size(3.4f, 2.6f, 2.0f);
		FLinearColor Body(0.03f, 0.03f, 0.035f);
		if (Kind == EPort::Fiber) { Size = FVector(3.f, 1.2f, 1.2f); Body = FLinearColor(0.03f, 0.55f, 0.2f); }
		else if (Kind == EPort::RackPower) { Size = FVector(8.f, 5.5f, 5.5f); Body = FLinearColor(0.05f, 0.18f, 0.75f); }
		Vis.Add(EShape::Cube, O + Q.GetForwardVector() * Size.X * 0.5f, Size, Q.Rotator(), Body, 0.f, 0.45f, 0.f, false);
		return O + Q.GetForwardVector() * Size.X;
	};

	const FTransform S = StartPort();
	PinA = PlugAt(S, Start != nullptr);
	NormA = S.GetRotation().GetForwardVector();
	bPinB = To || PreviewEnd;
	bPlugB = To != nullptr;
	float Need = 0.f;
	if (To)
	{
		const FTransform E = TyCable::PropPort(To, Port);
		PinB = PlugAt(E, true);
		NormB = E.GetRotation().GetForwardVector();
		Need = LengthTo(E.GetLocation());
	}
	else if (PreviewEnd)
	{
		PinB = *PreviewEnd;
		NormB = FVector(0, 0, -1);
		Need = LengthTo(PinB);
	}
	else
	{
		// pulled out: the far end drops
		PinB = PinA + NormA * 40.f;
		PinB.Z = FloorZ;
		Need = FMath::Min(MaxLen, 160.f);
	}
	// Never more than a metre and a half of spare on show (the rest stays coiled up), and never more than the cable has.
	const bool bUp = Kind == EPort::RackPower || Kind == EPort::Fiber;
	Rope = FMath::Max(Need, FMath::Min(MaxLen, bUp ? Need * 1.07f + 12.f : Need + 55.f));
	Rope = FMath::Max(Rope, bPinB ? (float)FVector::Dist(PinA, PinB) : 20.f);

	if (!Tube)
	{
		Tube = NewObject<UInstancedStaticMeshComponent>(this);
		Tube->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Tube->SetMobility(EComponentMobility::Movable);
		Tube->SetCollisionProfileName(TEXT("NoCollision"));
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Master.M_Master")))
		{
			TubeMat = UMaterialInstanceDynamic::Create(Base, this);
			Tube->SetMaterial(0, TubeMat);
		}
		Tube->SetupAttachment(Pivot);
		Tube->RegisterComponent();
	}
	if (TubeMat)
	{
		TubeMat->SetVectorParameterValue(TEXT("Color"), bOk ? Jacket(Kind) : FLinearColor(1.f, 0.05f, 0.03f));
		TubeMat->SetScalarParameterValue(TEXT("Roughness"), 0.6f);
		TubeMat->SetScalarParameterValue(TEXT("Metallic"), 0.f);
		TubeMat->SetScalarParameterValue(TEXT("Emissive"), bOk ? 0.f : 1.5f);
	}

	const int32 N = FMath::Clamp(FMath::CeilToInt32(FMath::Min(MaxLen, 1200.f) / 8.f), 16, 120);
	if (Path.Num() != N)
	{
		Path.SetNum(N);
		Seed();
		for (int32 k = 0; k < 45; k++) Step(1.f / 45.f);
	}
	else if (!PreviewEnd && !To) {}
	else if (!PreviewEnd && FVector::Dist(Path.Last(), PinB) > 120.f)
	{
		Seed();
		for (int32 k = 0; k < 45; k++) Step(1.f / 45.f);
	}
	Awake = PreviewEnd ? 1.f : 2.5f;
	SetActorTickEnabled(true);
	Draw();
}

void ACableActor::Seed()
{
	TArray<FVector> Line;
	Line.Add(PinA);
	Line.Append(Trail);
	Line.Add(PinB);
	TArray<float> At;
	At.Add(0.f);
	for (int32 i = 1; i < Line.Num(); i++) At.Add(At.Last() + FVector::Dist(Line[i - 1], Line[i]));
	const float L = FMath::Max(1.f, At.Last());
	const float Spare = FMath::Max(0.f, Rope - L);
	const int32 N = Path.Num();
	int32 Seg = 1;
	for (int32 k = 0; k < N; k++)
	{
		const float S = (float)k / (N - 1), D = S * L;
		while (Seg < Line.Num() - 1 && At[Seg] < D) Seg++;
		FVector P = FMath::Lerp(Line[Seg - 1], Line[Seg], (D - At[Seg - 1]) / FMath::Max(0.01f, At[Seg] - At[Seg - 1]));
		// spare length starts out as a few lazy bends, so it doesn't all fall into one heap
		const FVector Dir = (Line[Seg] - Line[Seg - 1]).GetSafeNormal2D();
		P += FVector(-Dir.Y, Dir.X, 0) * FMath::Sin(S * 3.f * PI) * FMath::Sin(S * PI) * FMath::Min(Spare * 0.18f, 12.f);
		P.Z = FMath::Max(FloorZ, (float)P.Z);
		Path[k] = P;
	}
	Old = Path;
}

void ACableActor::Step(float DT)
{
	const int32 N = Path.Num();
	if (N < 3) return;
	if (Old.Num() != N) Old = Path;
	const float Seg = Rope / (N - 1);
	TArray<FVector> Was = Path;
	const FVector G(0, 0, -980.f * DT * DT);
	for (int32 i = 1; i < N; i++)
	{
		const FVector V = (Path[i] - Old[i]) * 0.90f;
		Path[i] += V.GetClampedToMaxSize(12.f) + G;
	}
	Old = Was;
	const float Straight = bPinB ? FVector::Dist(PinA, PinB) : 0.f;
	const bool bLoose = Rope - Straight > Seg * 4.f;
	for (int32 It = 0; It < 24; It++)
	{
		Path[0] = PinA;
		if (bPinB) Path[N - 1] = PinB;
		if (bLoose)
		{
			// a cable leaves its plug straight before it starts to bend
			Path[1] = FMath::Lerp(Path[1], PinA + NormA * Seg, 0.07f);
			if (bPlugB) Path[N - 2] = FMath::Lerp(Path[N - 2], PinB + NormB * Seg, 0.07f);
		}
		for (int32 i = 0; i + 1 < N; i++)
		{
			FVector D = Path[i + 1] - Path[i];
			const float Len = D.Size();
			if (Len < 0.001f) continue;
			const float WA = i == 0 ? 0.f : 1.f, WB = (bPinB && i + 1 == N - 1) ? 0.f : 1.f;
			if (WA + WB <= 0.f) continue;
			D *= (Len - Seg) / Len / (WA + WB);
			Path[i] += D * WA;
			Path[i + 1] -= D * WB;
		}
		if (It % 3 == 0)
			for (int32 i = 0; i + 2 < N; i++)
			{
				// a little stiffness: it bends, but it doesn't fold
				FVector D = Path[i + 2] - Path[i];
				const float Len = D.Size(), Min = Seg * 1.75f;
				if (Len >= Min || Len < 0.001f) continue;
				D *= (Len - Min) / Len * 0.2f;
				if (i > 0) Path[i] += D;
				if (!bPinB || i + 2 < N - 1) Path[i + 2] -= D;
			}
		for (int32 i = 1; i < N; i++)
		{
			// no point can be further from a plug than the cable between them: this is what makes a tight cable go straight
			FVector D = Path[i] - PinA;
			if (D.SizeSquared() > FMath::Square(i * Seg)) Path[i] = PinA + D.GetSafeNormal() * i * Seg;
			if (bPinB)
			{
				D = Path[i] - PinB;
				const float Max = (N - 1 - i) * Seg;
				if (D.SizeSquared() > Max * Max) Path[i] = PinB + D.GetSafeNormal() * Max;
			}
		}
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CableSim), false, From);
	for (const ATycoonProp* End : {To, Start})
		if (End) { Q.AddIgnoredActor(End); if (End->Cord) Q.AddIgnoredActor(End->Cord); }
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (APawn* P = PC->GetPawn()) Q.AddIgnoredActor(P);
	const bool bUp = Kind == EPort::RackPower || Kind == EPort::Fiber;
	for (int32 i = 1; i < (bPinB ? N - 1 : N); i++)
	{
		if (!bUp && FVector::DistSquared(Was[i], Path[i]) > 0.04f)
		{
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, Was[i], Path[i], ECC_Visibility, Q) && !H.bStartPenetrating)
			{
				AActor* A = H.GetActor();
				if (!Cast<APartActor>(A) && !Cast<ACardboardActor>(A))
				{
					Path[i] = H.ImpactPoint + H.ImpactNormal * (Thick * 0.5f + 0.3f);
					Old[i] = FMath::Lerp(Old[i], Path[i], 0.5f);
				}
			}
		}
		if (Path[i].Z <= FloorZ)
		{
			Path[i].Z = FloorZ;
			Old[i] = FMath::Lerp(Old[i], Path[i], 0.35f);
		}
	}
}

void ACableActor::Draw()
{
	if (!Tube) return;
	const int32 N = FMath::Max(0, Path.Num() - 1);
	// draw it a little smoother than it is simulated: a real jacket has no kinks
	TArray<FVector> P = Path;
	for (int32 Pass = 0; Pass < 3; Pass++)
	{
		const TArray<FVector> Q = P;
		for (int32 i = 2; i + 2 < Q.Num(); i++) P[i] = Q[i] * 0.5f + (Q[i - 1] + Q[i + 1]) * 0.25f;
	}
	TArray<FTransform> X;
	X.Reserve(N);
	for (int32 i = 0; i < N; i++)
	{
		const FVector D = P[i + 1] - P[i];
		X.Add(FTransform(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).ToQuat(), (P[i] + P[i + 1]) * 0.5f, FVector(Thick, Thick, D.Size() + Thick * 0.5f) / 100.f));
	}
	if (Tube->GetInstanceCount() != N)
	{
		Tube->ClearInstances();
		Tube->AddInstances(X, false, true);
	}
	else if (N > 0) Tube->BatchUpdateInstancesTransforms(0, X, true, true, true);
}

void ACableActor::Tick(float DeltaSeconds)
{
	TyProf::FScope Prof(TEXT("Cables"));
	Super::Tick(DeltaSeconds);
	if (Path.Num() < 3 || (!IsValid(From) && !IsValid(Start)) || Awake <= 0.f) { SetActorTickEnabled(false); return; }
	Step(FMath::Min(DeltaSeconds, 1.f / 40.f));
	Draw();
	Awake -= DeltaSeconds;
}

namespace TyCable
{
	// A* over a grid of the floor, then the string is pulled tight: every point that can be skipped in a straight line is.
	bool FloorPath(UWorld* W, const FVector& A, const FVector& B, float Budget, TArray<FVector>& Out)
	{
		Out.Reset();
		const ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>();
		if (!GM) return false;
		const FRoom& R = GM->CurRoom();
		const float Cell = 12.f, Z = R.Origin.Z + 9.f;
		const FCollisionShape Ball = FCollisionShape::MakeSphere(6.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CablePath), false);
		for (TActorIterator<APartActor> It(W); It; ++It) Q.AddIgnoredActor(*It);
		for (TActorIterator<APawn> It(W); It; ++It) Q.AddIgnoredActor(*It);
		const int32 NX = FMath::FloorToInt32(2.f * R.HX / Cell), NY = FMath::FloorToInt32((2.f * R.HY + R.North) / Cell);
		if (NX < 2 || NY < 2) return false;
		auto At = [&](int32 I) { return FVector(R.Origin.X - R.HX + (I % NX + 0.5f) * Cell, R.Origin.Y - R.HY + (I / NX + 0.5f) * Cell, Z); };
		TArray<int8> Free;
		Free.Init(-1, NX * NY);
		auto IsFree = [&](int32 I)
		{
			if (Free[I] < 0) Free[I] = W->OverlapBlockingTestByChannel(At(I), FQuat::Identity, ECC_Visibility, Ball, Q) ? 0 : 1;
			return Free[I] == 1;
		};
		auto Nearest = [&](const FVector& P)
		{
			const int32 X0 = FMath::Clamp(FMath::FloorToInt32((P.X - R.Origin.X + R.HX) / Cell), 0, NX - 1), Y0 = FMath::Clamp(FMath::FloorToInt32((P.Y - R.Origin.Y + R.HY) / Cell), 0, NY - 1);
			for (int32 Ring = 0; Ring < 10; Ring++)
			{
				int32 Best = -1; float BestD = BIG_NUMBER;
				for (int32 y = Y0 - Ring; y <= Y0 + Ring; y++)
					for (int32 x = X0 - Ring; x <= X0 + Ring; x++)
					{
						if (x < 0 || y < 0 || x >= NX || y >= NY || FMath::Max(FMath::Abs(x - X0), FMath::Abs(y - Y0)) != Ring) continue;
						const int32 I = y * NX + x;
						const float D = FVector::Dist2D(At(I), P);
						if (D < BestD && IsFree(I)) { BestD = D; Best = I; }
					}
				if (Best >= 0) return Best;
			}
			return -1;
		};
		const int32 S = Nearest(A), E = Nearest(B);
		if (S < 0 || E < 0) return false;
		auto Guess = [&](int32 I)
		{
			const int32 DX = FMath::Abs(I % NX - E % NX), DY = FMath::Abs(I / NX - E / NX);
			return Cell * (FMath::Max(DX, DY) + 0.4142f * FMath::Min(DX, DY));
		};
		TArray<float> G; G.Init(BIG_NUMBER, NX * NY);
		TArray<int32> From; From.Init(-1, NX * NY);
		struct FNode { float F; int32 I; };
		auto Less = [](const FNode& L, const FNode& M) { return L.F < M.F; };
		TArray<FNode> Open;
		G[S] = 0.f;
		Open.HeapPush({Guess(S), S}, Less);
		bool bFound = false;
		while (Open.Num())
		{
			FNode N;
			Open.HeapPop(N, Less);
			if (N.I == E) { bFound = true; break; }
			if (N.F > G[N.I] + Guess(N.I) + 0.01f) continue;
			const int32 X = N.I % NX, Y = N.I / NX;
			for (int32 dy = -1; dy <= 1; dy++)
				for (int32 dx = -1; dx <= 1; dx++)
				{
					if ((!dx && !dy) || X + dx < 0 || Y + dy < 0 || X + dx >= NX || Y + dy >= NY) continue;
					const int32 J = (Y + dy) * NX + X + dx;
					const float Cost = G[N.I] + Cell * (dx && dy ? 1.4142f : 1.f);
					if (Cost >= G[J] || Cost + Guess(J) > Budget || !IsFree(J)) continue;
					if (dx && dy && (!IsFree(Y * NX + X + dx) || !IsFree((Y + dy) * NX + X))) continue;
					G[J] = Cost;
					From[J] = N.I;
					Open.HeapPush({Cost + Guess(J), J}, Less);
				}
		}
		if (!bFound) return false;
		TArray<FVector> Raw;
		for (int32 I = E; I >= 0; I = From[I]) Raw.Insert(At(I), 0);
		Raw.Insert(FVector(A.X, A.Y, Z), 0);
		Raw.Add(FVector(B.X, B.Y, Z));
		auto Clear = [&](const FVector& P0, const FVector& P1)
		{
			return !W->SweepTestByChannel(P0, P1, FQuat::Identity, ECC_Visibility, Ball, Q);
		};
		int32 i = 0;
		Out.Add(Raw[0]);
		while (i + 1 < Raw.Num())
		{
			int32 j = Raw.Num() - 1;
			while (j > i + 1 && !Clear(Raw[i], Raw[j])) j--;
			Out.Add(Raw[j]);
			i = j;
		}
		for (FVector& P : Out) P.Z = R.Origin.Z + 0.8f;
		return true;
	}

	bool Takes(const AActor* A, EPort K)
	{
		if (Cast<ARackActor>(A)) return K == EPort::RackPower || K == EPort::Fiber;
		if (Cast<ACoolerActor>(A)) return K == EPort::Power;
		const APCBuildActor* M = Cast<APCBuildActor>(A);
		return M && M->bFinished && !M->IsNode() && (K == EPort::Power || K == EPort::Ethernet);
	}

	FTransform DevicePort(const AActor* A, EPort K)
	{
		if (!IsValid(A)) return FTransform::Identity;
		if (const ACoolerActor* Fan = Cast<ACoolerActor>(A)) return Fan->CordPort();
		FVector At(-22.6f, 0, 5.f), Out(-1, 0, 0);
		if (Cast<ARackActor>(A))
		{
			At = FVector(K == EPort::Fiber ? 15.f : -15.f, -36.f, 201.f);
			Out = FVector::UpVector;
		}
		else if (const APCBuildActor* M = Cast<APCBuildActor>(A))
		{
			if (M->IsOpenFrame())
			{
				const FPartDef* D = FCatalog::Find(M->State.Case);
				const float L = 50.f + (D ? D->Extra : 6) * 6.f;
				At = FVector(-L * 0.5f - 0.5f, K == EPort::Ethernet ? -9.f : 9.f, 8.f);
			}
			else if (K == EPort::Ethernet) At = FVector(-22.6f, -6.f, 37.f);
		}
		const FTransform X = A->GetActorTransform();
		return FTransform(FRotationMatrix::MakeFromX(X.TransformVectorNoScale(Out)).ToQuat(), X.TransformPosition(At));
	}

	EPort PropKind(const ATycoonProp* P)
	{
		return (EPort)P->PortKind;
	}

	int32 NumPorts(const ATycoonProp* P)
	{
		return P->Sockets;
	}

	FTransform PropPort(const ATycoonProp* P, int32 i)
	{
		FVector At(2.6f, 0, -0.6f), Out(1, 0, 0);
		if (P->bRackFeed) { At = FVector(-58.f, 0, 248.f); Out = FVector(0, 0, -1); }
		else if (P->PortKind == (uint8)EPort::Fiber) { At = FVector(0, 0, -4.f); Out = FVector(0, 0, -1); }
		else if (P->PortKind == (uint8)EPort::Ethernet)
		{
			At = P->Sockets == 12 ? FVector(6.7f, (i - 5.5f) * 4.6f, -1.5f) : P->Sockets <= 4 ? FVector(2.6f, (i - (P->Sockets - 1) * 0.5f) * 7.6f, -0.6f)
				: P->Sockets > 8 ? FVector(13.4f, -16.8f + (i % 8) * 4.8f, i < 8 ? 1.9f : -2.7f) : FVector(6.1f, -12.95f + i * 3.7f, -3.6f);
		}
		else if (P->bStrip) At = FVector(0.f, (i - 1.35f) * 7.6f, 0.f); // right on top of the cord's own sockets
		else if (P->bPedestal) At = FVector(14.2f, i % 2 ? 5.f : -5.f, i < 2 ? 56.f : 42.f);
		else At = FVector(2.6f, (i - (P->Sockets - 1) * 0.5f) * 7.6f, -0.6f);
		const FTransform X = P->GetActorTransform();
		return FTransform(FRotationMatrix::MakeFromX(X.TransformVectorNoScale(Out)).ToQuat(), X.TransformPosition(At));
	}

	int32 FreePort(UWorld* W, const ATycoonProp* P, const FVector& Near)
	{
		TSet<int32> Taken;
		for (TActorIterator<ACableActor> It(W); It; ++It)
			if (It->To == P && !It->IsActorBeingDestroyed()) Taken.Add(It->Port);
		int32 Best = -1; float BestD = BIG_NUMBER;
		for (int32 i = 0; i < NumPorts(P); i++)
		{
			if (Taken.Contains(i)) continue;
			const float D = FVector::Dist(PropPort(P, i).GetLocation(), Near);
			if (D < BestD) { BestD = D; Best = i; }
		}
		return Best;
	}

	ACableActor* Find(UWorld* W, const AActor* From, EPort K)
	{
		for (TActorIterator<ACableActor> It(W); It; ++It)
			if (It->From == From && It->Kind == K && !It->IsActorBeingDestroyed()) return *It;
		return nullptr;
	}

	void Disconnect(UWorld* W, AActor* A, bool bKeep)
	{
		if (!A) return;
		TArray<ACableActor*> All;
		for (TActorIterator<ACableActor> It(W); It; ++It)
			if (It->From == A && !It->IsActorBeingDestroyed()) All.Add(*It);
		int32 i = 0;
		for (ACableActor* C : All)
		{
			const FPartDef* Def = FCatalog::Find(C->PartId);
			if (bKeep && Def && !TyHeat::IsCord(*Def))
			{
				const ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>();
				FVector At = A->GetActorTransform().TransformPosition(FVector(-48.f - 26.f * i++, Cast<ARackActor>(A) ? -55.f : 18.f, 0));
				At.Z = (GM ? GM->CurRoom().Origin.Z : 0.f) + 0.5f;
				APartActor* Coil = APartActor::Spawn(W, C->PartId, At);
				FTransform Home;
				if (Coil && GM && TyLayout::PutAway(W, GM->CurRoom(), Coil, Home)) Coil->SetActorTransform(Home);
			}
			C->From = nullptr;
			C->To = nullptr;
			C->Destroy();
		}
	}

	ACableActor* Auto(ATycoonGameMode* GM, AActor* A, EPort K, ATycoonProp* Prefer)
	{
		UWorld* W = GM->GetWorld();
		if (!Takes(A, K)) return nullptr;
		if (ACableActor* Old = Find(W, A, K)) return Old;
		const FRoom& R = GM->CurRoom();
		const FVector From = DevicePort(A, K).GetLocation();
		ATycoonProp* Best = nullptr; int32 BestPort = -1; float BestD = BIG_NUMBER;
		auto Try = [&](ATycoonProp* P)
		{
			if (!P || PropKind(P) != K) return;
			if (P->bStrip && P != Prefer) return; // extension cords are for the player to use
			const int32 I = FreePort(W, P, From);
			if (I < 0) return;
			const float D = P == Prefer ? -1.f : FVector::Dist(PropPort(P, I).GetLocation(), From);
			if (D < BestD) { BestD = D; Best = P; BestPort = I; }
		};
		for (ATycoonProp* P : R.Outlets) Try(P);
		for (ATycoonProp* P : R.Net) Try(P);
		if (!Best) return nullptr;
		const FPartDef* Longest = nullptr;
		for (const FPartDef& D : FCatalog::All())
			if (D.Cat == EPartCat::Cable && !TyHeat::IsCord(D) && CableKind(D) == K && (!Longest || D.Extra > Longest->Extra)) Longest = &D;
		if (!Longest) return nullptr;
		ACableActor* C = ACableActor::Spawn(W, Longest->Id, A);
		C->MaxLen = 100000.f;
		C->LayTo(Best, BestPort);
		const float Need = C->LengthTo(PropPort(Best, BestPort).GetLocation());
		// the shortest cable in the catalog that makes the run
		const FPartDef* Pick = Longest;
		for (const FPartDef& D : FCatalog::All())
			if (D.Cat == EPartCat::Cable && !TyHeat::IsCord(D) && CableKind(D) == K && D.Extra * 100.f >= Need && D.Extra < Pick->Extra) Pick = &D;
		if (const ACoolerActor* Fan = Cast<ACoolerActor>(A)) Pick = FCatalog::Find(Fan->CordId());
		C->PartId = Pick->Id;
		C->MaxLen = FMath::Max(Pick->Extra * 100.f, Need + 1.f);
		C->Connect(Best, BestPort);
		return C;
	}

	void AutoAll(ATycoonGameMode* GM, AActor* A)
	{
		for (EPort K : {EPort::Power, EPort::Ethernet, EPort::RackPower, EPort::Fiber})
			if (Takes(A, K)) Auto(GM, A, K);
		GM->SyncCables();
	}
}
