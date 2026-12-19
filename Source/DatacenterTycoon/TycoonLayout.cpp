#include "TycoonLayout.h"
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "TycoonActors.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace TyLayout
{
	// Is there room for a box of this size standing at Loc?
	static bool Fits(UWorld* W, const FVector& Loc, const FRotator& Rot, const FVector& H, const AActor* A, const AActor* B = nullptr)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(LayoutFit), false);
		if (A) Q.AddIgnoredActor(A);
		if (B) Q.AddIgnoredActor(B);
		for (TActorIterator<APawn> It(W); It; ++It) Q.AddIgnoredActor(*It);
		const FVector Shrunk(FMath::Max(0.5f, (float)H.X - 1.f), FMath::Max(0.5f, (float)H.Y - 1.f), FMath::Max(0.3f, (float)H.Z - 0.8f));
		return !W->OverlapBlockingTestByChannel(Loc + FVector(0, 0, H.Z + 0.6f), Rot.Quaternion(), ECC_Visibility, FCollisionShape::MakeBox(Shrunk), Q);
	}

	bool RoomFor(UWorld* W, const FVector& Loc, const FRotator& Rot, const FVector& Half, const AActor* Ignore)
	{
		return Fits(W, Loc, Rot, Half, Ignore);
	}

	// Where the places on a level are, for something this wide (half width).
	static int32 Places(const FLevel& L, float Along, float& First, float& Step)
	{
		if (L.Slots > 0 && Along * 2 < L.Len / L.Slots)
		{
			Step = L.Len / L.Slots;
			First = Step * 0.5f;
			return L.Slots;
		}
		Step = Along * 2 + 7.f;
		// a workbench has one place to work, in the middle
		const int32 N = L.Kind == ELevel::Bench || L.Slots > 0 ? 1 : FMath::FloorToInt((L.Len - Along * 2) / Step) + 1;
		First = (L.Len - (N - 1) * Step) * 0.5f;
		return N;
	}

	void AddLevel(FRoom& R, ELevel Kind, const FVector& A, const FVector& Dir, const FVector& Out, float Len, float Depth, float Clear)
	{
		FLevel L;
		L.Kind = Kind; L.A = A; L.Dir = Dir; L.Out = Out; L.Len = Len; L.Depth = Depth; L.Clear = Clear;
		R.Levels.Add(L);
	}

	void CoolingSpot(FRoom& R, FPrimBatch& B, const FVector& At, const FVector& Out)
	{
		const FVector Dir(-Out.Y, Out.X, 0);
		AddLevel(R, ELevel::Cooling, At - Dir * 60.f + FVector(0, 0, 0.5f), Dir, Out, 120.f, 86.f, 190.f);
	}

	void Storage(FRoom& R, FPrimBatch& B, ARoomActor* Owner, const FVector& At, const FVector& Out, bool bMetal)
	{
		const FVector Dir(-Out.Y, Out.X, 0);
		const float W = 270.f, D = 52.f;
		const float Decks[] = {6.f, 64.f, 110.f, 150.f, 190.f};
		const FLinearColor Post = bMetal ? FLinearColor(0.9f, 0.91f, 0.93f) : FLinearColor(0.03f, 0.09f, 0.32f);
		const FLinearColor Deck = bMetal ? FLinearColor(0.6f, 0.62f, 0.66f) : FLinearColor(0.5f, 0.36f, 0.2f);
		const FLinearColor Lip = bMetal ? FLinearColor(0.97f, 0.99f, 1.f) : FLinearColor(0.9f, 0.36f, 0.03f);
		auto Size = [&](float Along, float Across, float Up) { return FMath::Abs(Dir.X) > 0.5f ? FVector(Along, Across, Up) : FVector(Across, Along, Up); };
		for (int32 a = -1; a <= 1; a += 2)
			for (int32 o = -1; o <= 1; o += 2)
				B.Box(At + Dir * a * (W * 0.5f + 2.5f) + Out * o * (D * 0.5f - 2.5f) + FVector(0, 0, 116), Size(5, 5, 232), Post, 0.4f, 0.6f, 0.f, true);
		for (float Z : Decks)
		{
			if (!bMetal)
			{
				B.AddMesh(TEXT("/Game/Props/SM_P_ShelfBoard.SM_P_ShelfBoard"), FTransform(Dir.Rotation(), At + FVector(0, 0, Z - 2)), TMap<FName, FLinearColor>());
				B.Solid(At + FVector(0, 0, Z - 2), Size(W, D, 4));
			}
			else B.Box(At + FVector(0, 0, Z - 2), Size(W, D, 4), Deck, bMetal ? 0.85f : 0.f, bMetal ? 0.32f : 0.8f, 0.f, true);
			B.Box(At + Out * (D * 0.5f + 0.6f) + FVector(0, 0, Z - 3.5f), Size(W, 1.2f, bMetal ? 2.f : 7.f), Lip, 0.2f, 0.5f, bMetal ? 2.5f : 0.f);
		}
		// a box for every kind and length of cable, labelled on the front, on the third shelf up
		const int32 Bins = bMetal ? 16 : 8;
		{
			const float Z = Decks[2], BW = W / Bins, BD = D - 3.f, Front = 13.f, Back = 17.f;
			const FLinearColor Tray = bMetal ? FLinearColor(0.82f, 0.84f, 0.87f) : FLinearColor(0.05f, 0.055f, 0.065f);
			const FLinearColor Ink = bMetal ? FLinearColor(0.03f, 0.03f, 0.04f) : FLinearColor::White;
			static const TCHAR* Short[] = {TEXT("POWER"), TEXT("INTERNET"), TEXT("RACK POWER"), TEXT("FIBER")};
			static const int32 Meters[] = {3, 5, 10, 30};
			const FLinearColor Stripe[] = {FLinearColor(1.f, 0.5f, 0.03f), FLinearColor(0.05f, 0.35f, 1.f), FLinearColor(0.9f, 0.05f, 0.03f), FLinearColor(1.f, 0.85f, 0.05f)};
			for (int32 i = 0; i < Bins; i++)
			{
				const FVector Mid = At + Dir * ((i + 0.5f) * BW - W * 0.5f) + FVector(0, 0, Z);
				const float In = BW - 1.f;
				B.Box(Mid + FVector(0, 0, 0.2f), Size(In, BD, 0.4f), Tray, 0.f, 0.6f);
				for (int32 s = -1; s <= 1; s += 2)
					B.Box(Mid + Dir * s * (In * 0.5f - 0.35f) + FVector(0, 0, Front * 0.5f), Size(0.7f, BD, Front), Tray, 0.f, 0.6f, 0.f, true);
				B.Box(Mid - Out * (BD * 0.5f - 0.35f) + FVector(0, 0, Back * 0.5f), Size(In, 0.7f, Back), Tray, 0.f, 0.6f, 0.f, true);
				B.Box(Mid + Out * (BD * 0.5f - 0.35f) + FVector(0, 0, Front * 0.5f), Size(In, 0.7f, Front), Tray, 0.f, 0.6f, 0.f, true);
				B.Box(Mid + Out * (BD * 0.5f + 0.15f) + FVector(0, 0, Front - 1.3f), Size(In - 1.f, 0.3f, 1.6f), Stripe[i / 4], 0.f, 0.5f);
				if (!Owner) continue;
				for (int32 Line = 0; Line < 2; Line++)
				{
					UTextRenderComponent* T = NewObject<UTextRenderComponent>(Owner);
					T->SetupAttachment(Owner->GetRootComponent());
					T->SetMobility(EComponentMobility::Movable);
					const FString Text = Line ? FString::Printf(TEXT("%d m"), Meters[i % 4]) : FString(Short[i / 4]);
					T->SetText(FText::FromString(Text));
					T->SetHorizontalAlignment(EHTA_Center);
					T->SetVerticalAlignment(EVRTA_TextCenter);
					T->SetWorldSize(Line ? 6.f : FMath::Min(3.6f, (In - 2.f) * 1.7f / Text.Len()));
					T->SetTextRenderColor(Ink.ToFColor(true));
					T->RegisterComponent();
					T->SetWorldLocationAndRotation(Mid + Out * (BD * 0.5f + 0.25f) + FVector(0, 0, Line ? 3.6f : 8.6f), Out.Rotation());
				}
			}
		}
		// where each kind of part puts itself; nothing is written on the shelves
		struct FBay { int32 Deck; float From, To; uint32 Cats; };
		const FBay Bays[] = {
			{0, 0.00f, 1.00f, Bit(EPartCat::Case)},
			{1, 0.00f, 0.62f, Bit(EPartCat::GPU)},
			{1, 0.62f, 1.00f, Bit(EPartCat::PSU)},
			{2, 0.00f, 1.00f, Bit(EPartCat::Cable)},
			{3, 0.00f, 0.38f, Bit(EPartCat::Motherboard)},
			{3, 0.38f, 0.74f, Bit(EPartCat::CPU) | Bit(EPartCat::Cooler)},
			{3, 0.74f, 1.00f, Bit(EPartCat::RAM) | Bit(EPartCat::Storage)},
			{4, 0.00f, 1.00f, Bit(EPartCat::Rack)},
		};
		for (const FBay& Bay : Bays)
		{
			FLevel L;
			L.Kind = ELevel::Store;
			L.Dir = Dir; L.Out = Out;
			L.A = At + Dir * (Bay.From - 0.5f) * W + FVector(0, 0, Decks[Bay.Deck] + 0.3f);
			L.Len = (Bay.To - Bay.From) * W;
			L.Depth = D;
			L.Clear = Bay.Deck < 4 ? Decks[Bay.Deck + 1] - Decks[Bay.Deck] - 4.5f : 42.f;
			L.Cats = Bay.Cats;
			if (Bay.Cats == Bit(EPartCat::Cable)) L.Bins = Bins;
			R.Levels.Add(L);
		}
	}

	bool Storable(FName Id)
	{
		const FPartDef* D = FCatalog::Find(Id);
		if (!D || D->Cat == EPartCat::Cooling) return false;
		if (D->Cat == EPartCat::Rack) return D->Tag3 == TEXT("Switch");
		return true;
	}

	bool PutAway(UWorld* W, const FRoom& R, APartActor* P, FTransform& Out)
	{
		const FPartDef* D = FCatalog::Find(P->PartId);
		if (!D || !Storable(P->PartId)) return false;
		const FVector H = P->Box->GetUnscaledBoxExtent();
		if (D->Cat == EPartCat::Cable)
		{
			// its own box, standing on edge one behind the other
			for (const FLevel& L : R.Levels)
			{
				if (L.Kind != ELevel::Store || L.Bins == 0) continue;
				static const TCHAR* Kinds[] = {TEXT("Power"), TEXT("Ethernet"), TEXT("RackPower"), TEXT("Fiber")};
				int32 Kind = 0;
				for (int32 k = 0; k < 4; k++) if (D->Tag1 == Kinds[k]) Kind = k;
				const int32 Slot = Kind * 4 + (D->Extra <= 3 ? 0 : D->Extra <= 6 ? 1 : D->Extra <= 15 ? 2 : 3);
				if (Slot >= L.Bins) continue;
				const float BW = L.Len / L.Bins;
				const FVector Mid = L.A + L.Dir * ((Slot + 0.5f) * BW);
				int32 In = 0;
				for (TActorIterator<APartActor> It(W); It; ++It)
					if (*It != P && !It->IsActorBeingDestroyed() && !It->GetAttachParentActor() && It->PartId == P->PartId
						&& FMath::Abs(FVector::DotProduct(It->GetActorLocation() - Mid, L.Dir)) < BW * 0.5f && FVector::Dist2D(It->GetActorLocation(), Mid) < L.Depth * 0.6f) In++;
				if (In >= MaxCoils) return false; // the box is full
				FVector Axis, Centre = Mid + FVector(0, 0, 12.2f);
				if (BW > 25.f)
				{
					Axis = L.Out;
					Centre += L.Out * (L.Depth * 0.5f - 7.f - FMath::Min(In, 5) * 6.6f);
				}
				else
				{
					// narrow boxes take them edge-on, two across
					Axis = L.Dir;
					Centre += L.Dir * ((In % 2 ? 1.f : -1.f) * 3.6f) + L.Out * (L.Depth * 0.5f - 14.f - FMath::Min(In / 2, 1) * 23.f);
				}
				Out = FTransform(FRotationMatrix::MakeFromZX(Axis, FVector::UpVector).ToQuat(), Centre - Axis * 3.f);
				return true;
			}
		}
		// its own shelf first, then "other", then anywhere there is room
		for (int32 Pass = 0; Pass < 3; Pass++)
			for (const FLevel& L : R.Levels)
			{
				if (L.Kind != ELevel::Store || L.Cats == Bit(EPartCat::Cable)) continue;
				const bool bOwn = (L.Cats & Bit(D->Cat)) != 0;
				if (Pass == 0 ? !bOwn : Pass == 1 ? !(L.Cats & Bit(EPartCat::Rack)) : bOwn) continue;
				// long side along the shelf when it fits that way
				const bool bTurn = H.X * 2 > L.Len - 4.f;
				const float Yaw = L.Dir.Rotation().Yaw + (bTurn ? 90.f : 0.f);
				const float Along = bTurn ? H.Y : H.X, Across = bTurn ? H.X : H.Y;
				const float Room = FMath::Max(0.f, L.Depth * 0.5f - Across);
				for (float Z = 0.f; Z + H.Z * 2 <= L.Clear + 1.f; Z += H.Z * 2 + 0.6f)
					for (float Back : {-Room, Room})
						for (float S = Along + 2.f; S + Along <= L.Len - 1.f; S += 3.f)
						{
							const FVector At = L.A + L.Dir * S + L.Out * Back + FVector(0, 0, Z);
							if (Z > 0.f && Fits(W, At - FVector(0, 0, H.Z * 2 + 0.6f), FRotator(0, Yaw, 0), H, P)) continue; // nothing to stack on
							if (!Fits(W, At, FRotator(0, Yaw, 0), H, P)) continue;
							Out = FTransform(FRotator(0, Yaw, 0), At);
							return true;
						}
			}
		return false;
	}

	APartActor* CableAt(UWorld* W, const FRoom& R, const FVector& Point)
	{
		for (const FLevel& L : R.Levels)
		{
			if (L.Kind != ELevel::Store || L.Bins == 0) continue;
			const FVector Rel = Point - L.A;
			const float Along = FVector::DotProduct(Rel, L.Dir), Across = FVector::DotProduct(Rel, L.Out);
			if (Along < 0.f || Along > L.Len || FMath::Abs(Across) > L.Depth * 0.5f + 4.f || Rel.Z < -5.f || Rel.Z > 27.f) continue;
			const float BW = L.Len / L.Bins;
			const float Mid = (FMath::FloorToFloat(Along / BW) + 0.5f) * BW;
			APartActor* Best = nullptr;
			float Front = -1e9f;
			for (TActorIterator<APartActor> It(W); It; ++It)
			{
				const FPartDef* D = FCatalog::Find(It->PartId);
				if (!D || D->Cat != EPartCat::Cable || It->IsActorBeingDestroyed() || It->GetAttachParentActor() || It->IsHidden()) continue;
				const FVector Q = It->GetActorLocation() - L.A;
				const float A2 = FVector::DotProduct(Q, L.Dir), C2 = FVector::DotProduct(Q, L.Out);
				if (FMath::Abs(A2 - Mid) > BW * 0.5f || FMath::Abs(C2) > L.Depth * 0.5f || Q.Z < -2.f || Q.Z > 30.f) continue;
				if (C2 > Front) { Front = C2; Best = *It; }
			}
			return Best;
		}
		return nullptr;
	}

	int32 Unpack(ATycoonGameMode* GM, ACardboardActor* Package, bool bOnly)
	{
		UWorld* W = GM->GetWorld();
		ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(W->GetFirstPlayerController());
		TArray<ACardboardActor*> All;
		if (Package) All.Add(Package);
		for (TActorIterator<ACardboardActor> It(W); It; ++It)
			if (!bOnly && !(Package && !Package->Kit.IsEmpty()) && *It != Package && It->Kit.IsEmpty() && It->Kind == ECardboard::Package && !It->GetAttachParentActor() && !It->IsActorBeingDestroyed()) All.Add(*It);
		int32 N = 0, Big = 0;
		for (ACardboardActor* K : All)
		{
			if (K->Kind != ECardboard::Package) continue;
			const FVector From = K->GetActorLocation();
			K->SetActorEnableCollision(false);
			TSet<FName> Full;
			for (FName Id : K->Contents)
			{
				if (!FCatalog::Find(Id)) continue;
				N++;
				if (!Full.Contains(Id) && GM->PlaceGoods(Id, From, N)) continue;
				Full.Add(Id);
				GM->ToTruck(Id, 1);
				Big++;
			}
			K->Contents.Reset();
			K->Destroy();
		}
		if (N > 0)
		{
			TySfx::Play(W, TEXT("unbox"));
			GM->bUnboxed = true;
			GM->Notify(Big == 0 ? FString(TEXT("Unpacked.")) : FString::Printf(TEXT("There is no more room. %d thing%s in the truck until there is."), Big, Big == 1 ? TEXT(" waits") : TEXT("s wait")));
		}
		return N;
	}

	static bool Takes(const FLevel& L, AActor* Held, const FPartDef* D)
	{
		if (Held->IsA<APCBuildActor>() || (D && D->Cat == EPartCat::Case)) return L.Kind == ELevel::Machine || L.Kind == ELevel::Bench;
		if (D && D->Cat == EPartCat::Cooling && D->Tag1 != TEXT("AC") && D->Tag1 != TEXT("WinFan") && D->Tag1 != TEXT("Strip")) return L.Kind == ELevel::Cooling;
		return false;
	}

	// The first free place on a level, counting outwards from Want.
	static bool PlaceOn(UWorld* W, const FLevel& L, const FVector& H, bool bSideOut, bool bCooler, float Want, const AActor* A, const AActor* B, FVector& Loc, FRotator& Rot)
	{
		float Yaw = L.Out.Rotation().Yaw;
		// on a workbench every case turns its opening towards you
		const bool bBench = L.Kind == ELevel::Bench;
		bSideOut |= bBench;
		if (bSideOut || bCooler) Yaw -= 90.f; // open rigs show their long side; a fan's own front is added when it is set up
		const float Along = bSideOut ? H.X : H.Y;
		if (Along * 2 > L.Len || H.Z * 2 > L.Clear) return false;
		float First, Step;
		const int32 N = Places(L, Along, First, Step);
		const int32 Mid = FMath::Clamp(FMath::RoundToInt((Want - First) / Step), 0, N - 1);
		for (int32 k = 0; k < N * 2; k++)
		{
			const int32 i = Mid + (k % 2 ? (k + 1) / 2 : -k / 2);
			if (i < 0 || i >= N) continue;
			const FVector At = L.A + L.Dir * (First + i * Step) + FVector(0, 0, 0.3f);
			if (!Fits(W, At, FRotator(0, Yaw, 0), H, A, B)) continue;
			Loc = At;
			Rot = FRotator(0, Yaw, 0);
			return true;
		}
		return false;
	}

	void Spots(UWorld* W, const FRoom& R, AActor* Held, AActor* Ghost, TArray<FTransform>& Out, FVector2D& Half)
	{
		Out.Reset();
		if (!Held || !Ghost) return;
		const APartActor* HP = Cast<APartActor>(Held);
		const FPartDef* D = HP ? FCatalog::Find(HP->PartId) : nullptr;
		FVector H(10);
		bool bSide = false;
		if (const APartActor* G = Cast<APartActor>(Ghost)) H = G->Box->GetUnscaledBoxExtent();
		else if (const APCBuildActor* GB = Cast<APCBuildActor>(Ghost)) H = GB->Box->GetUnscaledBoxExtent();
		if (const APCBuildActor* HB = Cast<APCBuildActor>(Held)) bSide = HB->IsOpenFrame();
		else if (D && D->Cat == EPartCat::Case) bSide = D->Tag3 == TEXT("Open");
		Half = FVector2D(H.X, H.Y);
		for (const FLevel& L : R.Levels)
		{
			if (!Takes(L, Held, D)) continue;
			const bool bCooler = L.Kind == ELevel::Cooling;
			const bool bBench = L.Kind == ELevel::Bench;
			const float Yaw = L.Out.Rotation().Yaw - (bSide || bBench || bCooler ? 90.f : 0.f);
			const float Along = bSide || bBench ? H.X : H.Y;
			if (Along * 2 > L.Len || H.Z * 2 > L.Clear) continue;
			float First, Step;
			const int32 N = Places(L, Along, First, Step);
			for (int32 i = 0; i < N; i++)
			{
				const FVector At = L.A + L.Dir * (First + i * Step) + FVector(0, 0, 0.3f);
				if (Fits(W, At, FRotator(0, Yaw, 0), H, Held, Ghost)) Out.Add(FTransform(FRotator(0, Yaw, 0), At));
			}
		}
	}

	bool Snap(UWorld* W, const FRoom& R, AActor* Held, AActor* Ghost, const FHitResult& Aim, FVector& Loc, FRotator& Rot)
	{
		if (!Aim.bBlockingHit || !Held) return false;
		const APartActor* HP = Cast<APartActor>(Held);
		const FPartDef* D = HP ? FCatalog::Find(HP->PartId) : nullptr;
		FVector H(10);
		bool bSide = false;
		if (const APartActor* G = Cast<APartActor>(Ghost)) H = G->Box->GetUnscaledBoxExtent();
		else if (const APCBuildActor* GB = Cast<APCBuildActor>(Ghost)) H = GB->Box->GetUnscaledBoxExtent();
		if (const APCBuildActor* HB = Cast<APCBuildActor>(Held)) bSide = HB->IsOpenFrame();
		else if (D && D->Cat == EPartCat::Case) bSide = D->Tag3 == TEXT("Open");
		const FLevel* Best = nullptr;
		float BestScore = 1e9f, BestAlong = 0.f;
		for (const FLevel& L : R.Levels)
		{
			if (!Takes(L, Held, D)) continue;
			const FVector P = Aim.ImpactPoint - L.A;
			const float Along = FVector::DotProduct(P, L.Dir), Across = FVector::DotProduct(P, L.Out), Up = P.Z;
			if (Along < -25.f || Along > L.Len + 25.f || FMath::Abs(Across) > L.Depth * 0.5f + 45.f || Up < -14.f || Up > L.Clear + 8.f) continue;
			const float Score = FMath::Abs(Up) + FMath::Abs(Across) * 0.2f;
			if (Score < BestScore) { BestScore = Score; Best = &L; BestAlong = Along; }
		}
		return Best && PlaceOn(W, *Best, H, bSide, Best->Kind == ELevel::Cooling, BestAlong, Held, Ghost, Loc, Rot);
	}

	bool FreeMachineSpot(UWorld* W, const FRoom& R, APCBuildActor* M, FVector& Loc, FRotator& Rot)
	{
		for (const FLevel& L : R.Levels)
			if (L.Kind == ELevel::Machine && PlaceOn(W, L, M->Box->GetUnscaledBoxExtent(), M->IsOpenFrame(), false, 0.f, M, nullptr, Loc, Rot)) return true;
		return false;
	}
}
