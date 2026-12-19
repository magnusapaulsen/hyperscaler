// Held items, placement preview and part fitting.
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonGame.h"
#include "TycoonHeat.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/OverlapResult.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"

static float Ease(float T)
{
	T = FMath::Clamp(T, 0.f, 1.f);
	return T * T * (3.f - 2.f * T);
}

// ---------------------------------------------------------------- tweens + held item

void ATycoonPlayerController::TickTweens(float DT)
{
	for (int32 i = Tweens.Num() - 1; i >= 0; i--)
	{
		FTween& W = Tweens[i];
		AActor* A = W.A.Get();
		if (!A) { Tweens.RemoveAt(i); continue; }
		W.T = FMath::Min(1.f, W.T + DT / W.Dur);
		const float K = Ease(W.T);
		FTransform X;
		X.Blend(W.From, W.To, K);
		X.AddToTranslation(FVector(0, 0, FMath::Sin(K * PI) * 14.f));
		A->SetActorTransform(X);
		if (W.T >= 1.f)
		{
			TFunction<void()> Done = MoveTemp(W.Done);
			A->SetActorTransform(W.To);
			A->SetActorEnableCollision(true);
			Tweens.RemoveAt(i);
			if (Done) Done();
		}
	}
}

void ATycoonPlayerController::TickHeld(float DT)
{
	if (!Held) return;
	float Scale = 1.f;
	FVector Pos(58, 25, -23);
	FRotator Rot(12, 150, 0);
	FVector H(10);
	if (APartActor* P = Cast<APartActor>(Held)) H = P->Box->GetUnscaledBoxExtent();
	else if (APCBuildActor* B = Cast<APCBuildActor>(Held)) { H = B->Box->GetUnscaledBoxExtent(); Rot = FRotator(5, 205, 0); }
	else if (ACardboardActor* K = Cast<ACardboardActor>(Held)) { H = K->Box->GetUnscaledBoxExtent(); Rot = FRotator(8, 100, 0); }
	Scale = FMath::Min(1.f, 10.5f / FMath::Max(1.f, (float)H.GetMax()));
	Pos.Z -= H.Z * Scale * 0.6f;
	// gentle bob, stronger while walking
	const float T = GetWorld()->GetTimeSeconds();
	const float Speed = GetPawn()->GetVelocity().Size2D() / 260.f;
	Pos.Z += FMath::Sin(T * 3.f) * (0.25f + Speed * 0.9f);
	Pos.Y += FMath::Cos(T * 1.6f) * (0.15f + Speed * 0.6f);
	HoldT = FMath::Min(1.f, HoldT + DT / 0.3f);
	FTransform To(Rot, Pos, FVector(Scale)), X;
	X.Blend(HoldFrom, To, Ease(HoldT));
	Held->SetActorRelativeTransform(X);
}

// ---------------------------------------------------------------- placement preview

void ATycoonPlayerController::KillGhost()
{
	if (Ghost) Ghost->Destroy();
	Ghost = nullptr;
	GhostFor = nullptr;
}

void ATycoonPlayerController::TickSpots()
{
	UWorld* W = GetWorld();
	ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>();
	if (!Held || !Ghost || !GM || Build.bActive() || bUIOpen)
	{
		if (SpotMark) SpotMark->SetActorHiddenInGame(true);
		SpotFor = nullptr;
		SpotCount = 0;
		return;
	}
	const double Now = W->GetTimeSeconds();
	if (SpotFor.Get() == Held && Now < SpotNext) return;
	SpotFor = Held;
	SpotNext = Now + 0.4;
	TArray<FTransform> Free;
	FVector2D Half(10, 10);
	TyLayout::Spots(W, GM->CurRoom(), Held, Ghost, Free, Half);
	if (!SpotMark)
	{
		SpotMark = W->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(SpotMark);
		Root->SetMobility(EComponentMobility::Movable);
		SpotMark->SetRootComponent(Root);
		Root->RegisterComponent();
	}
	SpotVis.Clear();
	SpotVis.Init(SpotMark, SpotMark->GetRootComponent(), true);
	const FLinearColor Col(0.1f, 1.f, 0.35f);
	const float T = 0.9f, X = Half.X + 1.5f, Y = Half.Y + 1.5f;
	for (const FTransform& S : Free)
	{
		const FRotator R = S.Rotator();
		for (int32 s = -1; s <= 1; s += 2)
		{
			SpotVis.Box(S.TransformPosition(FVector(s * X, 0, 0.3f)), FVector(T, Y * 2 + T, 0.5f), Col, 0.f, 0.4f, 4.f, false, R);
			SpotVis.Box(S.TransformPosition(FVector(0, s * Y, 0.3f)), FVector(X * 2 + T, T, 0.5f), Col, 0.f, 0.4f, 4.f, false, R);
		}
	}
	SpotCount = Free.Num();
	SpotMark->SetActorHiddenInGame(Free.Num() == 0);
}

