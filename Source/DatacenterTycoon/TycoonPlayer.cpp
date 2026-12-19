#include "TycoonPlayer.h"
#include "UnrealClient.h"
#include "TycoonProf.h"
#include "TycoonLayout.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "EngineUtils.h"
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonUI.h"
#include "TycoonSound.h"
#include "TycoonLate.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Font.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Math/RotationMatrix.h"
#include "Engine/GameViewportClient.h"
#include "ContentStreaming.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "Widgets/SBoxPanel.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

static FString Money(double V)
{
	return FString::Printf(TEXT("$%s"), *FText::AsNumber((int64)FMath::RoundToInt64(V)).ToString());
}

static FString Spec(const FPartDef& D)
{
	switch (D.Cat)
	{
	case EPartCat::Case: return FString::Printf(TEXT("room for %d graphics card%s"), D.Extra, D.Extra > 1 ? TEXT("s") : TEXT(""));
	case EPartCat::Motherboard: return FString::Printf(TEXT("takes %d graphics card%s | %d sticks of RAM"), (int32)D.Score, D.Score > 1 ? TEXT("s") : TEXT(""), D.Extra);
	case EPartCat::CPU: return FString::Printf(TEXT("%.0fW | perf %.0f | %s"), D.Watts, D.Score, D.Tag2 == TEXT("iGPU") ? TEXT("has iGPU") : TEXT("needs GPU"));
	case EPartCat::Cooler: return FString::Printf(TEXT("cools up to %.0fW"), D.Watts);
	case EPartCat::RAM: return FString::Printf(TEXT("%s | %dGB"), *D.Tag1, D.Extra);
	case EPartCat::Storage: return FString::Printf(TEXT("%s | %dGB"), *D.Tag1, D.Extra);
	case EPartCat::GPU: return FString::Printf(TEXT("%dGB | %.0fW | mining %.0f | rendering %.0f | AI %.0f"), D.Extra, D.Watts, D.Mine, D.Render, D.Ai);
	case EPartCat::PSU: return FString::Printf(TEXT("%.0fW | %s"), D.Watts, *D.Tag1);
	case EPartCat::Cable: return FString::Printf(TEXT("reaches %d m"), D.Extra);
	case EPartCat::Cooling: return TyHeat::WindowPart(D) ? TEXT("goes in the window") : FString::Printf(TEXT("stands on the floor | draws %.0fW"), D.Watts);
	default: return FString();
	}
}

// ---------------------------------------------------------------- menus and settings

bool ATycoonPlayerController::bSkipMainMenu = false;

static FString SettingsPath()
{
	FString P;
	if (FParse::Value(FCommandLine::Get(), TEXT("DtSave="), P)) return P + TEXT(".settings");
	return FPaths::ProjectSavedDir() / TEXT("SaveGames/settings.txt");
}

void ATycoonPlayerController::LoadSettings()
{
	FString Text, A, B;
	if (!FFileHelper::LoadFileToString(Text, *SettingsPath()) || !Text.Split(TEXT(" "), &A, &B)) return;
	TySfx::Volume = FMath::Clamp(FCString::Atof(*A), 0.f, 1.f);
	Sens = FMath::Clamp(FCString::Atof(*B), 0.05f, 1.f);
	bHints = Text.Contains(TEXT("hints"));
}

void ATycoonPlayerController::SaveSettings() const
{
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.2f %.2f%s"), TySfx::Volume, Sens, bHints ? TEXT(" hints") : TEXT("")), *SettingsPath());
}

TSharedPtr<SWidget> MakeTycoonCover(const FString& Status, double& MinShow); // TycoonCover.cpp

void ATycoonPlayerController::ShowCover(bool bGameLoading)
{
	HideCover();
	if (!GEngine || !GEngine->GameViewport) return;
	bLoading = bGameLoading;
	CoverSince = QuietSince = FPlatformTime::Seconds();
	double MinShow = 0;
	// opening the game is just black until the start menu is drawn; the pictures are for going into the game
	if (bGameLoading) Cover = MakeTycoonCover(TEXT("Loading your game"), MinShow);
	else SAssignNew(Cover, SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor::Black);
	CoverMin = FMath::Max(2.5, MinShow); // at least three people, however fast it loads
	if (!Cover.IsValid()) SAssignNew(Cover, SBorder) // no pictures: the plain one
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.004f, 0.006f, 0.009f, 1.f))
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("Hyperscaler")))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 44)).ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.92f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 34, 0, 0)
			[
				SNew(SThrobber)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 16, 0, 0)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("Loading your game")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).ColorAndOpacity(FLinearColor(0.4f, 0.45f, 0.52f))
			]
		];
	GEngine->GameViewport->AddViewportWidgetContent(Cover.ToSharedRef(), 1000);
	if (bGameLoading) { SetIgnoreMoveInput(true); SetIgnoreLookInput(true); }
}

void ATycoonPlayerController::HideCover()
{
	if (Cover.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Cover.ToSharedRef());
	Cover.Reset();
	if (bLoading) { ResetIgnoreMoveInput(); ResetIgnoreLookInput(); }
	bLoading = false;
}

void ATycoonPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	HideCover();
	Super::EndPlay(Reason);
}

// True while the loading screen is up and the player shouldn't be able to do anything yet.
bool ATycoonPlayerController::TickCover()
{
	if (!Cover.IsValid()) return false;
	const double Now = FPlatformTime::Seconds();
	bool bBusy = IsAsyncLoading() || IStreamingManager::Get().GetNumWantingResources() > 0;
#if WITH_EDITOR
	bBusy |= FAssetCompilingManager::Get().GetNumRemainingAssets() > 0;
#endif
	if (!bLoading)
	{
		// the black comes off as soon as the main menu has had a moment to draw
		if (Menu == 1 && Now - MenuSince > 0.5)
		{
			UE_LOG(LogTemp, Display, TEXT("[Load] menu ready after %.1fs"), Now - CoverSince);
			HideCover();
			if (FParse::Param(FCommandLine::Get(), TEXT("DtOpen"))) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/open_menu.png"), true, false);
		}
		else if (Now - CoverSince > 45.0) HideCover();
		return false;
	}
	const ATycoonHUD* H = Cast<ATycoonHUD>(GetHUD());
	if (bBusy || !H || !H->WebReady()) QuietSince = Now;
	if ((Now - CoverSince > CoverMin && Now - QuietSince > 0.75) || Now - CoverSince > FMath::Max(40.0, CoverMin))
	{
		UE_LOG(LogTemp, Display, TEXT("[Load] game ready after %.1fs"), Now - CoverSince);
		HideCover();
		return false;
	}
	return true;
}

void ATycoonPlayerController::OpenMenu(int32 Which)
{
	if (Which == 1) MenuSince = FPlatformTime::Seconds();
	Menu = Which;
	FlushPressedKeys();
	bShowMouseCursor = Which != 0;
	if (Which != 0)
	{
		if (ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>()) GM->SaveGame();
		FInputModeGameAndUI M;
		M.SetHideCursorDuringCapture(false);
		SetInputMode(M);
	}
	else SetInputMode(FInputModeGameOnly());
	UGameplayStatics::SetGamePaused(this, Which != 0);
}

void ATycoonPlayerController::MenuCommand(const FString& Cmd)
{
	FString Verb = Cmd, Arg;
	Cmd.Split(TEXT(" "), &Verb, &Arg);
	if (Verb == TEXT("open")) OpenMenu(2);
	else if (Verb == TEXT("resume"))
	{
		SaveSettings();
		const bool bFromMain = Menu == 1;
		OpenMenu(0);
		if (bFromMain && !FString(FCommandLine::Get()).Contains(TEXT("-DtLate"))) ShowCover(true);
	}
	else if (Verb == TEXT("main")) OpenMenu(1);
	else if (Verb == TEXT("volume")) { TySfx::Volume = FMath::Clamp(FCString::Atoi(*Arg), 0, 100) / 100.f; SaveSettings(); }
	else if (Verb == TEXT("hints")) { bHints = Arg == TEXT("1"); SaveSettings(); }
	else if (Verb == TEXT("sens")) { Sens = FMath::Clamp(FCString::Atoi(*Arg), 5, 100) / 100.f; SaveSettings(); }
	else if (Verb == TEXT("new"))
	{
		if (ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>())
		{
			bSkipMainMenu = true;
			OpenMenu(0);
			GM->NewGame();
		}
	}
	else if (Verb == TEXT("quit"))
	{
		if (ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>()) GM->SaveGame();
		SaveSettings();
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

// ---------------------------------------------------------------- character

ATycoonCharacter::ATycoonCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(30.f, 88.f);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, 70));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(85.f);
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->MaxWalkSpeed = 260.f;
	GetCharacterMovement()->MaxAcceleration = 1600.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->JumpZVelocity = 320.f;
}

void ATycoonCharacter::SetExposure(float EV)
{
	FPostProcessSettings& P = Camera->PostProcessSettings;
	P.bOverride_AutoExposureMethod = true;
	P.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	P.bOverride_AutoExposureBias = true;
	P.AutoExposureBias = EV;
	// bloom belongs to the lighting mode, see ATycoonGameMode::ApplyLook
	P.bOverride_MotionBlurAmount = true;
	P.MotionBlurAmount = 0.f;
	Camera->PostProcessBlendWeight = 1.f;
}

// ---------------------------------------------------------------- controller

ATycoonPlayerController::ATycoonPlayerController()
{
	bShowMouseCursor = false;
	bShouldPerformFullTickWhenPaused = true;
}

void ATycoonPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ATycoonPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindAxisKey(EKeys::MouseX, this, &ATycoonPlayerController::LookX);
	InputComponent->BindAxisKey(EKeys::MouseY, this, &ATycoonPlayerController::LookY);
}

