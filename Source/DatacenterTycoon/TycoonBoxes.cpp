#include "TycoonBoxes.h"
#include "TycoonActors.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ACardboardActor::ACardboardActor()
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

ACardboardActor* ACardboardActor::Spawn(UWorld* W, ECardboard Kind, const FVector& Loc, const FRotator& Rot, const FVector& Half, int32 Count, const TArray<FName>& Contents)
{
	const FTransform X(Rot, Loc);
	ACardboardActor* A = W->SpawnActorDeferred<ACardboardActor>(ACardboardActor::StaticClass(), X);
	A->FinishSpawning(X);
	A->Kind = Kind;
	A->Half = Half;
	A->Count = FMath::Clamp(Count, 1, MaxStack);
	A->Contents = Contents;
	A->Rebuild();
	return A;
}

void ACardboardActor::Rebuild()
{
	Vis.Clear();
	Vis.Init(this, Pivot, true);
	const FLinearColor Card(0.46f, 0.33f, 0.19f), Dark(0.34f, 0.235f, 0.125f), Tape(0.78f, 0.66f, 0.4f);
	const float Rough = 0.92f, T = 0.5f;
	FVector E;
	if (Kind == ECardboard::Flat)
	{
		// a flattened box is its four sides folded together
		const float L = FMath::Min(Half.X * 2.f + Half.Y * 2.f, 110.f), Wd = FMath::Min(Half.Z * 2.f + Half.Y, 75.f);
		for (int32 i = 0; i < Count; i++)
		{
			const float Yaw = ((i * 37) % 11 - 5) * 1.2f;
			const FVector At(((i * 53) % 7 - 3) * 0.6f, ((i * 29) % 7 - 3) * 0.6f, i * 1.3f + 0.6f);
			Vis.Box(At, FVector(L, Wd, 1.2f), i % 2 ? Card : Card * 0.9f, 0.f, Rough, 0.f, false, FRotator(0, Yaw, 0));
			Vis.Box(At + FVector(0, 0, 0.62f), FVector(0.4f, Wd, 0.08f), Dark, 0.f, Rough, 0.f, false, FRotator(0, Yaw, 0));
		}
		E = FVector(L * 0.5f, Wd * 0.5f, Count * 0.65f + 0.1f);
	}
	else
	{
		const float X = Half.X, Y = Half.Y, Z = Half.Z;
		if (Kind == ECardboard::Package)
		{
			Vis.Box(FVector(0, 0, Z), Half * 2.f, Card, 0.f, Rough);
			Vis.Box(FVector(0, 0, Z * 2 + 0.08f), FVector(X * 2 + 0.3f, 6.f, 0.16f), Tape, 0.f, 0.5f);
			if (!Kit.IsEmpty())
			{
				// server kits come in white boxes with a steel band, so you can tell them from the rest
				Vis.Box(FVector(0, 0, Z), Half * 2.f + FVector(0.1f), FLinearColor(0.82f, 0.83f, 0.84f), 0.f, 0.6f);
				for (int32 s = -1; s <= 1; s += 2)
				{
					Vis.Box(FVector(s * X * 0.62f, 0, Z), FVector(3.f, Y * 2 + 0.6f, Z * 2 + 0.6f), FLinearColor(0.35f, 0.37f, 0.4f), 0.8f, 0.35f);
					Vis.Box(FVector(0, s * (Y + 0.15f), Z * 1.05f), FVector(X * 0.8f, 0.2f, Z * 0.8f), FLinearColor(0.03f, 0.14f, 0.3f), 0.f, 0.5f);
					for (int32 k = 0; k < 3; k++) Vis.Box(FVector(0, s * (Y + 0.28f), Z * (0.82f + k * 0.23f)), FVector(X * 0.62f, 0.2f, Z * 0.13f), FLinearColor(0.75f, 0.78f, 0.82f), 0.2f, 0.4f);
				}
				E = Half;
				Box->SetBoxExtent(E);
				Box->SetRelativeLocation(FVector(0, 0, E.Z));
				return;
			}
			for (int32 s = -1; s <= 1; s += 2)
			{
				Vis.Box(FVector(s * (X + 0.08f), 0, Z * 1.75f), FVector(0.16f, 6.f, Z * 0.5f), Tape, 0.f, 0.5f);
				Vis.Box(FVector(X * 0.35f, s * (Y + 0.08f), Z * 1.2f), FVector(X * 0.8f, 0.16f, Z * 0.6f), FLinearColor(0.92f, 0.92f, 0.9f), 0.f, 0.5f);
				Vis.Box(FVector(-X * 0.5f, s * (Y + 0.1f), Z * 0.6f), FVector(X * 0.5f, 0.16f, Z * 0.3f), FLinearColor(0.95f, 0.42f, 0.06f), 0.f, 0.5f);
			}
		}
		else
		{
			// open at the top, flaps hanging outwards
			Vis.Box(FVector(0, 0, T * 0.5f), FVector(X * 2, Y * 2, T), Dark, 0.f, Rough);
			const float Flap = FMath::Min(Y, Z) * 0.55f;
			for (int32 s = -1; s <= 1; s += 2)
			{
				Vis.Box(FVector(0, s * (Y - T * 0.5f), Z), FVector(X * 2, T, Z * 2), Card, 0.f, Rough);
				Vis.Box(FVector(s * (X - T * 0.5f), 0, Z), FVector(T, Y * 2, Z * 2), Card * 0.9f, 0.f, Rough);
				Vis.Box(FVector(0, s * (Y + Flap * 0.34f), Z * 2 - Flap * 0.36f), FVector(X * 1.94f, T, Flap), Card * 1.08f, 0.f, Rough, 0.f, false, FRotator(0, 0, -s * 43.f));
				Vis.Box(FVector(s * (X + Flap * 0.34f), 0, Z * 2 - Flap * 0.36f), FVector(T, Y * 1.94f, Flap), Card, 0.f, Rough, 0.f, false, FRotator(s * 43.f, 0, 0));
			}
		}
		E = Half;
	}
	Box->SetBoxExtent(E);
	Box->SetRelativeLocation(FVector(0, 0, E.Z));
}