void ATycoonPlayerController::TickGhost()
{
	if (!Held || Build.bActive() || bUIOpen) { KillGhost(); bGhostOk = false; TickSpots(); return; }
	UWorld* W = GetWorld();
	if (GhostFor != Held || !Ghost)
	{
		KillGhost();
		if (APartActor* P = Cast<APartActor>(Held)) Ghost = APartActor::Spawn(W, P->PartId, FVector(0, 0, -100000), FRotator::ZeroRotator, P->bBoxed);
		else if (APCBuildActor* B = Cast<APCBuildActor>(Held))
		{
			APCBuildActor* G = APCBuildActor::Spawn(W, B->State.Case, FVector(0, 0, -100000));
			G->State = B->State;
			G->Rebuild();
			Ghost = G;
		}
		if (!Ghost) return;
		GhostFor = Held;
		GhostYaw = 0.f;
		Ghost->SetActorEnableCollision(false);
	}
	TickSpots();
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) GhostYaw += 15.f;
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) GhostYaw -= 15.f;

	FVector L; FRotator R;
	GetPlayerViewPoint(L, R);
	const bool bFlat = FocusHit.bBlockingHit && FocusHit.Normal.Z >= 0.7f
		&& !(Focus && (Cast<APartActor>(Focus) || Cast<APCBuildActor>(Focus)));
	APartActor* HP = Cast<APartActor>(Held);
	const APCBuildActor* AimB = Cast<APCBuildActor>(Focus);
	const bool bInstallAim = (HP && !HP->bBoxed && AimB) || Cast<ARackActor>(Focus) || (AimB && AimB->Rack);
	if (!FocusHit.bBlockingHit || bInstallAim)
	{
		Ghost->SetActorHiddenInGame(true);
		bGhostOk = false;
		return;
	}
	Ghost->SetActorHiddenInGame(false);
	GhostLoc = FocusHit.ImpactPoint + FVector(0, 0, 0.3f);
	const float Face = FMath::RadiansToDegrees(FMath::Atan2(R.Vector().X, -R.Vector().Y));
	GhostRot = FRotator(0, Face + GhostYaw + (HP && HP->bBoxed ? 90.f : 0.f), 0);
	FVector H(10);
	if (APartActor* GP = Cast<APartActor>(Ghost)) H = GP->Box->GetUnscaledBoxExtent();
	else if (APCBuildActor* GB = Cast<APCBuildActor>(Ghost)) H = GB->Box->GetUnscaledBoxExtent();
	// shelves, bench tops, fan spots and storage take over from free placement
	bool bSnapped = false;
	if (ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>())
	{
		bSnapped = TyLayout::Snap(W, GM->CurRoom(), Held, Ghost, FocusHit, GhostLoc, GhostRot);
		if (!bSnapped && HP && !HP->bBoxed && TyLayout::Storable(HP->PartId))
		{
			const FPartDef* SD = FCatalog::Find(HP->PartId);
			bool bAtStore = false;
			for (const FLevel& Lv : GM->CurRoom().Levels)
			{
				const FVector P = FocusHit.ImpactPoint - Lv.A;
				const float Along = FVector::DotProduct(P, Lv.Dir);
				bAtStore |= Lv.Kind == ELevel::Store && Along > -15.f && Along < Lv.Len + 15.f && FMath::Abs(FVector::DotProduct(P, Lv.Out)) < Lv.Depth * 0.5f + 25.f && P.Z > -12.f && P.Z < Lv.Clear + 8.f;
			}
			FTransform To;
			if (bAtStore && SD && SD->Cat != EPartCat::Case && TyLayout::PutAway(W, GM->CurRoom(), Cast<APartActor>(Ghost), To))
			{
				GhostLoc = To.GetLocation(); GhostRot = To.Rotator(); bSnapped = true;
			}
		}
	}
	bool bFree = bFlat || bSnapped;
	if (bFree && !bSnapped)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Ghost), false, GetPawn());
		Q.AddIgnoredActor(Held);
		Q.AddIgnoredActor(Ghost);
		const FVector Shrunk(FMath::Max(0.5f, (float)H.X - 1.5f), FMath::Max(0.5f, (float)H.Y - 1.5f), FMath::Max(0.3f, (float)H.Z - 1.f));
		bFree = !W->OverlapBlockingTestByChannel(GhostLoc + FVector(0, 0, H.Z + 0.8f), GhostRot.Quaternion(), ECC_Visibility, FCollisionShape::MakeBox(Shrunk), Q);
	}
	bGhostOk = bFree;
	Ghost->SetActorLocationAndRotation(GhostLoc, GhostRot);
	const float Pulse = 0.5f + 0.5f * FMath::Sin(W->GetTimeSeconds() * 4.f);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Ghost.M_Ghost"));
	if (!Base) return;
	TArray<UStaticMeshComponent*> Comps;
	Ghost->GetComponents(Comps);
	for (UStaticMeshComponent* C : Comps)
	{
		C->SetCastShadow(false);
		for (int32 i = 0; i < C->GetNumMaterials(); i++)
		{
			UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(C->GetMaterial(i));
			if (!M || M->Parent != Base) { M = UMaterialInstanceDynamic::Create(Base, Ghost); C->SetMaterial(i, M); }
			M->SetVectorParameterValue(TEXT("Color"), bFree ? FLinearColor(0.1f, 1.f, 0.35f) : FLinearColor(1.f, 0.12f, 0.08f));
			M->SetScalarParameterValue(TEXT("Opacity"), 0.22f + 0.16f * Pulse);
			M->SetScalarParameterValue(TEXT("Glow"), 1.3f);
		}
	}
	TArray<UPointLightComponent*> Lights;
	Ghost->GetComponents(Lights);
	for (UPointLightComponent* Li : Lights) Li->SetVisibility(false);
}