void ATycoonPlayerController::SetUI(bool bOpen)
{
	if (bUIOpen != bOpen) TySfx::Play(GetWorld(), bOpen ? TEXT("laptop_open") : TEXT("laptop_close"));
	const bool bChange = bUIOpen != bOpen;
	bUIOpen = bOpen;
	ATycoonGameMode* ZG = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	ATycoonCharacter* ZC = Cast<ATycoonCharacter>(GetPawn());
	if (bChange && bOpen)
	{
		UIZoom = 0.f;
		const ATycoonProp* Lap = ZG ? ZG->CurRoom().Laptop : nullptr;
		if (!Lap || !ZC) UIZoom = 1.f;
		else
		{
			// straight in front of the screen, at the distance where it is exactly as big as the page that takes over
			const float Fov = 45.f, Tilt = FMath::DegreesToRadians(16.f);
			const FVector Mid = Lap->GetActorLocation() + FVector(0, 2.f - 10.65f - FMath::Sin(Tilt) * 9.72f, 1.3f + FMath::Cos(Tilt) * 9.72f);
			const FVector Out(0, FMath::Cos(Tilt), FMath::Sin(Tilt));
			const float Seen = 16.7f * 1080.f / 988.f;
			const float Dist = Seen * 0.5f / (FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f)) * 9.f / 16.f);
			UICam = GetWorld()->SpawnActor<ACameraActor>(Mid + Out * Dist, (-Out).Rotation());
			UCameraComponent* CC = UICam->GetCameraComponent();
			CC->SetConstraintAspectRatio(false);
			CC->SetFieldOfView(Fov);
			CC->PostProcessSettings = ZC->Camera->PostProcessSettings;
			CC->PostProcessBlendWeight = 1.f;
			SetViewTargetWithBlend(UICam, ZoomIn, VTBlend_EaseInOut, 2.f);
		}
	}
	else if (bChange)
	{
		UIZoom = 0.f;
		if (UICam)
		{
			if (GetPawn()) SetViewTargetWithBlend(GetPawn(), ZoomOut, VTBlend_EaseInOut, 2.f);
			UICam->SetLifeSpan(ZoomOut + 0.3f);
			UICam = nullptr;
		}
	}
	FlushPressedKeys();
	bShowMouseCursor = bOpen;
	ResetIgnoreLookInput();
	ResetIgnoreMoveInput();
	if (bOpen) { SetIgnoreLookInput(true); SetIgnoreMoveInput(true); }
	if (bOpen)
	{
		FInputModeGameAndUI M;
		M.SetHideCursorDuringCapture(false);
		M.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(M);
		Scroll = 0;
	}
	else SetInputMode(FInputModeGameOnly());
}

void ATycoonPlayerController::TickZoom(float DT)
{
	if (bUIOpen && UIZoom < 1.f) UIZoom = FMath::Min(1.f, UIZoom + DT / ZoomIn);
}

void ATycoonPlayerController::HoldActor(AActor* A)
{
	ATycoonCharacter* C = Cast<ATycoonCharacter>(GetPawn());
	if (!C || !A) return;
	Held = A;
	if (APCBuildActor* M = Cast<APCBuildActor>(A)) { M->bStaffJob = false; if (M->bFinished) M->bOn = false; }
	TySfx::Play(GetWorld(), TEXT("pickup"), 1.f, 0.1f);
	for (int32 i = Tweens.Num() - 1; i >= 0; i--) if (Tweens[i].A.Get() == A) Tweens.RemoveAt(i);
	A->SetActorEnableCollision(false);
	A->AttachToComponent(C->Camera, FAttachmentTransformRules::KeepWorldTransform);
	HoldFrom = A->GetRootComponent()->GetRelativeTransform();
	if (HoldFrom.GetLocation().Size() > 600.f) HoldFrom = FTransform(FVector(60, 25, -70));
	HoldT = 0.f;
}

void ATycoonPlayerController::ReleaseHeld()
{
	if (!Held) return;
	Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Held->SetActorEnableCollision(true);
	Held->SetActorScale3D(FVector::OneVector);
	Held = nullptr;
}

static float FaceYaw(const FVector& Dir)
{
	return FMath::RadiansToDegrees(FMath::Atan2(-Dir.X, Dir.Y));
}

void ATycoonPlayerController::DropHeld()
{
	if (!Held) return;
	FVector L; FRotator R;
	GetPlayerViewPoint(L, R);
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Drop), false, GetPawn());
	P.AddIgnoredActor(Held);
	FVector Target = L + R.Vector() * 140.f;
	if (GetWorld()->LineTraceSingleByChannel(Hit, L, L + R.Vector() * 350.f, ECC_Visibility, P))
		Target = Hit.Location + Hit.Normal * 1.f;
	FHitResult Down;
	if (GetWorld()->LineTraceSingleByChannel(Down, Target + FVector(0, 0, 30), Target - FVector(0, 0, 400), ECC_Visibility, P))
		Target = Down.Location + FVector(0, 0, 0.5f);
	AActor* A = Held;
	ReleaseHeld();
	TySfx::Play(GetWorld(), TEXT("putdown"), 1.f, 0.08f);
	const FRotator Rot(0, FaceYaw(-FRotator(0, R.Yaw, 0).Vector()), 0);
	if (APCBuildActor* B = Cast<APCBuildActor>(A))
	{
		if (ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>()) { GM->PlaceMachineAt(B, Target, Rot); LastBuild = B; }
	}
	else A->SetActorLocationAndRotation(Target, FRotator(0, R.Yaw, 0));
}

APCBuildActor* ATycoonPlayerController::BenchBuild() const
{
	if (APCBuildActor* B = Cast<APCBuildActor>(Focus)) if (!B->bFinished) return B;
	if (APCBuildActor* B = LastBuild.Get()) if (!B->bFinished && !B->GetAttachParentActor()) return B;
	return nullptr;
}

bool ATycoonPlayerController::PlaceTarget(FVector& Loc, FRotator& Rot) const
{
	if (!FocusHit.bBlockingHit || FocusHit.Normal.Z < 0.7f) return false;
	if (Focus && (Cast<APartActor>(Focus) || Cast<APCBuildActor>(Focus))) return false;
	FVector L; FRotator R;
	GetPlayerViewPoint(L, R);
	Loc = FocusHit.ImpactPoint + FVector(0, 0, 0.3f);
	Rot = FRotator(0, FaceYaw(-FRotator(0, R.Yaw, 0).Vector()), 0);
	return true;
}

bool ATycoonPlayerController::HoldsCable() const
{
	const APartActor* HP = Cast<APartActor>(Held);
	const FPartDef* D = HP && !HP->bBoxed ? FCatalog::Find(HP->PartId) : nullptr;
	return D && D->Cat == EPartCat::Cable;
}

// What you are looking at. A wire deck doesn't hide an outlet or a port behind it.
static bool LookAt(UWorld* W, const FVector& From, const FVector& To, const FCollisionQueryParams& Q, FHitResult& Hit)
{
	if (!W->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Q)) return false;
	FCollisionQueryParams Past = Q;
	FHitResult Next = Hit;
	for (int32 i = 0; i < 4 && Next.GetComponent() && Next.GetComponent()->ComponentHasTag(FName("Wire")); i++)
	{
		Past.AddIgnoredComponent(Next.GetComponent());
		if (!W->LineTraceSingleByChannel(Next, From, To, ECC_Visibility, Past)) return true;
	}
	const ATycoonProp* P = Cast<ATycoonProp>(Next.GetActor());
	if (P && (P->Type == EPropType::Outlet || P->Type == EPropType::Net)) Hit = Next;
	return true;
}