void ACardboardActor::Flatten()
{
	Kind = ECardboard::Flat;
	Count = 1;
	Contents.Reset();
	TySfx::Play(GetWorld(), TEXT("unbox"));
	Rebuild();
}

namespace TyBox
{
	// Lays the boxes of an order out in stacks. Returns the offset of each one (bottom centre) and the size of the whole lot.
	static FVector Pack(const TArray<FName>& Items, TArray<TPair<FName, FVector>>& Out)
	{
		TArray<FName> Sorted = Items;
		Sorted.RemoveAll([](FName Id) { return FCatalog::Find(Id) == nullptr; });
		Sorted.StableSort([](const FName& A, const FName& B)
		{
			const FVector X = BoxHalfExtent(*FCatalog::Find(A)), Y = BoxHalfExtent(*FCatalog::Find(B));
			return X.X * X.Y > Y.X * Y.Y;
		});
		struct FStack { float X, Y, Top, W, D; };
		TArray<FStack> Stacks;
		float NextX = 0.f, NextY = 0.f, RowDepth = 0.f;
		const float MaxTop = 95.f, RowWidth = 190.f, Gap = 1.5f;
		Out.Reset();
		FVector Size = FVector::ZeroVector;
		for (FName Id : Sorted)
		{
			const FVector H = BoxHalfExtent(*FCatalog::Find(Id));
			FStack* S = Stacks.FindByPredicate([&](const FStack& C) { return C.W >= H.X && C.D >= H.Y && C.Top + H.Z * 2 <= MaxTop; });
			if (!S)
			{
				if (NextX > 0.f && NextX + H.X * 2 > RowWidth) { NextX = 0.f; NextY += RowDepth + Gap; RowDepth = 0.f; }
				Stacks.Add({NextX + (float)H.X, NextY + (float)H.Y, 0.f, (float)H.X, (float)H.Y});
				NextX += H.X * 2 + Gap;
				RowDepth = FMath::Max(RowDepth, (float)H.Y * 2);
				S = &Stacks.Last();
			}
			Out.Add({Id, FVector(S->X, S->Y, S->Top)});
			S->Top += H.Z * 2 + 0.2f;
			S->W = H.X; S->D = H.Y; // the next box up has to sit on this one
			Size = Size.ComponentMax(FVector(S->X + H.X, S->Y + H.Y, S->Top));
		}
		for (auto& P : Out) P.Value -= FVector(Size.X * 0.5f, Size.Y * 0.5f, 0);
		return Size;
	}