void ATycoonPlayerController::SetDownHeld()
{
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!Held || !GM) return;
	if (!bGhostOk) { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(TEXT("It doesn't fit there. Find a spot where the preview is green.")); return; }
	AActor* A = Held;
	const FVector Loc = GhostLoc;
	const FRotator Rot = GhostRot;
	Held = nullptr;
	KillGhost();
	A->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	A->SetActorEnableCollision(false);
	FTween T;
	T.A = A;
	T.From = A->GetActorTransform();
	T.To = FTransform(Rot, Loc);
	TWeakObjectPtr<ATycoonPlayerController> Self(this);
	TWeakObjectPtr<AActor> WA(A);
	T.Done = [Self, WA, Loc, Rot]()
	{
		if (!Self.IsValid() || !WA.IsValid()) return;
		ATycoonGameMode* G = Self->GetWorld()->GetAuthGameMode<ATycoonGameMode>();
		TySfx::Play(Self->GetWorld(), TEXT("putdown"), 1.f, 0.08f);
		if (APCBuildActor* B = Cast<APCBuildActor>(WA.Get()))
		{
			G->PlaceMachineAt(B, Loc, Rot);
			Self->LastBuild = B;
		}
		else if (APartActor* P = Cast<APartActor>(WA.Get()))
		{
			const FPartDef* D = FCatalog::Find(P->PartId);
			if (D && D->Cat == EPartCat::Rack && D->Tag3 == TEXT("Rack") && !P->bBoxed)
			{
				ARackActor::Spawn(Self->GetWorld(), Loc, Rot);
				P->Destroy();
				G->Notify(TEXT("Rack is up. Put it down by an orange rack space and it slides in."));
			}
			else if (D && D->Cat == EPartCat::Cooling && (D->Tag1 == TEXT("Fan") || D->Tag1 == TEXT("FloorAC") || D->Tag1 == TEXT("Strip")) && !P->bBoxed)
			{
				ACoolerActor::Spawn(Self->GetWorld(), P->PartId, Loc, FRotator(0, Rot.Yaw + 90.f, 0));
				G->Notify(FString::Printf(TEXT("%s is down. Press E on it to grab its plug, and take that to an outlet."), *D->Name));
				P->Destroy();
			}
			else if (D && D->Cat == EPartCat::Case && !P->bBoxed)
			{
				APCBuildActor* NB = APCBuildActor::Spawn(Self->GetWorld(), P->PartId, Loc, Rot);
				P->Destroy();
				G->bCasePlaced = true;
				Self->LastBuild = NB;
				G->Notify(TEXT("Case down. Look at it and press E to start building."));
			}
		}
	};
	Tweens.Add(MoveTemp(T));
}