void ATycoonPlayerController::UpdatePrompt(ATycoonGameMode* GM)
{
	FString L1, L2;
	APartActor* HP = Cast<APartActor>(Held);
	APCBuildActor* HB = Cast<APCBuildActor>(Held);
	ATycoonProp* FP = Cast<ATycoonProp>(Focus);
	APCBuildActor* FB = Cast<APCBuildActor>(Focus);
	APartActor* FA = Cast<APartActor>(Focus);
	ARackActor* FR = Cast<ARackActor>(Focus);
	if (!FR && FB) FR = FB->Rack;
	FVector PL; FRotator PR;
	const bool bSurface = PlaceTarget(PL, PR);
	const ACardboardActor* FK = Cast<ACardboardActor>(Focus);
	const ACardboardActor* HK = Cast<ACardboardActor>(Held);
	const FPartDef* HeldD = HP && !HP->bBoxed ? FCatalog::Find(HP->PartId) : nullptr;
	const ACoolerActor* FC = Cast<ACoolerActor>(Focus);
	if (HK)
	{
		if (FP && FP->Type == EPropType::Bin) L1 = TEXT("[E] Recycle them");
		else if (FK && FK->Kind == ECardboard::Empty) L1 = TEXT("[E] Flatten it and add it to the stack     [G] Drop");
		else if (FK && FK->Kind == ECardboard::Flat) L1 = TEXT("[E] Add them to the stack     [G] Drop");
		else L1 = TEXT("[G] Drop     Take them to the blue recycling bin");
		L2 = FString::Printf(TEXT("%d flattened box%s"), HK->Count, HK->Count > 1 ? TEXT("es") : TEXT(""));
	}
	else if (FK && !Held)
	{
		if (FK->Kind == ECardboard::Package && !FK->Kit.IsEmpty()) { L1 = GM->Techs > 0 ? TEXT("Your engineers build this one     [E] Unpack it into storage instead") : TEXT("[E] Unpack it into storage     Or hire an engineer to build it"); L2 = FString::Printf(TEXT("%s  -  %d parts"), *FK->Kit, FK->Contents.Num()); }
		else if (FK->Kind == ECardboard::Package) { L1 = TEXT("[E] Unpack it into storage"); L2 = FString::Printf(TEXT("%d thing%s inside"), FK->Contents.Num(), FK->Contents.Num() == 1 ? TEXT("") : TEXT("s")); }
		else if (FK->Kind == ECardboard::Empty) { L1 = TEXT("[E] Flatten the box"); L2 = TEXT("Empty box"); }
		else { L1 = TEXT("[E] Pick up the cardboard"); L2 = FString::Printf(TEXT("%d flattened box%s"), FK->Count, FK->Count > 1 ? TEXT("es") : TEXT("")); }
	}
	else if (FP && FP->Type == EPropType::Bin)
	{
		L1 = TEXT("Recycling");
		L2 = TEXT("Flatten empty boxes and bring them here");
	}
	else if (FC && !Held)
	{
		const bool bPlugged = TyCable::Find(GetWorld(), FC, EPort::Power) != nullptr;
		int32 In = 0;
		if (FC->Strip) for (TActorIterator<ACableActor> It(GetWorld()); It; ++It) In += It->To == FC->Strip ? 1 : 0;
		L1 = bPlugged && In > 0 ? TEXT("[E] Unplug a cable     [R] Unplug it all and pick it up") : bPlugged ? (FC->IsStrip() ? TEXT("[R] Unplug it and pick it up") : TEXT("[E] Unplug it and pick it up")) : TEXT("[E] Grab its plug     [R] Pick it up");
		const FPartDef* CoolD = FCatalog::Find(FC->PartId);
		L2 = FC->IsStrip() ? FString::Printf(TEXT("Extension cord  -  %d of 4 sockets used  -  %s"), In, FC->IsOn() ? TEXT("has power") : FC->Outlet ? TEXT("the outlet has tripped") : TEXT("not plugged in")) : FString::Printf(TEXT("%s  -  %.0fW  -  %s"), CoolD ? *CoolD->Name : TEXT("Cooler"), FC->Watts(),
			FC->IsOn() ? TEXT("RUNNING") : FC->Outlet ? TEXT("the outlet has tripped") : TEXT("not plugged in"));
	}
	else if (HeldD && TyHeat::WindowPart(*HeldD))
	{
		const bool bAtWindow = GM->Stage == 0 && FocusHit.bBlockingHit && FVector::Dist(FocusHit.ImpactPoint, TyHeat::WindowSpot().GetLocation()) < 140.f;
		L1 = !bAtWindow ? TEXT("[E] Put it down     It works in the garage window") : TyHeat::WindowAC(GetWorld()) ? TEXT("[E] Swap it with the one in the window") : TEXT("[E] Put it in the window");
		L2 = HeldD->Label();
	}
	else if (HeldD && HeldD->Cat == EPartCat::Cable)
	{
		const EPort K = CableKind(*HeldD);
		AActor* Dev = FR ? (AActor*)FR : (AActor*)FB;
		if (Dev && TyCable::Takes(Dev, K)) L1 = TyCable::Find(GetWorld(), Dev, K) ? FString::Printf(TEXT("This already has a %s cable."), PortName(K)) : FString::Printf(TEXT("[E] Plug the %s cable in here"), PortName(K));
		else if (FP && (FP->Type == EPropType::Outlet || FP->Type == EPropType::Net)) L1 = TyCable::PropKind(FP) != K ? FString::Printf(TEXT("That's a %s port. This is a %s cable."), PortName(TyCable::PropKind(FP)), PortName(K)) : FString::Printf(TEXT("[E] Plug the %s cable in here"), PortName(K));
		else if (FB && !FB->bFinished) L1 = TEXT("Finish the build before you cable it");
		else L1 = K == EPort::RackPower || K == EPort::Fiber ? TEXT("Aim at a server rack and press E") : K == EPort::Ethernet ? TEXT("Aim at a PC or a network port and press E") : TEXT("Aim at a PC or an outlet and press E");
		L2 = FString::Printf(TEXT("%s  -  reaches %d m"), *HeldD->Name, HeldD->Extra);
	}
	else if (FP && FP->Type == EPropType::Crah && !Held)
	{
		const bool bOn = FP->OutletId < GM->CrahOn;
		L1 = GM->CrahOn >= ATycoonGameMode::MaxCrah || (bOn && GM->CrahOn < 8) ? FString(TEXT("This cooling unit is running"))
			: FString::Printf(TEXT("[E] %s  ($%d)"), GM->CrahOn < 8 ? TEXT("Switch on a cooling unit") : TEXT("Put a chiller behind the cooling units"), GM->CrahCost());
		L2 = FString::Printf(TEXT("%d of 8 running, %d chillers  -  %.0f kW of heat, room for %.0f kW"), FMath::Min(GM->CrahOn, 8), FMath::Max(0, GM->CrahOn - 8), GM->CoolLoad / 1000.f, GM->CoolCap / 1000.f);
	}
	else if (FR && Held)
	{
		L1 = HB ? TEXT("[E] Slide this server into the rack") : TEXT("[E] Fit this into the rack");
		L2 = FR->bSwitch ? FString::Printf(TEXT("Rack  -  %d of %d servers"), FR->Nodes().Num(), ARackActor::NumSlots) : FString(TEXT("Rack  -  no network switch yet"));
	}
	else if (FB && FB->Rack)
	{
		L1 = !(FB->Patch & 2) ? TEXT("[E] Take its network cable     [R] Pull it out")
			: !(FB->Patch & 1) ? TEXT("[E] Take its power cable     [R] Pull it out")
			: !(FB->LookNow() & 2) ? TEXT("[R] Pull it out")
			: FB->bOn ? TEXT("Click its power button or press F to switch it off     [R] Pull it out") : TEXT("Click its power button or press F to switch it on     [R] Pull it out");
		L2 = FString::Printf(TEXT("%s  -  %s  -  %.0fW  -  %s"), *FB->MachineName, *FB->State.Summary(), FB->State.Stats().Watts,
			FB->bRunning ? TEXT("RUNNING") : FB->Patch != 3 ? TEXT("NOT CABLED") : !FB->Outlet ? TEXT("NO POWER") : !FB->Net ? TEXT("NO INTERNET") : !FB->bOn ? TEXT("OFF") : TEXT("idle"));
	}
	else if (FR)
	{
		const int32 N = FR->Nodes().Num();
		L1 = N > 0 ? TEXT("[R] Pull out a server") : FR->bSwitch ? TEXT("[R] Take the switch out") : TEXT("[R] Pack the rack up");
		if (!FR->bSwitch) L2 = TEXT("Empty rack. Next: fit the network switch.");
		else if (FR->Outlet && FR->Net && N > 0)
		{
			int32 On = 0;
			for (APCBuildActor* X : FR->Nodes()) On += X->bRunning ? 1 : 0;
			L2 = FString::Printf(TEXT("%d of %d servers running"), On, N);
		}
		else if (!FR->Space) L2 = TEXT("Racks go in the orange rack spaces along the hot aisles.");
		else if (!FR->Outlet) L2 = TEXT("No power. Run a rack power feed from the top of the rack up to the white tap box.");
		else if (!FR->Net) L2 = TEXT("Powered, but offline. Run a fiber cable from the top of the rack up to the yellow drop.");
		else L2 = FString::Printf(TEXT("%d of %d servers  -  %.1f kW  -  switch %.0f of %.0f Gbps%s"), N, ARackActor::NumSlots, FR->Outlet->Load / 1000.f,
			FR->NetNeed, TyNet::SwitchGbps(FR->SwitchId), FR->NetFactor < 0.99f ? TEXT("  -  TOO SLOW") : FR->bLiquid ? TEXT("  -  liquid cooled") : TEXT(""));
	}
	else if (HP)
	{
		const FPartDef* D = FCatalog::Find(HP->PartId);
		L2 = D ? D->Label() + (HP->bBoxed ? TEXT("  (boxed)") : TEXT("  -  ") + Spec(*D)) : FString();
		if (HP->bBoxed) L1 = TEXT("[E] Put it down     [Scroll] Rotate     [G] Drop");
		else if (FB && !FB->bFinished && D && D->Cat != EPartCat::Case) L1 = FString::Printf(TEXT("[E] Fit the %s into this PC"), *D->Name);
		else if (FB && FB->bFinished) L1 = TEXT("This PC is closed. Press R to open the case.");
		else if (D && D->Cat == EPartCat::Case) L1 = bSurface ? TEXT("[E] Set the case down here and start building") : TEXT("Aim at a table or the floor to set the case down");
		else L1 = bSurface ? TEXT("[E] Put it down here     Aim at the PC to install it") : TEXT("Aim at the PC you are building to install this");
	}
	else if (HB)
	{
		L2 = HB->bFinished ? FString::Printf(TEXT("%s  -  %s"), *HB->MachineName, *HB->State.Summary()) : TEXT("Unfinished PC");
		if (bSurface)
		{
			L1 = HB->bFinished ? TEXT("[E] Put the machine down here") : TEXT("[E] Put it down here");
			if (HB->bFinished && HB->IsNode()) L2 += TEXT("   |   servers run in a rack: aim at one and press E");

		}
		else L1 = TEXT("[G] Drop     [R] Open case");
	}
	else if (FA)
	{
		const FPartDef* D = FCatalog::Find(FA->PartId);
		if (D) { L1 = FA->bBoxed ? FString::Printf(TEXT("[E] Pick up and unpack: %s"), *D->Label()) : FString::Printf(TEXT("[E] Pick up %s"), *D->Label()); L2 = Spec(*D); }
	}
	else if (FB)
	{
		if (FB->bFinished)
		{
			L1 = !(FB->LookNow() & 2) ? TEXT("[E] Pick up this PC     [R] Open case") : FB->bOn ? TEXT("[F] Power off     [E] Pick up     [R] Open case") : TEXT("Click the power button or press [F] to turn it on     [E] Pick up");
			L2 = FString::Printf(TEXT("%s  -  %s  -  %.0fW  -  %s"), *FB->MachineName, *FB->State.Summary(), FB->Watts,
				FB->bRunning ? TEXT("RUNNING") : !(FB->LookNow() & 2) ? TEXT("NO POWER CABLE") : !FB->bOn ? TEXT("OFF") : !FB->Net && !FB->Rack ? TEXT("IDLE, NO INTERNET") : FB->WorkloadIdx < 0 ? TEXT("IDLE, NO JOB") : TEXT("ON"));
			if (FB->Watts < FB->State.Stats().Watts * 0.95f) L2 += FString::Printf(TEXT("  -  uses up to %.0fW"), FB->State.Stats().Watts);
		}
		else
		{
			L1 = TEXT("[E] Start building");
			const FString Err = FB->State.CheckBoot();
			L2 = Err.IsEmpty() ? TEXT("Ready to boot.") : Err;
		}
	}
	else if (FP)
	{
		if (FP->Type == EPropType::Laptop) L1 = TEXT("[E] Use laptop: order parts, manage machines");
		else if (FP->Type == EPropType::Breaker) { L1 = GM->bTripped ? TEXT("[E] RESET BREAKER") : TEXT("[E] Check breaker"); L2 = FString::Printf(TEXT("%.0fW of %.0fW"), GM->bTripped ? GM->PotentialDraw : GM->TotalWatts, GM->Capacity()); }
		else if (FP->Type == EPropType::Outlet || FP->Type == EPropType::Net)
		{
			const EPort K = TyCable::PropKind(FP);
			int32 In = 0; bool bLoose = false;
			for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
			{
				In += It->To == FP ? 1 : 0;
				bLoose |= !It->To && It->Kind == K;
			}
			if (FP->Type == EPropType::Outlet)
			{
				L1 = FP->bRackFeed ? FString(TEXT("Rack power tap")) : FString::Printf(TEXT("Outlet %d"), FP->OutletId);
				if (FP->bTripped) L1 += TEXT("  - TRIPPED");
				L2 = FP->bStrip ? FString::Printf(TEXT("Extension cord   -   using %.0fW   -   %d of %d sockets used"), FP->Load, In, FP->Sockets) : FString::Printf(TEXT("Using %.0fW   -   %d of %d sockets used"), FP->Load, In, FP->Sockets);
				// a PC that isn't earning barely uses any power, which looks odd if you don't know why
				int32 Idle = 0; float Full = 0.f;
				for (const APCBuildActor* M : GM->GetMachines())
					if (M->Outlet == FP) { Full += M->State.Stats().Watts; Idle += M->bRunning ? 0 : 1; }
				if (Idle > 0) L2 += FString::Printf(TEXT("   -   %s idle, %.0fW when working"), Idle == 1 ? TEXT("a PC is") : TEXT("PCs are"), Full);
			}
			else
			{
				L1 = K == EPort::Fiber ? TEXT("Fiber drop") : FP->Sockets == 12 ? TEXT("Network box") : FP->Sockets > 8 ? TEXT("Network switch") : FP->Sockets <= 4 ? TEXT("Network socket") : TEXT("Router");
				L2 = FString::Printf(TEXT("%d of %d ports used"), In, FP->Sockets);
			}
			if (bLoose) L2 += TEXT("   |   [E] plug a loose cable back in");
			else if (In > 0) L2 += TEXT("   |   [E] unplug a cable");
		}
	}
	Prompt = L1 + TEXT("\n") + L2;
}