	FVector PackageHalf(const TArray<FName>& Items)
	{
		float Volume = 0.f;
		FVector Biggest(14.f, 11.f, 8.f);
		for (FName Id : Items)
			if (const FPartDef* D = FCatalog::Find(Id))
			{
				const FVector H = BoxHalfExtent(*D);
				Volume += H.X * H.Y * H.Z * 8.f;
				Biggest = Biggest.ComponentMax(H);
			}
		const float Side = FMath::Pow(Volume * 1.35f, 1.f / 3.f) * 0.5f;
		return FVector(FMath::Clamp(FMath::Max(Side * 1.2f, (float)Biggest.X + 2.f), 20.f, 62.f),
			FMath::Clamp(FMath::Max(Side, (float)Biggest.Y + 2.f), 16.f, 50.f),
			FMath::Clamp(FMath::Max(Side * 0.85f, (float)Biggest.Z + 2.f), 14.f, 48.f));
	}

	FVector RestingPlace(UWorld* W, const FVector& Spot, const FVector& Half, float Yaw)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(BoxRest), false);
		for (TActorIterator<APawn> It(W); It; ++It) Q.AddIgnoredActor(*It);
		const FVector Shape(FMath::Max(1.f, (float)Half.X - 1.f), FMath::Max(1.f, (float)Half.Y - 1.f), 0.5f);
		FHitResult H;
		if (W->SweepSingleByChannel(H, Spot + FVector(0, 0, 210.f), Spot - FVector(0, 0, 400.f), FRotator(0, Yaw, 0).Quaternion(), ECC_Visibility, FCollisionShape::MakeBox(Shape), Q) && !H.bStartPenetrating)
			return FVector(Spot.X, Spot.Y, H.Location.Z - Shape.Z + 0.2f);
		return Spot;
	}

	void Open(ACardboardActor* Package)
	{
		if (!Package || Package->Kind != ECardboard::Package) return;
		UWorld* W = Package->GetWorld();
		const FVector At = Package->GetActorLocation();
		const FRotator Rot = Package->GetActorRotation();
		TArray<TPair<FName, FVector>> Layout;
		Pack(Package->Contents, Layout);
		TySfx::Play(W, TEXT("unbox"));
		Package->SetActorEnableCollision(false);
		for (const auto& P : Layout)
			APartActor::Spawn(W, P.Key, At + Rot.RotateVector(P.Value) + FVector(0, 0, 0.3f), Rot, true);
		// the empty carton is set down beside the stacks
		float Edge = Package->Half.X;
		for (const auto& P : Layout) Edge = FMath::Max(Edge, (float)(P.Value.X + BoxHalfExtent(*FCatalog::Find(P.Key)).X));
		FVector Beside = At + Rot.RotateVector(FVector(0, -(Package->Half.Y + 75.f), 0));
		Package->Kind = ECardboard::Empty;
		Package->Contents.Reset();
		Package->Rebuild();
		Package->SetActorLocation(RestingPlace(W, Beside, Package->Half, Rot.Yaw));
		Package->SetActorEnableCollision(true);
	}

	void Settle(UWorld* W, float DT)
	{
		static TMap<TWeakObjectPtr<AActor>, float> Falling;
		static float Scan = 0.f;
		const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController());
		auto Busy = [PC](AActor* A)
		{
			if (A->IsActorBeingDestroyed() || A->IsHidden() || A->GetAttachParentActor() || !A->GetActorEnableCollision()) return true;
			if (!PC) return false;
			if (A == PC->Held || A == PC->Ghost) return true;
			for (const FTween& T : PC->Tweens) if (T.A.Get() == A) return true;
			return false;
		};
		auto Gap = [W](AActor* A, const UBoxComponent* B)
		{
			const FVector E = B->GetUnscaledBoxExtent();
			const FVector Shape(FMath::Max(0.5f, (float)E.X - 1.f), FMath::Max(0.5f, (float)E.Y - 1.f), 0.3f);
			const FVector From = A->GetActorLocation() + FVector(0, 0, 2.f);
			FCollisionQueryParams Q(SCENE_QUERY_STAT(BoxSettle), false, A);
			for (TActorIterator<APawn> It(W); It; ++It) Q.AddIgnoredActor(*It);
			FHitResult H;
			if (!W->SweepSingleByChannel(H, From, From - FVector(0, 0, 400.f), A->GetActorQuat(), ECC_Visibility, FCollisionShape::MakeBox(Shape), Q)) return 0.f;
			if (H.bStartPenetrating) return 0.f;
			return FMath::Max(0.f, (float)(A->GetActorLocation().Z - (H.Location.Z - Shape.Z)));
		};
		auto BoxOf = [](AActor* A) -> const UBoxComponent*
		{
			if (APartActor* P = Cast<APartActor>(A)) return P->Box;
			if (ACardboardActor* C = Cast<ACardboardActor>(A)) return C->Box;
			return nullptr;
		};
		// Is there anything right below? A short look is enough, and a few things a frame: sweeping the whole room for every loose
		// part took most of the frame in a full datacenter.
		auto Stands = [W](AActor* A, const UBoxComponent* B)
		{
			const FVector E = B->GetUnscaledBoxExtent();
			const FVector Shape(FMath::Max(0.5f, (float)E.X - 1.f), FMath::Max(0.5f, (float)E.Y - 1.f), 0.3f);
			const FVector From = A->GetActorLocation() + FVector(0, 0, 2.f);
			FCollisionQueryParams Q(SCENE_QUERY_STAT(BoxStands), false, A);
			return W->SweepTestByChannel(From, From - FVector(0, 0, 3.3f), A->GetActorQuat(), ECC_Visibility, FCollisionShape::MakeBox(Shape), Q);
		};
		static TArray<TWeakObjectPtr<AActor>> Look;
		static int32 Next = 0;
		Scan -= DT;
		if (Next >= Look.Num() && Scan <= 0.f)
		{
			Scan = 0.15f;
			Next = 0;
			Look.Reset();
			for (TActorIterator<APartActor> It(W); It; ++It) Look.Add(*It);
			for (TActorIterator<ACardboardActor> It(W); It; ++It) Look.Add(*It);
		}
		for (int32 n = 0; n < 24 && Next < Look.Num(); n++, Next++)
		{
			AActor* A = Look[Next].Get();
			if (!A || A->GetWorld() != W || Falling.Contains(A) || Busy(A)) continue;
			const UBoxComponent* B = BoxOf(A);
			if (B && !Stands(A, B) && Gap(A, B) > 1.2f) Falling.Add(A, 0.f);
		}
		for (auto It = Falling.CreateIterator(); It; ++It)
		{
			AActor* A = It.Key().Get();
			const UBoxComponent* B = A ? BoxOf(A) : nullptr;
			if (!A || !B || A->GetWorld() != W || Busy(A)) { It.RemoveCurrent(); continue; }
			It.Value() += 980.f * DT;
			const float Left = Gap(A, B), Drop = It.Value() * DT;
			if (Drop >= Left - 0.2f)
			{
				A->AddActorWorldOffset(FVector(0, 0, -FMath::Max(0.f, Left - 0.2f)));
				It.RemoveCurrent();
			}
			else A->AddActorWorldOffset(FVector(0, 0, -Drop));
		}
	}
}