// ---------------------------------------------------------------- build mode

TArray<APartActor*> ATycoonPlayerController::PartsNearby() const
{
	TArray<APartActor*> Out;
	APCBuildActor* B = Build.PC.Get();
	if (!B) return Out;
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
	{
		APartActor* P = *It;
		if (P->GetAttachParentActor() || P == Build.Anim.Get() || P == Ghost || P->IsActorBeingDestroyed()) continue;
		const FPartDef* D = FCatalog::Find(P->PartId);
		if (!D || D->Cat == EPartCat::Case || D->Cat == EPartCat::Rack || D->Cat == EPartCat::Cable || D->Cat == EPartCat::Cooling) continue;
		if (FVector::Dist(P->GetActorLocation(), B->GetActorLocation()) > 3500.f) continue; // anything in the building, storage included
		Out.Add(P);
	}
	Out.Sort([](const APartActor& A, const APartActor& C)
	{
		const FPartDef* X = FCatalog::Find(A.PartId);
		const FPartDef* Y = FCatalog::Find(C.PartId);
		return (int32)X->Cat < (int32)Y->Cat;
	});
	return Out;
}

bool ATycoonPlayerController::BeginRack(ARackActor* R)
{
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!R || !GM || !Held || Build.bActive()) return false;
	auto No = [this, GM](const FString& Why) { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(Why); return false; };
	APCBuildActor* Node = Cast<APCBuildActor>(Held);
	APartActor* Part = Cast<APartActor>(Held);
	int32 Slot = -1;
	if (Node)
	{
		if (!Node->IsNode()) return No(TEXT("Only server nodes go in a rack. This is a normal PC."));
		if (!Node->bFinished) return No(TEXT("Finish the server build before you rack it."));
		if (!R->bSwitch) return No(TEXT("This rack has no network switch yet. Fit the switch first."));
		Slot = R->FreeSlot();
		if (Slot < 0) return No(TEXT("This rack is full. Start another one."));
	}
	else
	{
		const FPartDef* D = Part ? FCatalog::Find(Part->PartId) : nullptr;
		if (!D || D->Cat != EPartCat::Rack || (D->Tag3 != TEXT("Switch") && D->Tag3 != TEXT("Liquid")) || Part->bBoxed) return No(TEXT("That doesn't go in a rack. Racks take a network switch, a liquid cooling kit and server nodes."));
		if (D->Tag3 == TEXT("Liquid") && R->bLiquid) return No(TEXT("This rack is already liquid cooled."));
		if (D->Tag3 == TEXT("Switch") && R->bSwitch && R->SwitchId == D->Id) return No(TEXT("This rack already has that switch."));
	}
	AActor* Load = Held;
	KillGhost();
	ReleaseHeld();
	Load->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Load->SetActorScale3D(FVector::OneVector);
	Load->SetActorEnableCollision(false);

	Build = FBuildSession();
	Build.Rack = R;
	Build.RackSlot = Slot;
	const FTransform X = R->GetActorTransform();
	Build.N = X.TransformVectorNoScale(FVector(0, 1, 0));
	if (Node)
	{
		Build.Node = Node;
		Build.Seat = R->SlotTransform(Slot);
		Build.Out = 58.f;
		Build.Doing = TEXT("Racking the server");
	}
	else
	{
		Build.Src = Part;
		Part->SetActorHiddenInGame(true);
		const FPartDef* D = FCatalog::Find(Part->PartId);
		const bool bKit = D->Tag3 == TEXT("Liquid");
		APartActor* A = GetWorld()->SpawnActor<APartActor>();
		A->Vis.Init(A, A->Pivot, true);
		BuildPartVisual(A->Vis, *D, FTransform::Identity, false);
		A->SetActorEnableCollision(false);
		Build.Anim = A;
		Build.Seat = bKit ? FTransform(FRotator::ZeroRotator, FVector(0, -12.f, 200.f)) * X : R->SwitchTransform();
		Build.Out = 40.f;
		Build.Doing = bKit ? TEXT("Fitting the cooling kit") : TEXT("Fitting the switch");
		FTransform Start = Build.Seat;
		Start.AddToTranslation(Build.N * Build.Out);
		A->SetActorTransform(Start);
	}

	// the first one of each kind takes a moment, after that it is quick
	bool bKnown = false;
	const FPartDef* RackD = Part ? FCatalog::Find(Part->PartId) : nullptr;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
		bKnown |= Node ? It->Nodes().Num() > 0 : RackD && RackD->Tag3 == TEXT("Liquid") ? It->bLiquid : It->bSwitch;
	Build.Dur = bKnown ? 0.35f : 0.95f;
	Prompt.Empty();
	return true;
}