bool ATycoonPlayerController::StartCable(ATycoonGameMode* GM)
{
	APartActor* HP = Cast<APartActor>(Held);
	if (!HP || HP->bBoxed) return false;
	const FPartDef* D = FCatalog::Find(HP->PartId);
	if (!D || D->Cat != EPartCat::Cable) return false;
	const EPort K = CableKind(*D);
	APCBuildActor* FB = Cast<APCBuildActor>(Focus);
	AActor* Dev = Cast<ARackActor>(Focus);
	if (!Dev && FB) Dev = FB->Rack ? (AActor*)FB->Rack : (AActor*)FB;
	auto No = [this, GM](const FString& Why) { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(Why); return true; };
	if (!Dev)
	{
		ATycoonProp* P = Cast<ATycoonProp>(Focus);
		if (!P || (P->Type != EPropType::Outlet && P->Type != EPropType::Net)) return false; // not aiming at anything: put the coil down like any other part
		if (TyCable::PropKind(P) != K) return No(FString::Printf(TEXT("That's a %s port. This is a %s cable."), PortName(TyCable::PropKind(P)), PortName(K)));
		const int32 Free = TyCable::FreePort(GetWorld(), P, FocusHit.ImpactPoint);
		if (Free < 0) return No(TEXT("Every port here is taken."));
		ACableActor* C = GetWorld()->SpawnActor<ACableActor>();
		C->PartId = HP->PartId;
		C->Kind = K;
		C->MaxLen = D->Extra * 100.f;
		C->Start = P;
		C->StartIndex = Free;
		Held = nullptr;
		KillGhost();
		HP->Destroy();
		Route = C;
		TySfx::Play(GetWorld(), TEXT("plug"));
		return true;
	}
	if (FB && !FB->Rack && !FB->bFinished) return No(TEXT("Finish the build before you cable it."));
	if (!TyCable::Takes(Dev, K)) return No(Cast<ARackActor>(Dev) ? FString(TEXT("A rack takes a rack power feed and a fiber cable.")) : FString(TEXT("A PC takes a power cable and an ethernet cable.")));
	if (TyCable::Find(GetWorld(), Dev, K)) return No(FString::Printf(TEXT("This already has a %s cable. Unplug that one first."), PortName(K)));
	ACableActor* C = ACableActor::Spawn(GetWorld(), HP->PartId, Dev);
	if (!C) return true;
	Held = nullptr;
	KillGhost();
	HP->Destroy();
	Route = C;
	TySfx::Play(GetWorld(), TEXT("plug"));
	return true;
}

void ATycoonPlayerController::CancelRoute()
{
	ACableActor* C = Route.Get();
	Route.Reset();
	MarkPort(nullptr);
	if (!C) return;
	C->Start = nullptr;
	const FName Id = C->PartId;
	C->From = nullptr;
	C->Destroy();
	const FPartDef* D = FCatalog::Find(Id);
	if (D && TyHeat::IsCord(*D)) return; // a fan's own cord just drops back
	FVector L; FRotator R;
	GetPlayerViewPoint(L, R);
	HoldActor(APartActor::Spawn(GetWorld(), Id, L + R.Vector() * 60.f));
}

bool ATycoonPlayerController::ConnectToDevice(ACableActor* C, AActor* Dev, FString& Problem)
{
	Problem.Empty();
	if (const APCBuildActor* M = Cast<APCBuildActor>(Dev)) if (!M->bFinished) { Problem = TEXT("Finish the build before you cable it."); return false; }
	if (!TyCable::Takes(Dev, C->Kind)) { Problem = FString::Printf(TEXT("There's nowhere to plug a %s cable into that."), PortName(C->Kind)); return false; }
	if (TyCable::Find(GetWorld(), Dev, C->Kind)) { Problem = FString::Printf(TEXT("This already has a %s cable."), PortName(C->Kind)); return false; }
	ATycoonProp* P = C->Start;
	// from here on it is an ordinary run from the machine to the port; undone again if that doesn't work out
	C->Start = nullptr;
	C->From = Dev;
	if (!C->LayTo(P, C->StartIndex)) Problem = TEXT("There's no way to get the cable there.");
	else if (!C->Connect(P, C->StartIndex)) Problem = TEXT("It doesn't reach that far.");
	if (Problem.IsEmpty()) return true;
	C->From = nullptr;
	C->Start = P;
	C->Trail.Reset();
	C->LaidFor = FVector(BIG_NUMBER);
	return false;
}

void ATycoonPlayerController::MarkPort(const FTransform* At, EPort K, bool bOk)
{
	if (!At) { if (PortMark) PortMark->SetActorHiddenInGame(true); return; }
	if (!PortMark)
	{
		PortMark = GetWorld()->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(PortMark);
		Root->SetMobility(EComponentMobility::Movable);
		PortMark->SetRootComponent(Root);
		Root->RegisterComponent();
		PortMarkLook = -1;
	}
	const int32 Look = (int32)K * 2 + (bOk ? 1 : 0);
	if (Look != PortMarkLook)
	{
		PortMarkLook = Look;
		PortMarkVis.Clear();
		PortMarkVis.Init(PortMark, PortMark->GetRootComponent(), true);
		float W = 6.4f, H = 6.f, T = 0.45f;
		if (K == EPort::Ethernet) { W = 3.6f; H = 3.f; T = 0.3f; }
		else if (K == EPort::Fiber) { W = 6.f; H = 6.f; }
		else if (K == EPort::RackPower) { W = 13.f; H = 13.f; T = 0.9f; }
		const FLinearColor Col = bOk ? FLinearColor(0.1f, 1.f, 0.35f) : FLinearColor(1.f, 0.08f, 0.04f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			PortMarkVis.Box(FVector(0, s * W * 0.5f, 0), FVector(T, T, H + T), Col, 0.f, 0.4f, 7.f);
			PortMarkVis.Box(FVector(0, 0, s * H * 0.5f), FVector(T, W + T, T), Col, 0.f, 0.4f, 7.f);
		}
	}
	const float Pulse = 1.f + 0.07f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f);
	PortMark->SetActorTransform(FTransform(At->GetRotation(), At->GetLocation() + At->GetRotation().GetForwardVector() * 0.8f, FVector(Pulse)));
	PortMark->SetActorHiddenInGame(false);
}

// before a run is started: outline the port that E would plug the held cable into
void ATycoonPlayerController::MarkHeldCable()
{
	const APartActor* HP = Cast<APartActor>(Held);
	const FPartDef* D = HP && !HP->bBoxed ? FCatalog::Find(HP->PartId) : nullptr;
	if (!D || D->Cat != EPartCat::Cable || bUIOpen || Build.bActive()) { MarkPort(nullptr); return; }
	const EPort K = CableKind(*D);
	if (const ATycoonProp* P = Cast<ATycoonProp>(Focus))
	{
		if (P->Type == EPropType::Outlet || P->Type == EPropType::Net)
		{
			const int32 Free = TyCable::FreePort(GetWorld(), P, FocusHit.ImpactPoint);
			const bool bOk = Free >= 0 && TyCable::PropKind(P) == K;
			const FTransform X = TyCable::PropPort(P, FMath::Max(Free, 0));
			MarkPort(&X, TyCable::PropKind(P), bOk);
			return;
		}
	}
	AActor* Dev = Cast<ARackActor>(Focus);
	if (APCBuildActor* FB = Cast<APCBuildActor>(Focus)) Dev = FB->Rack ? (AActor*)FB->Rack : (AActor*)FB;
	if (Dev && TyCable::Takes(Dev, K))
	{
		const FTransform X = TyCable::DevicePort(Dev, K);
		MarkPort(&X, K, TyCable::Find(GetWorld(), Dev, K) == nullptr);
	}
	else MarkPort(nullptr);
}