void ATycoonPlayerController::EnterBuild(APCBuildActor* B, APartActor* First)
{
	if (!B || B->bFinished) return;
	KillGhost();
	if (Held)
	{
		AActor* A = Held;
		ReleaseHeld();
		A->SetActorLocationAndRotation(B->GetActorTransform().TransformPosition(FVector(50, 30, 1)), FRotator(0, B->GetActorRotation().Yaw, 0));
	}
	Build = FBuildSession();
	Build.PC = B;
	LastBuild = B;
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>();
	UCameraComponent* CC = Cam->GetCameraComponent();
	CC->SetConstraintAspectRatio(false);
	CC->SetFieldOfView(62.f);
	if (ATycoonCharacter* Ch = Cast<ATycoonCharacter>(GetPawn())) { CC->PostProcessSettings = Ch->Camera->PostProcessSettings; CC->PostProcessBlendWeight = 1.f; }
	const FTransform X = B->GetActorTransform();
	const bool bOpen = B->IsOpenFrame();
	const bool bNode = B->IsNode();
	const FVector Eye = X.TransformPosition(bNode ? FVector(0, 66, 92) : bOpen ? FVector(0, 78, 98) : FVector(-6, 82, 40));
	const FVector At = X.TransformPosition(bNode ? FVector(0, -2, 4) : bOpen ? FVector(0, 0, 17) : FVector(-13, 0, 23));
	Cam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation());
	// work light, so the inside of the case is visible while building
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(Cam);
	Lamp->SetupAttachment(Cam->GetRootComponent());
	Lamp->SetRelativeLocation(FVector(25, 0, 12));
	Lamp->SetIntensityUnits(ELightUnits::Lumens);
	Lamp->SetIntensity(11.f);
	Lamp->SetAttenuationRadius(220.f);
	Lamp->SetSourceRadius(12.f);
	Lamp->SetCastShadows(false);
	Lamp->RegisterComponent();
	Build.Cam = Cam;
	SetViewTargetWithBlend(Cam, 0.55f, VTBlend_EaseInOut, 2.f);
	bShowMouseCursor = true;
	SetIgnoreLookInput(true);
	SetIgnoreMoveInput(true);
	FInputModeGameAndUI M;
	M.SetHideCursorDuringCapture(false);
	M.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(M);
	Prompt.Empty();
	if (First) BeginFit(First);
}

void ATycoonPlayerController::ExitBuild()
{
	// backing out of a racking job puts the server or switch back in your hands
	AActor* Return = nullptr;
	if (Build.Rack.IsValid() && Build.bFitting()) Return = Build.Node.IsValid() ? (AActor*)Build.Node.Get() : (AActor*)Build.Src.Get();
	CancelFit();
	if (Return) HoldActor(Return);
	ACameraActor* Cam = Build.Cam.Get();
	Build = FBuildSession();
	if (GetPawn()) SetViewTargetWithBlend(GetPawn(), 0.4f, VTBlend_EaseInOut, 2.f);
	if (Cam) Cam->SetLifeSpan(1.f);
	bShowMouseCursor = false;
	ResetIgnoreLookInput();
	ResetIgnoreMoveInput();
	SetInputMode(FInputModeGameOnly());
}

void ATycoonPlayerController::CancelFit()
{
	if (APartActor* A = Build.Anim.Get()) A->Destroy();
	if (APartActor* S = Build.Src.Get()) { S->SetActorHiddenInGame(false); S->SetActorEnableCollision(true); }
	Build.Anim.Reset();
	Build.Src.Reset();
	Build.Doing.Empty();
	Build.P = 0.f;
}

void ATycoonPlayerController::BeginFit(APartActor* Part)
{
	APCBuildActor* B = Build.PC.Get();
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!B || !Part || !GM) return;
	// picking the next part while one is still on its way in finishes that one first
	if (Build.bFitting())
	{
		if (Build.Src.Get() == Part) return;
		FinishStep();
	}
	if (Part->bBoxed) { Part->Unbox(); GM->bUnboxed = true; }
	const FPartDef* D = FCatalog::Find(Part->PartId);
	if (!D) return;
	const FString Err = B->State.CanInstall(*D);
	if (!Err.IsEmpty()) { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(Err); Build.Flash = Err; Build.FlashT = 3.5f; return; }
	if (GM->KnowsBuild(B))
	{
		// done this kind of machine before: the part goes straight in
		if (B->TryInstall(D->Id).IsEmpty())
		{
			TySfx::Play(GetWorld(), TEXT("install"));
			Build.Flash = TEXT("That's in"); Build.FlashT = 1.1f;
			Part->Destroy();
		}
		return;
	}

	const FTransform CaseX = B->GetActorTransform();
	Build.Seat = B->SlotFor(*D) * CaseX;
	Build.N = CaseX.TransformVectorNoScale(B->IsOpenFrame() || B->IsNode() ? FVector::UpVector : FVector(0, 1, 0));
	Build.Out = 30.f;
	APartActor* A = GetWorld()->SpawnActor<APartActor>();
	A->Vis.Init(A, A->Pivot, true);
	BuildPartVisual(A->Vis, *D, FTransform::Identity, false);
	A->SetActorEnableCollision(false);
	FTransform Start = Build.Seat;
	Start.AddToTranslation(Build.N * Build.Out);
	A->SetActorTransform(Start);
	Build.Anim = A;
	Build.Src = Part;
	Part->SetActorHiddenInGame(true);
	Part->SetActorEnableCollision(false);

	switch (D->Cat)
	{
	case EPartCat::Motherboard: Build.Doing = TEXT("Screwing the motherboard down"); Build.Dur = 1.0f; break;
	case EPartCat::CPU: Build.Doing = TEXT("Dropping the processor in and locking the socket"); Build.Dur = 0.88f; break;
	case EPartCat::Cooler: Build.Doing = TEXT("Thermal paste, then the cooler on top"); Build.Dur = 1.05f; break;
	case EPartCat::RAM: Build.Doing = TEXT("Pressing the memory in until it clicks"); Build.Dur = 0.65f; break;
	case EPartCat::GPU: Build.Doing = TEXT("Seating the graphics card"); Build.Dur = 0.88f; break;
	case EPartCat::Storage: Build.Doing = TEXT("Mounting the drive"); Build.Dur = 0.72f; break;
	case EPartCat::PSU: Build.Doing = TEXT("Mounting the power supply and running its cables"); Build.Dur = 1.05f; break;
	default: Build.Doing = TEXT("Fitting it"); Build.Dur = 0.8f; break;
	}
	Build.P = 0.f;
}

void ATycoonPlayerController::FinishStep()
{
	if (!Build.bFitting()) return;
	static const TCHAR* Words[] = {TEXT("Nice"), TEXT("Click"), TEXT("Solid"), TEXT("That's in")};
	Build.Flash = Words[FMath::RandRange(0, 3)];
	Build.FlashT = 1.1f;
	Build.Doing.Empty();
	Build.P = 0.f;
	TySfx::Play(GetWorld(), TEXT("snap"), 1.f, 0.1f);
	if (ARackActor* R = Build.Rack.Get())
	{
		ATycoonGameMode* G = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
		TySfx::Play(GetWorld(), TEXT("install"));
		if (APCBuildActor* N = Build.Node.Get())
		{
			R->Mount(N, Build.RackSlot);
			if (N->WorkloadIdx < 0) G->AutoWorkload(N);
			G->bPlaced = true;
			G->Notify(R->Outlet && R->Net ? FString::Printf(TEXT("%s is racked and online."), *N->MachineName) : FString::Printf(TEXT("%s is racked, but the rack %s."), *N->MachineName, R->Outlet ? TEXT("has no internet yet: run a fiber cable to the drop above it") : TEXT("has no power yet: run a rack power feed to the tap above it")));
		}
		else if (APartActor* Sw = Build.Src.Get())
		{
			const FName Id = Sw->PartId;
			Sw->Destroy();
			Build.Src.Reset();
			if (Id == TEXT("rack_liquid"))
			{
				R->bLiquid = true;
				G->Notify(TEXT("This rack is liquid cooled now. Its heat stays out of the air."));
			}
			else
			{
				// the old switch comes out and lands beside the rack, to use elsewhere or sell
				if (R->bSwitch) APartActor::Spawn(GetWorld(), R->SwitchId, R->GetActorTransform().TransformPosition(FVector(0, 110, 1)));
				G->Notify(R->bSwitch ? TEXT("Switch swapped. The old one is on the floor in front of the rack.") : TEXT("Switch is in. Now build a server and carry it to the rack."));
				R->bSwitch = true;
				R->SwitchId = Id;
			}
			R->Rebuild();
		}
		ExitBuild();
		return;
	}
	APCBuildActor* B = Build.PC.Get();
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	APartActor* S = Build.Src.Get();
	if (B && S && GM)
	{
		const FName Id = S->PartId;
		const FString Err = B->TryInstall(Id);
		if (Err.IsEmpty())
		{
			TySfx::Play(GetWorld(), TEXT("install"));
			S->Destroy();
			Build.Src.Reset();
			if (const FPartDef* D = FCatalog::Find(Id)) GM->Notify(FString::Printf(TEXT("Installed %s."), *D->Label()));
		}
		else { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(Err); }
	}
	CancelFit();
}