void ATycoonPlayerController::TickRoute(ATycoonGameMode* GM)
{
	ACableActor* C = Route.Get();
	if (!C || (!IsValid(C->From) && !IsValid(C->Start))) { Route.Reset(); MarkPort(nullptr); return; }
	FVector L; FRotator Rot;
	GetPlayerViewPoint(L, Rot);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Cable), false, GetPawn());
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
	FHitResult Hit;
	const bool bHit = LookAt(GetWorld(), L, L + Rot.Vector() * 520.f, Q, Hit);
	ATycoonProp* Prop = bHit ? Cast<ATycoonProp>(Hit.GetActor()) : nullptr;
	if (const ACoolerActor* Cord = bHit ? Cast<ACoolerActor>(Hit.GetActor()) : nullptr) Prop = Cord->Strip;
	if (Prop && Prop->Cord && Prop->Cord == C->From) Prop = nullptr; // a cord doesn't see itself
	if (Prop && Prop->Type != EPropType::Outlet && Prop->Type != EPropType::Net) Prop = nullptr;
	if (C->Start)
	{
		// started at the outlet or the router: now it is looking for a machine
		Prop = nullptr;
		AActor* Dev = bHit ? Cast<ARackActor>(Hit.GetActor()) : nullptr;
		if (APCBuildActor* M = bHit ? Cast<APCBuildActor>(Hit.GetActor()) : nullptr) Dev = M->Rack ? (AActor*)M->Rack : (AActor*)M;
		FVector End = L + FRotationMatrix(Rot).TransformVector(FVector(38.f, 17.f, -24.f));
		FString Problem;
		const bool bTarget = Dev && TyCable::Takes(Dev, C->Kind);
		if (bTarget) End = TyCable::DevicePort(Dev, C->Kind).GetLocation();
		if (!C->Lay(End)) Problem = TEXT("There's no way to get the cable there.");
		else if (!C->Reaches(End)) Problem = FString::Printf(TEXT("Too short by %.1f m."), (C->LengthTo(End) - C->MaxLen) / 100.f);
		if (bTarget && TyCable::Find(GetWorld(), Dev, C->Kind)) Problem = FString::Printf(TEXT("This already has a %s cable."), PortName(C->Kind));
		const float Len = C->LengthTo(End);
		const bool bOk = Problem.IsEmpty();
		C->Rebuild(&End, bOk);
		if (bTarget) { const FTransform X = TyCable::DevicePort(Dev, C->Kind); MarkPort(&X, C->Kind, bOk); }
		else MarkPort(nullptr);
		const bool bRack = C->Kind == EPort::RackPower || C->Kind == EPort::Fiber;
		const FString L1 = !bOk ? Problem : bTarget ? FString(TEXT("[E] Plug it in")) : FString(bRack ? TEXT("Take the other end to a server rack") : TEXT("Take the other end to a finished PC"));
		Prompt = L1 + TEXT("\n") + FString::Printf(TEXT("%.1f of %.0f m   |   [G] Cancel"), Len / 100.f, C->MaxLen / 100.f);
		if ((WasInputKeyJustPressed(EKeys::E) || WasInputKeyJustPressed(EKeys::LeftMouseButton)) && Dev)
		{
			if (bOk && ConnectToDevice(C, Dev, Problem))
			{
				Route.Reset();
				MarkPort(nullptr);
				TySfx::Play(GetWorld(), TEXT("plug"));
				GM->SyncCables();
				GM->Notify(TEXT("Plugged in."));
			}
			else
			{
				TySfx::Play(GetWorld(), TEXT("error"));
				if (!Problem.IsEmpty()) GM->Notify(Problem);
			}
			return;
		}
		if (WasInputKeyJustPressed(EKeys::R) || WasInputKeyJustPressed(EKeys::RightMouseButton) || WasInputKeyJustPressed(EKeys::G) || WasInputKeyJustPressed(EKeys::Q) || WasInputKeyJustPressed(EKeys::Tab)) { MarkPort(nullptr); CancelRoute(); }
		return;
	}

	int32 Port = -1;
	// until you aim at a port, the free end is in your hand
	FVector End = L + FRotationMatrix(Rot).TransformVector(FVector(38.f, 17.f, -24.f));
	FString Problem;
	const ACoolerActor* Lead = Cast<ACoolerActor>(C->From);
	if (Prop)
	{
		if (Prop->bStrip && Lead && Lead->IsStrip()) Problem = TEXT("An extension cord only plugs into a wall outlet.");
		else if (TyCable::PropKind(Prop) != C->Kind) Problem = FString::Printf(TEXT("That's a %s port. This is a %s cable."), PortName(TyCable::PropKind(Prop)), PortName(C->Kind));
		else
		{
			Port = TyCable::FreePort(GetWorld(), Prop, Hit.ImpactPoint);
			if (Port < 0) Problem = TEXT("Every port here is taken.");
			else End = TyCable::PropPort(Prop, Port).GetLocation();
		}
	}
	// reach is measured the tightest way to the port you're aiming at, or to your hand
	const bool bLaid = Port >= 0 ? C->LayTo(Prop, Port) : C->Lay(End);
	if (Problem.IsEmpty() && !bLaid) Problem = TEXT("There's no way to get the cable there.");
	const float Len = C->LengthTo(End);
	if (Problem.IsEmpty() && !C->Reaches(End)) Problem = FString::Printf(TEXT("Too short by %.1f m. Move it closer to an outlet."), (Len - C->MaxLen) / 100.f);
	if (Problem.IsEmpty() && Port >= 0 && (C->Kind == EPort::RackPower || C->Kind == EPort::Fiber))
	{
		// the last stretch up to the port can't pass through a wall or furniture
		const FVector A = C->Trail.Num() ? C->Trail.Last() + FVector(0, 0, 25.f) : L;
		const FVector B = End + TyCable::PropPort(Prop, Port).GetRotation().GetForwardVector() * 5.f;
		FCollisionQueryParams W = Q;
		W.AddIgnoredActor(C->From);
		if (Prop) W.AddIgnoredActor(Prop);
		if (C->Kind == EPort::RackPower || C->Kind == EPort::Fiber)
			for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) W.AddIgnoredActor(*It);
		FHitResult Block;
		const FVector D = (B - A).GetSafeNormal();
		if (FVector::Dist(A, B) > 8.f && GetWorld()->LineTraceSingleByChannel(Block, A + D * 3.f, B - D * 3.f, ECC_Visibility, W))
			Problem = TEXT("Something's in the way.");
	}
	const bool bOk = Problem.IsEmpty();
	C->Rebuild(&End, bOk);
	if (Prop)
	{
		const FTransform X = TyCable::PropPort(Prop, FMath::Max(Port, 0));
		MarkPort(&X, TyCable::PropKind(Prop), bOk && Port >= 0);
	}
	else MarkPort(nullptr);

	const FString Meter = FString::Printf(TEXT("%.1f of %.0f m%s"), Len / 100.f, C->MaxLen / 100.f, bOk && Len > C->MaxLen * 0.93f ? TEXT("  -  pulled tight") : TEXT(""));
	FString L1;
	if (!bOk) L1 = Problem;
	else if (Port >= 0) L1 = TEXT("[E] Plug it in");
	else L1 = C->Kind == EPort::Fiber ? TEXT("Aim at the yellow fiber drop above the rack") : C->Kind == EPort::RackPower ? TEXT("Aim at the white tap box above the rack") : C->Kind == EPort::Ethernet ? TEXT("Walk the cable to the network box or a switch") : TEXT("Walk the cable to an outlet");
	Prompt = L1 + TEXT("\n") + Meter + TEXT("   |   [G] Cancel");

	const bool bUse = WasInputKeyJustPressed(EKeys::E), bClick = WasInputKeyJustPressed(EKeys::LeftMouseButton);
	if ((bUse || bClick) && Port >= 0 && bOk)
	{
		if (C->Connect(Prop, Port))
		{
			Route.Reset();
			MarkPort(nullptr);
			TySfx::Play(GetWorld(), TEXT("plug"));
			AActor* Dev = C->From;
			GM->SyncCables();
			if (APCBuildActor* M = Cast<APCBuildActor>(Dev))
				GM->Notify(!M->Outlet ? FString::Printf(TEXT("%s is online. It still needs a power cable."), *M->MachineName) : !M->Net ? FString::Printf(TEXT("%s has power. It still needs internet: run an ethernet cable to the network box."), *M->MachineName) : FString::Printf(TEXT("%s has power and internet."), *M->MachineName));
			else if (ARackActor* R = Cast<ARackActor>(Dev))
				GM->Notify(!R->Outlet ? TEXT("Fiber is in. The rack still needs its power feed.") : !R->Net ? TEXT("The rack has power. It still needs fiber for internet.") : TEXT("The rack has power and fiber."));
			else if (ACoolerActor* Fan = Cast<ACoolerActor>(Dev))
				GM->Notify(Fan->IsStrip() ? TEXT("The extension cord has power. Plug things into it like into any outlet.") : Fan->IsChiller() ? TEXT("The AC is running.") : TEXT("The fan is running."));
		}
		return;
	}
	if ((bUse || bClick) && Prop) { TySfx::Play(GetWorld(), TEXT("error")); return; }
	if (WasInputKeyJustPressed(EKeys::R) || WasInputKeyJustPressed(EKeys::RightMouseButton) || WasInputKeyJustPressed(EKeys::G) || WasInputKeyJustPressed(EKeys::Q) || WasInputKeyJustPressed(EKeys::Tab)) CancelRoute();
}