void ATycoonPlayerController::BuildPower()
{
	APCBuildActor* B = Build.PC.Get();
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!B || !GM) return;
	const FString Err = B->TryBoot();
	if (!Err.IsEmpty()) { TySfx::Play(GetWorld(), TEXT("error")); Build.Flash = Err; Build.FlashT = 4.f; GM->Notify(Err); return; }
	TySfx::Play(GetWorld(), TEXT("install"));
	const bool bNode = B->IsNode();
	GM->EnsureName(B);
	const bool bFirst = !GM->bBooted && !bNode;
	GM->bBooted = true;
	GM->LearnDesign(B->State);
	if (bFirst) GM->Notify(TEXT("You've built a PC. PartHaus sells prebuilt ones now, if you'd rather not do it yourself next time."));
	GM->Notify(bNode ? TEXT("Build finished. Pick the server up (E), carry it to a rack and press its power button.") : TEXT("Build finished. Put it down, plug in power, then press its power button."));
	ExitBuild();
}

void ATycoonPlayerController::BuildRemove()
{
	APCBuildActor* B = Build.PC.Get();
	if (!B) return;
	CancelFit();
	FName Id;
	if (B->RemoveLast(Id))
		APartActor::Spawn(GetWorld(), Id, B->GetActorTransform().TransformPosition(FVector(45, 35, 1)));
}

void ATycoonPlayerController::BuildPickUp()
{
	APCBuildActor* B = Build.PC.Get();
	ExitBuild();
	if (B) HoldActor(B);
}

void ATycoonPlayerController::TickBuild(float DT)
{
	if (!Build.PC.IsValid() && !Build.Rack.IsValid()) { ExitBuild(); return; }
	Build.FlashT = FMath::Max(0.f, Build.FlashT - DT);
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		if (Build.bFitting() && !Build.Rack.IsValid()) CancelFit(); else ExitBuild();
		return;
	}
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		float MX = 0, MY = 0;
		if (GetMousePosition(MX, MY))
			if (ATycoonHUD* HUDp = Cast<ATycoonHUD>(GetHUD())) HUDp->Click(MX, MY);
	}
	if (!Build.bFitting()) return;

	Build.P = FMath::Min(1.f, Build.P + DT / FMath::Max(0.1f, Build.Dur * 0.6f));
	AActor* A = Build.Node.IsValid() ? (AActor*)Build.Node.Get() : (AActor*)Build.Anim.Get();
	if (A)
	{
		// one movement, from where it appears to its seat
		const float Away = Build.Out * (1.f - Ease(Build.P));
		FTransform X = Build.Seat;
		X.AddToTranslation(Build.N * Away);
		A->SetActorTransform(X);
	}
	if (Build.P >= 1.f) FinishStep();
}

// ---------------------------------------------------------------- build mode HUD

void ATycoonHUD::DrawBuild(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	FBuildSession& B = PC->Build;
	APCBuildActor* Case = B.PC.Get();
	if (!Case && !B.Rack.IsValid()) return;
	const float WD = Canvas->SizeX / S;
	const FLinearColor Amber(1.f, 0.72f, 0.1f), Green(0.25f, 1.f, 0.45f);
	const FLinearColor Panel(0.035f, 0.04f, 0.055f, 0.9f);

	// panels, banner and flash text are HTML when the web UI is up; this is the fallback
	if (!WebReady() && Case)
	{
	const float X0 = WD - 410;
	Rect(X0, 70, 390, 940, Panel);
	Rect(X0, 70, 390, 6, Amber);
	Txt(TEXT("PARTS TRAY"), X0 + 22, 92, Amber, 1.2f);
	Txt(TEXT("click a part to fit it"), X0 + 22, 132, FLinearColor(0.6f, 0.65f, 0.72f), 0.75f);
	float Y = 172;
	TArray<APartActor*> Parts = PC->PartsNearby();
	for (APartActor* P : Parts)
	{
		if (Y > 690) break;
		const FPartDef* D = FCatalog::Find(P->PartId);
		const bool bCur = B.Src.Get() == P;
		const bool bFits = Case->State.CanInstall(*D).IsEmpty();
		const FLinearColor Bg = bCur ? FLinearColor(0.35f, 0.25f, 0.03f) : bFits ? FLinearColor(0.09f, 0.12f, 0.16f) : FLinearColor(0.07f, 0.07f, 0.08f);
		TWeakObjectPtr<APartActor> WP(P);
		Button(TEXT(""), X0 + 16, Y, 358, 58, Bg, [PC, WP]() { if (WP.IsValid()) PC->BeginFit(WP.Get()); });
		Rect(X0 + 16, Y, 6, 58, bFits ? Green : FLinearColor(0.5f, 0.15f, 0.1f));
		Txt(D->Name.Left(30), X0 + 34, Y + 6, bFits ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.58f), 0.78f);
		Txt(FString(CatLabel(D->Cat)) + (P->bBoxed ? TEXT("  (boxed)") : TEXT("")), X0 + 34, Y + 32, FLinearColor(0.6f, 0.68f, 0.78f), 0.62f);
		Y += 66;
	}
	if (Parts.Num() == 0) Txt(TEXT("No parts nearby. Order some."), X0 + 22, Y, FLinearColor(0.7f, 0.7f, 0.75f), 0.75f);

	Button(TEXT("FINISH BUILD"), X0 + 16, 760, 358, 74, FLinearColor(0.08f, 0.5f, 0.2f), [PC]() { PC->BuildPower(); }, !B.bFitting());
	Button(TEXT("Take out last part"), X0 + 16, 846, 358, 46, FLinearColor(0.16f, 0.19f, 0.26f), [PC]() { PC->BuildRemove(); }, !B.bFitting() && Case->State.HasParts());
	Button(TEXT("Pick up case"), X0 + 16, 900, 174, 46, FLinearColor(0.16f, 0.19f, 0.26f), [PC]() { PC->BuildPickUp(); }, !B.bFitting());
	Button(TEXT("Done"), X0 + 200, 900, 174, 46, FLinearColor(0.16f, 0.19f, 0.26f), [PC]() { PC->ExitBuild(); });

	const float BX = (WD - 410) * 0.5f - 430;
	Rect(BX, 970, 860, 74, Panel);
	if (B.bFitting())
	{
		Txt(B.Doing, BX + 24, 982, FLinearColor::White, 0.82f);
		Txt(TEXT("Esc or right-click: put the part back"), BX + 24, 1014, FLinearColor(0.55f, 0.6f, 0.68f), 0.62f);
	}
	else
	{
		const FString Err = Case->State.CheckBoot();
		Txt(Err.IsEmpty() ? FString(TEXT("Everything is in. Finish the build.")) : Err, BX + 24, 982, Err.IsEmpty() ? Green : FLinearColor::White, 0.78f);
		Txt(TEXT("Esc: leave the workbench view"), BX + 24, 1014, FLinearColor(0.55f, 0.6f, 0.68f), 0.62f);
	}

	if (B.FlashT > 0.f)
	{
		float TW = 0, TH = 0;
		GetTextSize(B.Flash, TW, TH, Font, S * 1.3f);
		const float CX = (Canvas->SizeX - 410 * S) * 0.5f;
		DrawRect(FLinearColor(0, 0, 0, 0.6f), CX - TW * 0.5f - 16, 190 * S, TW + 32, TH + 16);
		DrawText(B.Flash, Amber, CX - TW * 0.5f, 190 * S + 8, Font, S * 1.3f, false);
	}
	}
}