bool ATycoonPlayerController::UsePort(ATycoonGameMode* GM, ATycoonProp* P)
{
	const EPort K = TyCable::PropKind(P);
	const int32 Free = TyCable::FreePort(GetWorld(), P, FocusHit.ImpactPoint);
	// a loose cable goes back in first
	ACableActor* Loose = nullptr; float BestD = 900.f;
	for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
	{
		if (It->To || It->Kind != K || !IsValid(It->From) || It->IsActorBeingDestroyed()) continue;
		const float D = FVector::Dist(It->StartPort().GetLocation(), P->GetActorLocation());
		if (D < BestD) { BestD = D; Loose = *It; }
	}
	if (Loose && Free >= 0)
	{
		Loose->LayTo(P, Free);
		if (Loose->Connect(P, Free)) { TySfx::Play(GetWorld(), TEXT("plug")); GM->Notify(TEXT("Plugged back in.")); }
		else { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(TEXT("That cable doesn't reach this far.")); }
		GM->SyncCables();
		return true;
	}
	ACableActor* Best = nullptr; BestD = BIG_NUMBER;
	for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
	{
		if (It->To != P || It->IsActorBeingDestroyed()) continue;
		const float D = FVector::Dist(TyCable::PropPort(P, It->Port).GetLocation(), FocusHit.ImpactPoint);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (!Best) return false;
	const FName Id = Best->PartId;
	Best->From = nullptr; Best->To = nullptr;
	Best->Destroy();
	const FPartDef* BestD2 = FCatalog::Find(Id);
	if (!BestD2 || !TyHeat::IsCord(*BestD2)) HoldActor(APartActor::Spawn(GetWorld(), Id, FocusHit.ImpactPoint));
	TySfx::Play(GetWorld(), TEXT("plug"));
	GM->SyncCables();
	GM->Notify(TEXT("Cable unplugged."));
	return true;
}

bool ATycoonPlayerController::UseCardboard(ATycoonGameMode* GM)
{
	ACardboardActor* FK = Cast<ACardboardActor>(Focus);
	ACardboardActor* HK = Cast<ACardboardActor>(Held);
	if (HK)
	{
		ATycoonProp* FP = Cast<ATycoonProp>(Focus);
		if (FP && FP->Type == EPropType::Bin)
		{
			const int32 N = HK->Count;
			Held = nullptr;
			HK->Destroy();
			TySfx::Play(GetWorld(), TEXT("putdown"));
			GM->Notify(FString::Printf(TEXT("Recycled %d box%s."), N, N > 1 ? TEXT("es") : TEXT("")));
			return true;
		}
		if (FK && FK->Kind != ECardboard::Package)
		{
			if (FK->Kind == ECardboard::Empty) FK->Flatten();
			const int32 Take = FMath::Min(FK->Count, ACardboardActor::MaxStack - HK->Count);
			if (Take <= 0) { TySfx::Play(GetWorld(), TEXT("error")); GM->Notify(TEXT("That's as many as you can carry. Take them to the recycling bin.")); return true; }
			HK->Count += Take;
			HK->Half = HK->Half.ComponentMax(FK->Half);
			HK->Rebuild();
			FK->Count -= Take;
			if (FK->Count <= 0) FK->Destroy(); else FK->Rebuild();
			TySfx::Play(GetWorld(), TEXT("pickup"), 1.f, 0.1f);
			return true;
		}
		DropHeld();
		return true;
	}
	if (Held || !FK) return false;
	if (FK->Kind == ECardboard::Package) TyLayout::Unpack(GM, FK);
	else if (FK->Kind == ECardboard::Empty) FK->Flatten();
	else HoldActor(FK);
	return true;
}

void ATycoonPlayerController::Interact(ATycoonGameMode* GM)
{
	if (UseCardboard(GM)) return;
	if (StartCable(GM)) return;
	if (!Held)
		if (ACoolerActor* Fan = Cast<ACoolerActor>(Focus))
		{
			if (TyCable::Find(GetWorld(), Fan, EPort::Power)) { if (Fan->Strip) UsePort(GM, Fan->Strip); else RemoveLast(GM); return; }
			Route = ACableActor::Spawn(GetWorld(), Fan->CordId(), Fan);
			TySfx::Play(GetWorld(), TEXT("plug"));
			return;
		}
	if (APartActor* AC = Cast<APartActor>(Held))
	{
		const FPartDef* D = AC->bBoxed ? nullptr : FCatalog::Find(AC->PartId);
		ACoolerActor* In = TyHeat::WindowAC(GetWorld());
		const bool bAtWindow = D && TyHeat::WindowPart(*D) && GM->Stage == 0 && FocusHit.bBlockingHit
			&& (FVector::Dist(FocusHit.ImpactPoint, TyHeat::WindowSpot().GetLocation()) < 140.f || (In && Focus == In));
		// anywhere else it is put down like any other part
		if (bAtWindow)
		{
			const FTransform Spot = TyHeat::WindowSpot(D->Tag1 == TEXT("WinFan"));
			FName Out = NAME_None;
			if (In)
			{
				Out = In->PartId;
				TyCable::Disconnect(GetWorld(), In, false);
				In->Destroy();
			}
			ReleaseHeld();
			KillGhost();
			ACoolerActor::Spawn(GetWorld(), AC->PartId, Spot.GetLocation(), Spot.Rotator());
			AC->Destroy();
			GM->SyncCables();
			if (!Out.IsNone()) HoldActor(APartActor::Spawn(GetWorld(), Out, Spot.GetLocation()));
			TySfx::Play(GetWorld(), TEXT("install"));
			GM->Notify(TEXT("It's in. Press E on it to grab its plug, and take that to an outlet."));
			return;
		}
	}
	if (!Held)
		if (ATycoonProp* P = Cast<ATycoonProp>(Focus))
			if ((P->Type == EPropType::Outlet || P->Type == EPropType::Net) && UsePort(GM, P)) return;

	APartActor* HP = Cast<APartActor>(Held);
	ATycoonProp* FP = Cast<ATycoonProp>(Focus);
	APCBuildActor* FB = Cast<APCBuildActor>(Focus);
	APartActor* FA = Cast<APartActor>(Focus);
	ARackActor* FR = Cast<ARackActor>(Focus);
	if (!FR && FB) FR = FB->Rack;
	if (FR)
	{
		if (Held) { BeginRack(FR); return; }
		if (FB && FB->Rack)
		{
			if (FB->Patch == 3) { GM->Notify(TEXT("This server is cabled up. Press R to pull it out.")); return; }
			Patching = FB;
			PatchKind = FB->Patch & 2 ? 1 : 2;
			TySfx::Play(GetWorld(), TEXT("pickup"), 0.6f);
		}
		return;
	}
	if (Held)
	{
		if (HP && !HP->bBoxed && FB)
		{
			const FPartDef* D = FCatalog::Find(HP->PartId);
			if (FB->bFinished) { GM->Notify(TEXT("Open the case first (R).")); return; }
			if (D && D->Cat != EPartCat::Case)
			{
				const FString Err = FB->State.CanInstall(*D);
				if (!Err.IsEmpty()) { GM->Notify(Err); return; }
				EnterBuild(FB, HP);
				return;
			}
		}
		SetDownHeld();
		return;
	}
	if (FA)
	{
		if (FA->bBoxed)
		{
			FA->Unbox();
			GM->bUnboxed = true;
			if (const FPartDef* D = FCatalog::Find(FA->PartId)) GM->Notify(FString::Printf(TEXT("Unpacked %s."), *D->Label()));
		}
		HoldActor(FA);
		return;
	}
	if (FB)
	{
		if (!FB->bFinished) { EnterBuild(FB, nullptr); return; }
		GM->Unplug(FB);
		HoldActor(FB);
		return;
	}
	if (FP)
	{
		if (FP->Type == EPropType::Laptop) SetUI(true);
		else if (FP->Type == EPropType::Crah) GM->BuyCrah();
		else if (FP->Type == EPropType::Breaker) GM->ResetBreaker();
	}
}

bool ATycoonPlayerController::TickPatch(ATycoonGameMode* GM)
{
	APCBuildActor* N = Patching.Get();
	if (!PatchKind) return false;
	if (!N || !N->Rack || Held || (N->Patch & PatchKind)) { PatchKind = 0; Patching.Reset(); return false; }
	ARackActor* Rk = N->Rack;
	FVector Eye; FRotator Look;
	GetPlayerViewPoint(Eye, Look);
	const APCBuildActor* HitB = Cast<APCBuildActor>(Focus);
	const bool bOnRack = FocusHit.bBlockingHit && (Focus == Rk || (HitB && HitB->Rack == Rk));
	const FVector End = Rk->GetActorTransform().InverseTransformPosition(bOnRack ? FVector(FocusHit.ImpactPoint) : Eye + Look.Vector() * 70.f);
	const bool bFits = bOnRack && ARackActor::LeadFitsAt(PatchKind, End);
	FString Line = PatchKind == 2
		? (bFits ? TEXT("[E] Plug it into the switch     [R] Put it back") : TEXT("Take the network cable up to the switch at the top     [R] Put it back"))
		: (bFits ? TEXT("[E] Plug it into the power strip     [R] Put it back") : TEXT("Take the power cable to the strip on the right     [R] Put it back"));
	Prompt = Line + TEXT("\n") + N->MachineName;
	const bool bCancel = WasInputKeyJustPressed(EKeys::R) || WasInputKeyJustPressed(EKeys::Escape) || FVector::Dist(Eye, Rk->GetActorLocation()) > 500.f;
	if (bCancel) { Rk->ShowLead(0, 0, nullptr); PatchKind = 0; Patching.Reset(); return true; }
	Rk->ShowLead(N->RackSlot, PatchKind, &End);
	if ((WasInputKeyJustPressed(EKeys::E) || WasInputKeyJustPressed(EKeys::LeftMouseButton)) && bFits)
	{
		N->Patch |= PatchKind;
		Rk->ShowLead(0, 0, nullptr);
		Rk->Rebuild();
		N->Rebuild();
		TySfx::Play(GetWorld(), TEXT("plug"));
		GM->Notify(N->Patch == 3 ? FString::Printf(TEXT("%s is cabled up. Now press its power button."), *N->MachineName) : PatchKind == 2 ? FString(TEXT("Network is in. Now its power cable.")) : FString(TEXT("Power is in. Now its network cable.")));
		GM->SyncCables();
		PatchKind = 0;
		Patching.Reset();
	}
	return true;
}

void ATycoonPlayerController::RemoveLast(ATycoonGameMode* GM)
{
	if (ACoolerActor* Fan = Held ? nullptr : Cast<ACoolerActor>(Focus))
	{
		TyCable::Disconnect(GetWorld(), Fan, false);
		Fan->DropStrip();
		const FName Id = Fan->PartId;
		const FVector At = Fan->GetActorLocation();
		Fan->Destroy();
		GM->SyncCables();
		HoldActor(APartActor::Spawn(GetWorld(), Id, At));
		return;
	}
	if (ARackActor* R = Held ? nullptr : Cast<ARackActor>(Focus))
	{
		TArray<APCBuildActor*> N = R->Nodes();
		if (N.Num() > 0) { APCBuildActor* Top = N.Last(); R->Unmount(Top); HoldActor(Top); }
		else if (R->bSwitch)
		{
			R->bSwitch = false;
			R->Rebuild();
			HoldActor(APartActor::Spawn(GetWorld(), R->SwitchId, R->GetActorLocation() + FVector(0, 0, 180)));
			R->SwitchId = FName("net_switch");
		}
		else if (R->bLiquid)
		{
			R->bLiquid = false;
			R->Rebuild();
			HoldActor(APartActor::Spawn(GetWorld(), FName("rack_liquid"), R->GetActorLocation() + FVector(0, 0, 180)));
		}
		else
		{
			const FVector At = R->GetActorLocation();
			TyCable::Disconnect(GetWorld(), R, true);
			R->Destroy();
			HoldActor(APartActor::Spawn(GetWorld(), FName("rack_42"), At));
		}
		return;
	}
	APCBuildActor* B = Cast<APCBuildActor>(Held ? Held : Focus);
	if (!B) return;
	if (B->Rack) { B->Rack->Unmount(B); HoldActor(B); return; }
	if (B->bFinished)
	{
		GM->Unplug(B);
		B->OpenCase();
		GM->Notify(TEXT("Case opened. You pulled its cables out first."));
		return;
	}
	if (Held) return;
	FName Id;
	if (B->RemoveLast(Id))
	{
		APartActor* P = APartActor::Spawn(GetWorld(), Id, B->GetActorLocation() + FVector(0, 0, 60));
		HoldActor(P);
		GM->Notify(TEXT("Removed the last part."));
	}
	else
	{
		const FName CaseId = B->State.Case;
		B->Destroy();
		HoldActor(APartActor::Spawn(GetWorld(), CaseId, FVector(0, 0, 100000)));
	}
}

void ATycoonPlayerController::PlayerTick(float DT)
{
	TyProf::FScope Prof(TEXT("Player"));
	Super::PlayerTick(DT);
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!bCoverChecked)
	{
		bCoverChecked = true;
		if (!FString(FCommandLine::Get()).Contains(TEXT("-Dt")) || FParse::Param(FCommandLine::Get(), TEXT("DtOpen"))) ShowCover(bSkipMainMenu);
	}
	if (!GM || !GetPawn()) return;
	const ATycoonHUD* MenuHud = Cast<ATycoonHUD>(GetHUD());
	if (!bMenuOffered && MenuHud && MenuHud->WebReady())
	{
		bMenuOffered = true;
		LoadSettings();
		const bool bScripted = FString(FCommandLine::Get()).Contains(TEXT("-Dt")) && !FParse::Param(FCommandLine::Get(), TEXT("DtOpen"));
		if (!bScripted && !bSkipMainMenu) OpenMenu(1);
		bSkipMainMenu = false;
	}
	TickMenuView();
	if (TickCover()) return; // before the menu check: it is also what takes the cover off the menu
	if (Menu != 0)
	{
		if (Menu == 2 && WasInputKeyJustPressed(EKeys::Escape)) MenuCommand(TEXT("resume"));
		return;
	}
	if (WasInputKeyJustPressed(EKeys::Escape) && !bUIOpen && !Build.bActive() && !Route.IsValid() && MenuHud && MenuHud->WebReady()) { OpenMenu(2); return; }
	if (WasInputKeyJustPressed(EKeys::F1)) bHelp = !bHelp;
	if (WasInputKeyJustPressed(EKeys::M) && !bUIOpen) { TySfx::ToggleMute(); GM->Notify(TySfx::IsMuted() ? TEXT("Sound off. Press M to turn it back on.") : TEXT("Sound on.")); }
	if (WasInputKeyJustPressed(EKeys::F7))
	{
		GM->bCheapLight = !GM->bCheapLight;
		GM->ApplyLook();
		GM->Notify(GM->bCheapLight ? TEXT("Lighting: new (cheaper)") : TEXT("Lighting: old (Lumen)"));
	}
	if (WasInputKeyJustPressed(EKeys::F6))
	{
		TyLookToggleTextures(GetWorld());
		GM->Notify(TyLookTextures() ? TEXT("Textures: on") : TEXT("Textures: off"));
	}
	if (WasInputKeyJustPressed(EKeys::F9)) { GM->Cash += 100000; GM->Notify(TEXT("[cheat] +$100,000")); }
	if (WasInputKeyJustPressed(EKeys::F10)) { GM->Cash += GM->UpgradeCost(); if (GM->Stage < 2) GM->Upgrade(); }
	if (WasInputKeyJustPressed(EKeys::LeftBracket)) Sens = FMath::Max(0.05f, Sens - 0.05f);
	if (WasInputKeyJustPressed(EKeys::RightBracket)) Sens += 0.05f;

	if (WasInputKeyJustPressed(EKeys::F8) && !Held && !bUIOpen && !Build.bActive())
	{
		const FVector Fw = FRotator(0, GetControlRotation().Yaw, 0).Vector();
		FVector At = GetPawn()->GetActorLocation() + Fw * 140.f;
		At.Z = GM->CurRoom().Origin.Z + 0.5f;
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), At, FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Fw.X, -Fw.Y)), 0));
		int32 i = 0;
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")})
			APartActor::Spawn(GetWorld(), FName(Id), At + FVector(0, 0, 0) + FRotator(0, i++ * 50.f, 0).Vector() * 95.f);
		for (int32 k = 0; k < 2; k++)
			APartActor::Spawn(GetWorld(), FName(k ? "cable_net_10" : "cable_power_5"), At + FRotator(0, i++ * 50.f, 0).Vector() * 95.f);
		GM->Notify(TEXT("[cheat] a case and a full set of parts"));
		EnterBuild(B, nullptr);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::F4) && !Held && !bUIOpen && !Build.bActive())
	{
		if (GM->Stage < 2) GM->Notify(TEXT("[cheat] the server kit needs the datacenter. Press F10 until you are there."));
		else
		{
			const FVector O = GM->CurRoom().Origin;
			const FVector At = O + FVector(-850, 40, 0.5f);
			GetPawn()->SetActorLocation(At + FVector(0, -230, 92));
			SetControlRotation(FRotator(-25, 90, 0));
			const TCHAR* Ids[] = {TEXT("rack_42"), TEXT("net_switch"), TEXT("case_node"), TEXT("mb_server"), TEXT("cpu_epyc"), TEXT("cool_sp5"),
				TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("sto_6"),
				TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"),
				TEXT("psu_srv"), TEXT("psu_srv"), TEXT("psu_srv")};
			for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); i++)
				APartActor::Spawn(GetWorld(), FName(Ids[i]), At + FVector(-250 + (i % 6) * 75.f, (i / 6) * 75.f, 0), FRotator::ZeroRotator, i < 3);
			for (int32 i = 0; i < 2; i++)
				APartActor::Spawn(GetWorld(), FName(i ? "cable_fiber_10" : "cable_rack_10"), At + FVector(-330, i * 50.f, 0));
			GM->Notify(TEXT("[cheat] a rack, a switch, cables and everything for one 8x H100 server"));
		}
	}
	TickTweens(DT);
	TickZoom(DT);
	TickHeld(DT);
	if (Build.bActive()) { TickBuild(DT); return; }
	if (bUIOpen)
	{
		KillGhost();
		const ATycoonHUD* WebHud = Cast<ATycoonHUD>(GetHUD());
		const bool bWeb = WebHud && WebHud->WebReady();
		if (App == 2 && !bWeb) TickTerminal();
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Tab) || (App != 2 && !bWeb && WasInputKeyJustPressed(EKeys::E))) SetUI(false);
		if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) Scroll = FMath::Max(0, Scroll - 1);
		if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) Scroll++;
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			float X, Y;
			if (GetMousePosition(X, Y))
				if (ATycoonHUD* H = Cast<ATycoonHUD>(GetHUD())) H->Click(X, Y);
		}
		return;
	}


	const FRotator YawRot(0, GetControlRotation().Yaw, 0);
	const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	const float F = (IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
	const float R = (IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	GetPawn()->AddMovementInput(Fwd, F);
	GetPawn()->AddMovementInput(Right, R);
	if (ACharacter* Ch = Cast<ACharacter>(GetPawn()))
	{
		Ch->GetCharacterMovement()->MaxWalkSpeed = IsInputKeyDown(EKeys::LeftShift) ? 480.f : 260.f;
		if (WasInputKeyJustPressed(EKeys::SpaceBar)) Ch->Jump();
		static float Stride = 0.f;
		if (Ch->GetCharacterMovement()->IsMovingOnGround())
		{
			Stride += Ch->GetVelocity().Size2D() * DT;
			if (Stride > 115.f)
			{
				Stride = 0.f;
				static const TCHAR* Steps[] = {TEXT("step1"), TEXT("step2"), TEXT("step3")};
				TySfx::Play(GetWorld(), Steps[FMath::RandRange(0, 2)], 0.8f, 0.08f);
			}
		}
	}

	FVector L; FRotator Rot;
	GetPlayerViewPoint(L, Rot);
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Focus), false, GetPawn());
	if (Held) P.AddIgnoredActor(Held);
	Focus = nullptr;
	FocusHit = FHitResult();
	if (LookAt(GetWorld(), L, L + Rot.Vector() * 320.f, P, Hit)) { Focus = Hit.GetActor(); FocusHit = Hit; }
	// an extension cord is one thing: with a cable in your hand you mean its sockets, otherwise the cord itself
	if (ATycoonProp* S = Cast<ATycoonProp>(Focus)) { if (S->Cord && !HoldsCable()) Focus = S->Cord; }
	else if (ACoolerActor* C = Cast<ACoolerActor>(Focus)) { if (C->Strip && HoldsCable()) Focus = C->Strip; }
	// looking at a cable box is enough to take a cable out of it
	if (Hit.bBlockingHit && !Held && !Cast<APartActor>(Focus))
		if (ATycoonGameMode* Mode = GetWorld()->GetAuthGameMode<ATycoonGameMode>())
			if (APartActor* Coil = TyLayout::CableAt(GetWorld(), Mode->CurRoom(), Hit.ImpactPoint)) Focus = Coil;

	if (Route.IsValid()) { KillGhost(); TickRoute(GM); return; }
	if (TickPatch(GM)) return;
	TickGhost();
	UpdatePrompt(GM);
	if (!Route.IsValid()) MarkHeldCable();
	if (!Held)
		if (APCBuildActor* PB = Cast<APCBuildActor>(Focus))
			if (PB->bFinished && (PB->LookNow() & 2))
			{
				bool bPress = WasInputKeyJustPressed(EKeys::F);
				if (!bPress && WasInputKeyJustPressed(EKeys::LeftMouseButton))
				{
					FVector Eye; FRotator Look;
					GetPlayerViewPoint(Eye, Look);
					bPress = FMath::PointDistToLine(PB->PowerButton(), Look.Vector(), Eye) < 8.f;
				}
				if (bPress)
				{
					PB->bOn = !PB->bOn;
					PB->Rebuild();
					TySfx::Play(GetWorld(), PB->bOn ? TEXT("boot") : TEXT("reset"));
					GM->Notify(!PB->bOn ? FString::Printf(TEXT("%s is off."), *PB->MachineName) : PB->Net || PB->Rack ? FString::Printf(TEXT("%s is on."), *PB->MachineName) : FString::Printf(TEXT("%s works. Plug in internet and it can start earning."), *PB->MachineName));
				}
			}
	if (WasInputKeyJustPressed(EKeys::E) || (Held && WasInputKeyJustPressed(EKeys::LeftMouseButton))) Interact(GM);
	if (WasInputKeyJustPressed(EKeys::R)) RemoveLast(GM);
	if (WasInputKeyJustPressed(EKeys::G) || WasInputKeyJustPressed(EKeys::Q)) DropHeld();
	if (WasInputKeyJustPressed(EKeys::Tab)) { if (ATycoonProp* FP = Cast<ATycoonProp>(Focus)) if (FP->Type == EPropType::Laptop) SetUI(true); }
}

// ---------------------------------------------------------------- HUD

void ATycoonHUD::BeginPlay()
{
	Super::BeginPlay();
	WebUI = NewObject<UTycoonUI>(this);
	WebUI->Init(Cast<ATycoonPlayerController>(GetOwningPlayerController()));
}

void ATycoonHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (WebUI) WebUI->Shutdown();
	Super::EndPlay(Reason);
}

bool ATycoonHUD::WebReady() const { return WebUI && WebUI->IsReady(); }

void ATycoonHUD::Rect(float X, float Y, float W, float H, FLinearColor C)
{
	DrawRect(C, X * S, Y * S, W * S, H * S);
}

void ATycoonHUD::Txt(const FString& T, float X, float Y, FLinearColor C, float Scale)
{
	DrawText(T, C, X * S, Y * S, Font, Scale * S * 1.15f, false);
}

void ATycoonHUD::Button(const FString& Label, float X, float Y, float W, float H, FLinearColor C, TFunction<void()> Fn, bool bEnabled)
{
	Rect(X, Y, W, H, bEnabled ? C : FLinearColor(0.15f, 0.15f, 0.17f, 1.f));
	float TW = 0, TH = 0;
	GetTextSize(Label, TW, TH, Font, S * 1.1f);
	DrawText(Label, bEnabled ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f), X * S + (W * S - TW) * 0.5f, Y * S + (H * S - TH) * 0.5f, Font, S * 1.1f, false);
	if (bEnabled) Btns.Add({X * S, Y * S, W * S, H * S, Fn});
}

void ATycoonHUD::Click(float X, float Y)
{
	for (int32 i = Btns.Num() - 1; i >= 0; i--)
	{
		const FBtn& B = Btns[i];
		if (X >= B.X && X <= B.X + B.W && Y >= B.Y && Y <= B.Y + B.H)
		{
			if (B.Fn) B.Fn();
			return;
		}
	}
}

// The name of the PC you are looking at, floating over it. Drawn on the screen, so nothing in the room hides it.
void ATycoonHUD::DrawName(ATycoonPlayerController* PC)
{
	Named = nullptr;
	if (PC->bUIOpen || PC->bShowMouseCursor) return;
	FVector L; FRotator Rot;
	PC->GetPlayerViewPoint(L, Rot);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PCName), false, PC->GetPawn());
	if (PC->Held) Q.AddIgnoredActor(PC->Held);
	FHitResult Hit;
	if (!LookAt(GetWorld(), L, L + Rot.Vector() * 900.f, Q, Hit)) return;
	APCBuildActor* M = Cast<APCBuildActor>(Hit.GetActor());
	if (const ARackActor* Rack = Cast<ARackActor>(Hit.GetActor()))
	{
		// servers sit inside the rack: the one level with where you look
		float Best = 8.f;
		for (APCBuildActor* N : Rack->Nodes())
		{
			const float D = FMath::Abs(N->Box->Bounds.Origin.Z - Hit.ImpactPoint.Z);
			if (D < Best) { Best = D; M = N; }
		}
	}
	if (!M || !M->bFinished || M->MachineName.IsEmpty()) return;
	const FBoxSphereBounds Bo = M->Box->Bounds;
	const FVector P = Project(Bo.Origin + FVector(0, 0, Bo.BoxExtent.Z + (M->Rack ? 3.f : 9.f)), true);
	if (P.Z <= 0.f) return;
	Named = M;
	const FText Name = FText::FromString(M->Handle());
	UFont* Roboto = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")); // the canvas only draws fonts that are assets
	const FSlateFontInfo F(Roboto, FMath::RoundToInt(24 * S), FName("Bold"));
	const FVector2D At(P.X, FMath::Max(P.Y, 40.f * S));
	FCanvasTextItem T(At, Name, F, FLinearColor::White);


	T.bCentreX = T.bCentreY = true;
	// inked, like the rest of the HUD: the same word in black all the way round it first
	T.SetColor(FLinearColor(0.003f, 0.003f, 0.004f));
	for (int32 k = 0; k < 16; k++)
	{
		T.Position = At + FVector2D(FMath::Cos(k * UE_PI / 8.f), FMath::Sin(k * UE_PI / 8.f)) * 3.5f * S;
		Canvas->DrawItem(T);
	}
	T.Position = At + FVector2D(5.f * S, 5.f * S);
	Canvas->DrawItem(T);
	T.Position = At;
	T.SetColor(FLinearColor::White);

	Canvas->DrawItem(T);
}

void ATycoonHUD::DrawHUD()
{
	TyProf::FScope Prof(TEXT("HUD"));
	Super::DrawHUD();
	if (!Canvas) return;
	Btns.Reset();
	S = Canvas->SizeY / 1080.f;
	Font = GEngine->GetMediumFont();
	ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetOwningPlayerController());
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!PC || !GM) return;
	if (WebUI) WebUI->Update();
	if (PC->Build.bActive()) { DrawBuild(GM, PC); return; }
	DrawName(PC);
	if (WebReady()) return;
	if (PC->bUIOpen) { DrawLaptop(GM, PC); return; }
	DrawStatus(GM, PC);
	// crosshair
	const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f;
	DrawRect(FLinearColor(1, 1, 1, 0.9f), CX - 2, CY - 2, 4, 4);
	// prompt
	FString L1, L2;
	PC->Prompt.Split(TEXT("\n"), &L1, &L2);
	float TW, TH;
	if (!L1.IsEmpty())
	{
		GetTextSize(L1, TW, TH, Font, S);
		DrawRect(FLinearColor(0, 0, 0, 0.55f), CX - TW * 0.5f - 12 * S, CY + 50 * S, TW + 24 * S, TH + 10 * S);
		DrawText(L1, FLinearColor(1, 0.95f, 0.6f), CX - TW * 0.5f, CY + 54 * S, Font, S, false);
	}
	if (!L2.IsEmpty())
	{
		GetTextSize(L2, TW, TH, Font, S * 0.8f);
		DrawRect(FLinearColor(0, 0, 0, 0.45f), CX - TW * 0.5f - 12 * S, CY + 90 * S, TW + 24 * S, TH + 8 * S);
		DrawText(L2, FLinearColor(0.85f, 0.9f, 1.f), CX - TW * 0.5f, CY + 93 * S, Font, S * 0.8f, false);
	}
	if (PC->bHelp) DrawHelp(Canvas->SizeX / S * 0.5f - 330, 220);
}

void ATycoonHUD::DrawHelp(float X, float Y)
{
	Rect(X, Y, 660, 470, FLinearColor(0.02f, 0.03f, 0.05f, 0.92f));
	Txt(TEXT("CONTROLS"), X + 20, Y + 14, FLinearColor(1, 0.9f, 0.4f), 1.2f);
	const TCHAR* Lines[] = {
		TEXT("WASD move, Shift run, Space jump, mouse look"),
		TEXT("E  interact / pick up / place / install"),
		TEXT("E on an open case  build mode: pick a part, do the steps, POWER ON"),
		TEXT("R  remove last part, or open a finished case"),
		TEXT("G or Q  drop what you hold"),
		TEXT("Tab / E on the laptop  open the laptop"),
		TEXT("Esc / Tab  close the laptop     F1  toggle this help"),
		TEXT("[ and ]  mouse sensitivity     Cheats: F4 server kit, F8 PC kit, F9 +$100k, F10 next location"),
		TEXT(""),
		TEXT("ORDER parts on the laptop. They arrive in boxes at the door / dock."),
		TEXT("Unpack (E), put a case down ANYWHERE, then add board, CPU,"),
		TEXT("cooler, RAM, drive, PSU (+ GPU if CPU has no iGPU)."),
		TEXT("Desktop parts go in PCs and server parts go in servers. Also check board size,"),
		TEXT("PSU wattage. POWER ON tests it. Wrong parts fail like real life."),
		TEXT("To earn it needs POWER and INTERNET. Hold a cable, E on the PC, walk it to"),
		TEXT("the outlet or network box, and press E to plug it in."),
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); i++) Txt(Lines[i], X + 20, Y + 56 + i * 25, FLinearColor(0.9f, 0.92f, 1.f), 0.9f);
}

void ATycoonHUD::DrawStatus(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	Rect(10, 10, 430, 150, FLinearColor(0, 0, 0, 0.55f));
	Txt(Money(GM->Cash), 24, 14, FLinearColor(0.5f, 1.f, 0.6f), 1.6f);
	Txt(FString::Printf(TEXT("income +$%.2f/s   power -$%.2f/s"), GM->TotalIncome, GM->PowerCost), 24, 62, FLinearColor::White, 0.85f);
	const float Frac = GM->Capacity() > 0 ? GM->TotalWatts / GM->Capacity() : 0.f;
	Txt(FString::Printf(TEXT("Power %.0fW / %.0fW%s"), GM->TotalWatts, GM->Capacity(), GM->bTripped ? TEXT("  BREAKER TRIPPED") : TEXT("")), 24, 88,
		GM->bTripped ? FLinearColor(1, 0.3f, 0.2f) : Frac > 0.85f ? FLinearColor(1, 0.8f, 0.2f) : FLinearColor(0.8f, 0.9f, 1.f), 0.85f);
	Txt(FString::Printf(TEXT("%s    %.3f GRG coins @ $%.0f"), *GM->StageName(), GM->Coins, GM->CoinPrice()), 24, 114, FLinearColor(0.7f, 0.75f, 0.85f), 0.75f);
	// objective
	Rect(470, 10, 980, 44, FLinearColor(0.05f, 0.07f, 0.15f, 0.7f));
	Txt(FString::Printf(TEXT("GOAL: %s"), *GM->Objective()), 484, 18, FLinearColor(1.f, 0.92f, 0.5f), 0.8f);
	// messages
	const double Now = GetWorld()->GetTimeSeconds();
	float Y = 64;
	for (int32 i = GM->Msgs.Num() - 1; i >= 0 && Y < 360; i--)
	{
		const double Age = Now - GM->Msgs[i].Time;
		if (Age > 12.0) continue;
		const float A = Age > 9.0 ? (float)(12.0 - Age) / 3.f : 1.f;
		Rect(1100, Y, 800, 30, FLinearColor(0, 0, 0, 0.5f * A));
		Txt(GM->Msgs[i].Text, 1110, Y + 3, FLinearColor(1, 1, 1, A), 0.8f);
		Y += 34;
	}
	if (PC->Held)
	{
		FString H;
		if (APartActor* P = Cast<APartActor>(PC->Held)) { if (const FPartDef* D = FCatalog::Find(P->PartId)) H = D->Label(); }
		else if (APCBuildActor* B = Cast<APCBuildActor>(PC->Held)) H = B->bFinished ? B->MachineName : TEXT("Unfinished PC");
		Rect(10, 1030, 500, 40, FLinearColor(0, 0, 0, 0.55f));
		Txt(FString::Printf(TEXT("Holding: %s"), *H), 24, 1038, FLinearColor::White, 0.85f);
	}
	Txt(TEXT("F1 help"), 1830, 1048, FLinearColor(0.7f, 0.7f, 0.7f), 0.7f);
}

