#include "TycoonHeat.h"
#include "TycoonCables.h"
#include "TycoonBoxes.h"
#include "TycoonLayout.h"
#include "TycoonGame.h"
#include "TycoonSound.h"
#include "TycoonActors.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace TyHeat
{
	float Settles(float MachineWatts, int32 Fans, int32 ACs)
	{
		// the walls shed 110 W per degree by themselves (two or three desktops are fine), every fan adds 60, and an AC pumps 2500 W straight outside
		const float PerDegree = 110.f + 60.f * FMath::Min(Fans, 4);
		return Outside + FMath::Max(0.f, MachineWatts - 2500.f * ACs) / PerDegree;
	}

	float SettlesWarehouse(float MachineWatts, int32 BoxFans, int32 DrumFans, int32 WindowACs, int32 FloorACs)
	{
		const float PerDegree = 260.f + 18.f * FMath::Min(BoxFans, 4) + 160.f * FMath::Min(DrumFans, 6);
		return Outside + FMath::Max(0.f, MachineWatts - 1800.f * WindowACs - 9000.f * FloorACs) / PerDegree;
	}

	float HallCapacity(int32 Units)
	{
		return 40000.f + 100000.f * FMath::Min(Units, 8) + 200000.f * FMath::Max(0, Units - 8);
	}

	float SettlesHall(float AirWatts, int32 Units)
	{
		// fine up to what the cooling units can take, then it climbs fast
		const float R = AirWatts / HallCapacity(Units);
		return FMath::Min(R <= 1.f ? Outside + 10.f * R : Comfort + 30.f * (R - 1.f), 60.f);
	}

	float Earn(float Temp)
	{
		return FMath::Lerp(1.f, MinEarn, FMath::Clamp((Temp - Comfort) / (Worst - Comfort), 0.f, 1.f));
	}

	bool IsCord(const FPartDef& D)
	{
		return D.Cat == EPartCat::Cable && D.Tag2 == TEXT("Cord");
	}

	FTransform WindowSpot(bool bFan)
	{
		if (bFan) return FTransform(FRotator::ZeroRotator, FVector(357, 135, 124.5f));
		return FTransform(FRotator(0, 180, 0), FVector(346, 135, 126));
	}

	ACoolerActor* WindowAC(UWorld* W)
	{
		for (TActorIterator<ACoolerActor> It(W); It; ++It)
			if (It->InWindow() && !It->IsActorBeingDestroyed()) return *It;
		return nullptr;
	}
}

// ---------------------------------------------------------------- fans and AC

ACoolerActor::ACoolerActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Pivot);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Spin = CreateDefaultSubobject<USceneComponent>(TEXT("Spin"));
	Spin->SetupAttachment(Pivot);
}

ACoolerActor* ACoolerActor::Spawn(UWorld* W, FName Id, const FVector& Loc, const FRotator& Rot)
{
	const FPartDef* D = FCatalog::Find(Id);
	if (!D || D->Cat != EPartCat::Cooling || D->Tag1.IsEmpty()) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACoolerActor* A = W->SpawnActor<ACoolerActor>(ACoolerActor::StaticClass(), FTransform(Rot, Loc), P);
	A->PartId = Id;
	A->Vis.Init(A, A->Pivot, true);
	const TMap<FName, FLinearColor> None;
	if (A->IsStrip())
	{
		A->Vis.AddMesh(TEXT("/Game/Props/SM_P_PowerStrip.SM_P_PowerStrip"), FTransform::Identity, None);
		A->Box->SetBoxExtent(FVector(4, 19, 2));
		A->Box->SetRelativeLocation(FVector(0, 0, 2));
		if (ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>())
		{
			FRoom& Rm = GM->Rooms[GM->Stage];
			ATycoonProp* S = ATycoonProp::Spawn(W, EPropType::Outlet, Loc, FVector(3.5f, 16, 4), FVector(4, 0, 0));
			S->bStrip = true; S->Cord = A; S->Sockets = 4; S->Cap = 1.0e9f; S->Facing = FVector(0, 0, 1);
			S->RoomIndex = GM->Stage;
			S->OutletId = Rm.Outlets.Num() + 1;
			S->bTripped = true;
			S->AttachToActor(A, FAttachmentTransformRules::KeepWorldTransform);
			S->SetActorLocationAndRotation(A->GetActorTransform().TransformPosition(FVector(0, 0, 4.6f)),
				FRotationMatrix::MakeFromXY(FVector(0, 0, 1), Rot.RotateVector(FVector(0, 1, 0))).Rotator());
			Rm.Outlets.Add(S);
			A->Strip = S;
		}
	}
	else if (A->IsAC())
	{
		A->Vis.AddMesh(TEXT("/Game/Props/SM_P_WindowAC.SM_P_WindowAC"), FTransform::Identity, None);
		A->Box->SetBoxExtent(FVector(13, 30, 19));
		A->Box->SetRelativeLocation(FVector(13, 0, 19));
	}
	else if (D->Tag1 == TEXT("FloorAC"))
	{
		A->Vis.AddMesh(TEXT("/Game/Props/SM_P_FloorAC.SM_P_FloorAC"), FTransform::Identity, None);
		A->Box->SetBoxExtent(FVector(30, 38, 90));
		A->Box->SetRelativeLocation(FVector(0, 0, 90));
	}
	else if (A->IsDrum())
	{
		A->Vis.AddMesh(TEXT("/Game/Props/SM_P_DrumFan.SM_P_DrumFan"), FTransform::Identity, None);
		A->Spin->SetRelativeLocation(FVector(0, 0, 58));
		A->BladeVis.Init(A, A->Spin, true);
		A->BladeVis.AddMesh(TEXT("/Game/Props/SM_P_DrumBlades.SM_P_DrumBlades"), FTransform::Identity, None);
		A->Box->SetBoxExtent(FVector(25, 53, 52));
		A->Box->SetRelativeLocation(FVector(0, 0, 52));
	}
	else
	{
		A->Vis.AddMesh(TEXT("/Game/Props/SM_P_BoxFan.SM_P_BoxFan"), FTransform::Identity, None);
		A->Spin->SetRelativeLocation(FVector(1.5f, 0, 28));
		A->BladeVis.Init(A, A->Spin, true);
		A->BladeVis.AddMesh(TEXT("/Game/Props/SM_P_FanBlades.SM_P_FanBlades"), FTransform::Identity, None);
		A->Box->SetBoxExtent(FVector(9, 25, 27));
		A->Box->SetRelativeLocation(FVector(0, 0, 27));
		if (A->IsWinFan())
		{
			// the panels that slide out to fill the rest of the window
			for (int32 s = -1; s <= 1; s += 2)
			{
				A->Vis.Box(FVector(0, s * 49.f, 28), FVector(3, 48, 56), FLinearColor(0.82f, 0.83f, 0.8f), 0.f, 0.5f);
				for (int32 k = 0; k < 4; k++) A->Vis.Box(FVector(-1.8f, s * 49.f, 10 + k * 12.f), FVector(0.8f, 42, 1.4f), FLinearColor(0.6f, 0.61f, 0.6f), 0.f, 0.5f);
			}
			A->Vis.Box(FVector(0, 0, 57.5f), FVector(3, 146, 3), FLinearColor(0.82f, 0.83f, 0.8f), 0.f, 0.5f);
		}
	}
	return A;
}

bool ACoolerActor::IsStrip() const
{
	const FPartDef* D = FCatalog::Find(PartId);
	return D && D->Tag1 == TEXT("Strip");
}

void ACoolerActor::DropStrip()
{
	if (!Strip) return;
	UWorld* W = GetWorld();
	TArray<AActor*> Plugged;
	for (TActorIterator<ACableActor> It(W); It; ++It)
		if (It->To == Strip && !It->IsActorBeingDestroyed() && It->From)
		{
			const FName Id = It->PartId;
			APartActor* Coil = APartActor::Spawn(W, Id, GetActorLocation() + FVector(0, 0, 5));
			FTransform Home;
			if (ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>())
				if (Coil && TyLayout::PutAway(W, GM->CurRoom(), Coil, Home)) Coil->SetActorTransform(Home);
			It->From = nullptr; It->To = nullptr;
			It->Destroy();
		}
	if (ATycoonGameMode* GM = W->GetAuthGameMode<ATycoonGameMode>())
		for (FRoom& Rm : GM->Rooms) Rm.Outlets.Remove(Strip);
	Strip->Destroy();
	Strip = nullptr;
}

bool ACoolerActor::IsWinFan() const
{
	const FPartDef* D = FCatalog::Find(PartId);
	return D && D->Tag1 == TEXT("WinFan");
}

bool ACoolerActor::IsAC() const
{
	const FPartDef* D = FCatalog::Find(PartId);
	return D && D->Tag1 == TEXT("AC");
}

bool ACoolerActor::IsChiller() const
{
	const FPartDef* D = FCatalog::Find(PartId);
	return D && (D->Tag1 == TEXT("AC") || D->Tag1 == TEXT("FloorAC"));
}

bool ACoolerActor::IsDrum() const
{
	return PartId == TEXT("fan_drum");
}

bool ACoolerActor::IsOn() const
{
	return IsValid(Outlet) && !Outlet->bTripped;
}

float ACoolerActor::Watts() const
{
	const FPartDef* D = FCatalog::Find(PartId);
	return D ? D->Watts : 0.f;
}

FName ACoolerActor::CordId() const
{
	return FName(IsChiller() ? "cord_ac" : "cord_fan");
}

FTransform ACoolerActor::CordPort() const
{
	if (IsStrip())
	{
		const FTransform S = GetActorTransform();
		return FTransform(FRotationMatrix::MakeFromX(S.TransformVectorNoScale(FVector(0, -1, 0))).ToQuat(), S.TransformPosition(FVector(0, -20.f, 2)));
	}
	const FVector At = IsAC() ? FVector(16, 24, -0.5f) : IsChiller() ? FVector(-29.5f, 22, 25) : IsDrum() ? FVector(-15, 0, 58) : FVector(-6.8f, 17, 8);
	const FVector Out = IsAC() ? FVector(0, 0, -1) : FVector(-1, 0, 0);
	const FTransform X = GetActorTransform();
	return FTransform(FRotationMatrix::MakeFromX(X.TransformVectorNoScale(Out)).ToQuat(), X.TransformPosition(At));
}

void ACoolerActor::Tick(float DT)
{
	Super::Tick(DT);
	if (IsStrip()) return;
	const bool bOn = IsOn();
	if (!IsChiller())
	{
		// blades take a moment to spin up and to coast down
		SpinSpeed = FMath::FInterpTo(SpinSpeed, !bOn ? 0.f : IsDrum() ? 620.f : 900.f, DT, bOn ? (IsDrum() ? 1.2f : 2.5f) : 0.8f);
		if (SpinSpeed > 1.f) Spin->AddLocalRotation(FRotator(0, 0, SpinSpeed * DT));
	}
	const bool bSound = bOn && !TySfx::IsMuted() && TySfx::Volume > 0.f;
	if (Hum) Hum->SetVolumeMultiplier(FMath::Max(0.001f, TySfx::Volume));
	if (bSound && !Hum)
	{
		if (USoundWave* S = LoadObject<USoundWave>(nullptr, TEXT("/Game/Audio/fan.fan")))
		{
			Hum = UGameplayStatics::SpawnSoundAttached(S, Pivot, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
				(IsAC() ? 0.7f : 0.45f) * TySfx::TestVolume, IsAC() ? 0.6f : 0.8f);
			if (Hum)
			{
				Hum->bOverrideAttenuation = true;
				Hum->AttenuationOverrides.bAttenuate = true;
				Hum->AttenuationOverrides.bSpatialize = true;
				Hum->AttenuationOverrides.AttenuationShapeExtents = FVector(60.f);
				Hum->AttenuationOverrides.FalloffDistance = 650.f;
				Hum->Stop();
				Hum->Play();
			}
		}
	}
	else if (!bSound && Hum)
	{
		Hum->FadeOut(0.6f, 0.f);
		Hum = nullptr;
	}
}

// ---------------------------------------------------------------- thermometer

AThermometerActor::AThermometerActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Pivot);
	Label->SetRelativeLocation(FVector(1.f, 0, 41.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(13.f);
}

void AThermometerActor::Tick(float DT)
{
	Super::Tick(DT);
	const ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!GM) return;
	if (!Vis.Owner)
	{
		Vis.Init(this, Pivot, true);
		Vis.AddMesh(TEXT("/Game/Props/SM_P_Thermometer.SM_P_Thermometer"), FTransform::Identity, TMap<FName, FLinearColor>());
	}
	const int32 Now = FMath::RoundToInt(GM->RoomTemp * 2.f);
	if (Now == Shown) return;
	Shown = Now;
	// 15 degrees at the bottom of the tube, 55 at the top
	const float H = FMath::Lerp(4.f, 43.f, FMath::Clamp((GM->RoomTemp - 15.f) / 40.f, 0.f, 1.f));
	Column.Clear();
	Column.Init(this, Pivot, true);
	Column.Box(FVector(3.35f, -2.6f, -19.f + H * 0.5f), FVector(0.6f, 2.2f, H), FLinearColor(0.85f, 0.03f, 0.02f), 0.f, 0.3f, 0.6f);
	Label->SetText(FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(GM->RoomTemp))));
	Label->SetTextRenderColor(GM->RoomTemp < TyHeat::Comfort ? FColor(40, 42, 46) : GM->RoomTemp < 38.f ? FColor(235, 120, 10) : FColor(220, 30, 20));
}

// ---------------------------------------------------------------- the game side

bool ATycoonGameMode::BuyCrah()
{
	if (Stage != 2) return false;
	if (CrahOn >= MaxCrah) { Notify(TEXT("Every cooling unit is running, with a chiller behind it. Liquid cooling is the way on from here.")); return false; }
	if (Cash < CrahCost()) { TySfx::Play(GetWorld(), TEXT("error")); Notify(FString::Printf(TEXT("More cooling costs $%d."), CrahCost())); return false; }
	Cash -= CrahCost();
	CrahOn++;
	TySfx::Play(GetWorld(), TEXT("zap"));
	Notify(FString::Printf(TEXT("%s online. The hall can now take %.0f kW of heat."), CrahOn > 8 ? TEXT("Chiller") : TEXT("Cooling unit"), TyHeat::HallCapacity(CrahOn) / 1000.f));
	return true;
}

void ATycoonGameMode::TickHeat(float DT, float MachineWatts)
{
	if (HeatStage != Stage)
	{
		// a new building starts at its own temperature
		HeatStage = Stage;
		RoomTemp = TyHeat::Outside;
		bWarnedHeat = false;
	}
	int32 Fans = 0, Drums = 0, ACs = 0, FloorACs = 0;
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
		if (It->IsOn() && !It->IsStrip())
		{
			if (It->IsWinFan()) Fans += 3; else if (It->IsAC()) ACs++; else if (It->IsChiller()) FloorACs++; else if (It->IsDrum()) Drums++; else Fans++;
		}
	float Target;
	if (Stage == 0) Target = TyHeat::Settles(MachineWatts, Fans + 3 * Drums, ACs + 5 * FloorACs);
	else if (Stage == 1) Target = TyHeat::SettlesWarehouse(MachineWatts, Fans, Drums, ACs, FloorACs);
	else Target = TyHeat::SettlesHall(MachineWatts, CrahOn);
	CoolLoad = MachineWatts;
	CoolCap = TyHeat::HallCapacity(CrahOn);
	if (TestHeatWatts > 0.f) Target = TyHeat::Settles(MachineWatts + TestHeatWatts, Fans, ACs);
	RoomTemp += (Target - RoomTemp) * (1.f - FMath::Exp(-DT / 18.f));
	const float Was = HeatEarn;
	HeatEarn = TyHeat::Earn(RoomTemp);
	if (!bWarnedHeat && RoomTemp > TyHeat::Comfort + 1.f)
	{
		bWarnedHeat = true;
		Notify(Stage == 0 ? TEXT("It's getting hot in here, and your PCs are slowing down. PartHaus sells fans under Cooling.")
			: Stage == 1 ? TEXT("The warehouse is heating up and your machines are slowing down. PartHaus sells industrial fans and air conditioners under Cooling.")
			: TEXT("The hall is heating up and your servers are slowing down. Switch on another cooling unit on the far wall, or put liquid cooling on a rack."));
	}
	else if (bWarnedHeat && RoomTemp < TyHeat::Comfort - 2.f)
	{
		bWarnedHeat = false;
		if (Was < 1.f) Notify(TEXT("It has cooled down. Your machines are back at full speed."));
	}

	if (Stage == 2)
		for (TActorIterator<ATycoonProp> It(GetWorld()); It; ++It)
		{
			if (It->Type != EPropType::Crah) continue;
			const bool bOn = It->OutletId < CrahOn;
			const bool bCold = It->OutletId < CrahOn - 8; // with a chiller behind it
			const int32 Look = bCold ? 3 : bOn ? 2 : 1;
			if (It->Used == Look) continue;
			It->Used = Look;
			It->Vis.Clear();
			It->Vis.Init(*It, It->Pivot, true);
			It->Vis.Box(FVector(-41.5f, 0, 100), FVector(2, 120, 5), bCold ? FLinearColor(0.05f, 0.45f, 1.f) : bOn ? FLinearColor(0.05f, 1.f, 0.25f) : FLinearColor(1.f, 0.25f, 0.02f), 0.f, 0.3f, bOn ? 7.f : 2.f);
		}

	if (Stage == 2) return; // servers don't glow
	// a slowed-down PC glows orange
	const float Hot = (1.f - HeatEarn) / (1.f - TyHeat::MinEarn);
	const TArray<APCBuildActor*> All = GetMachines();
	for (APCBuildActor* M : All)
	{
		// stacked close together their glow adds up, so each of them gives off less
		int32 Near = 0;
		if (Hot > 0.02f) for (const APCBuildActor* N : All) Near += N->bRunning && FVector::DistSquared(N->GetActorLocation(), M->GetActorLocation()) < 150.f * 150.f ? 1 : 0;
		const float Want = Stage < 2 && M->bRunning && !M->Rack && Hot > 0.02f ? (2.f + 5.f * Hot) / FMath::Max(1, Near) : 0.f;
		if (!M->HeatLight)
		{
			if (Want <= 0.f) continue;
			UPointLightComponent* L = NewObject<UPointLightComponent>(M);
			L->SetupAttachment(M->GetRootComponent());
			L->SetRelativeLocation(FVector(0, 0, 75));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetLightColor(FLinearColor(1.f, 0.28f, 0.03f));
			L->SetAttenuationRadius(150.f);
			L->SetCastShadows(false);
			L->RegisterComponent();
			M->HeatLight = L;
		}
		M->HeatLight->SetIntensity(Want);
		M->HeatLight->SetVisibility(Want > 0.f);
	}
}

// ---------------------------------------------------------------- scripted test: -DtHeatTest=1 -DtSave=<file>, then =2
#include "TycoonCables.h"
#include "TycoonPlayer.h"
#include "TycoonUI.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"

void ATycoonGameMode::SetupHeatTest(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	TSharedRef<float> Clock = MakeShared<float>(8.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Check = [At](float Wait, const TCHAR* Name, TFunction<bool()> F)
	{
		FString N(Name);
		At(Wait, [N, F]() { UE_LOG(LogTemp, Display, TEXT("[HeatTest] %s  %s"), F() ? TEXT("PASS") : TEXT("FAIL"), *N); });
	};
	auto Shot = [At](float Wait, const TCHAR* Name)
	{
		FString N(Name);
		At(Wait, [N]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (N + TEXT(".png")), true, false); });
	};
	auto Press = [At](float Wait, FKey K)
	{
		auto Key = [](const FKey& Which, EInputEvent E)
		{
			UGameViewportClient* V = GEngine->GameViewport;
			V->InputKey(FInputKeyEventArgs(V->Viewport, FInputDeviceId::CreateFromInternalId(0), Which, E, FPlatformTime::Cycles64()));
		};
		At(Wait, [Key, K]() { Key(K, IE_Pressed); });
		At(0.15f, [Key, K]() { Key(K, IE_Released); });
	};
	auto Aim = [PC, At](float Wait, FVector Stand, FVector Target)
	{
		At(Wait, [PC, Stand, Target]()
		{
			PC()->GetPawn()->SetActorLocation(Stand);
			PC()->SetControlRotation((Target - Stand - FVector(0, 0, 70)).Rotation());
		});
	};
	auto Fan = [this]() -> ACoolerActor*
	{
		for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
			if (!It->IsAC() && !It->IsActorBeingDestroyed()) return *It;
		return nullptr;
	};
	auto Info = [this, At]()
	{
		At(0.1f, [this]() { UE_LOG(LogTemp, Display, TEXT("[HeatTest] info: %.1f C, earning %.0f%%, income %.2f/s, %.0f W"), RoomTemp, HeatEarn * 100.f, TotalIncome, TotalWatts); });
	};
	auto End = [At]() { At(2.f, []() { UE_LOG(LogTemp, Display, TEXT("[HeatTest] finished")); FPlatformMisc::RequestExit(false); }); };

	if (Phase == 2)
	{
		Check(0.f, TEXT("reload: the fan and the AC are back"), [this, Fan]() { return Fan() && TyHeat::WindowAC(GetWorld()); });
		Check(1.f, TEXT("reload: both are still plugged in and running"), [this, Fan]() { return Fan() && Fan()->IsOn() && TyHeat::WindowAC(GetWorld())->IsOn(); });
		Check(1.f, TEXT("reload: the garage is still cool"), [this]() { return RoomTemp < TyHeat::Comfort && HeatEarn > 0.999f; });
		End();
		return;
	}

	TSharedRef<float> Cool = MakeShared<float>(0.f);
	Check(0.f, TEXT("two ordinary desktops don't overheat the garage"), []() { return TyHeat::Settles(2 * 450.f, 0, 0) < TyHeat::Comfort; });
	Check(0.f, TEXT("two big desktops and one fan are fine"), []() { return TyHeat::Settles(2 * 700.f, 1, 0) < TyHeat::Comfort; });
	Check(0.f, TEXT("an empty garage is 20 degrees"), [this]() { return FMath::Abs(RoomTemp - 20.f) < 0.5f && HeatEarn > 0.999f; });
	At(0.5f, [this]()
	{
		Cash = 5000;
		const FVector Spots[] = {FVector(-250, -215, 0.5f), FVector(285, 30, 0.5f), FVector(-275, 135, 0.5f)};
		for (const FVector& S : Spots)
		{
			APCBuildActor* M = BuildTestPC(false, true, S, FRotator::ZeroRotator);
			TyCable::AutoAll(this, M);
			M->WorkloadIdx = 0;
		}
		for (ATycoonProp* O : Rooms[0].Outlets) O->Cap = 3000.f;
		TestHeatWatts = 1400.f; // stands in for a garage with a few gaming rigs in it
	});
	Check(2.5f, TEXT("three PCs are running"), [this]()
	{
		int32 N = 0;
		for (APCBuildActor* M : GetMachines()) N += M->bRunning ? 1 : 0;
		return N == 3;
	});
	At(0.1f, [this, Cool]() { *Cool = TotalIncome / HeatEarn; });
	Info();
	Check(55.f, TEXT("three PCs heat the garage past 30 degrees"), [this]() { return RoomTemp > TyHeat::Comfort + 1.f; });
	Info();
	Check(0.1f, TEXT("and they earn less for it"), [this, Cool]() { return HeatEarn < 0.97f && TotalIncome < *Cool * 0.98f; });
	Check(0.1f, TEXT("they glow orange"), [this]()
	{
		for (APCBuildActor* M : GetMachines()) if (!M->HeatLight || !M->HeatLight->IsVisible()) return false;
		return true;
	});
	Aim(0.2f, FVector(-160, 90, 92), FVector(350, 40, 130));
	Shot(2.f, TEXT("heat_01_hot"));

	// a fan: set it down, grab its plug, take it to an outlet
	At(1.f, [this, PC]() { PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("fan_box"), FVector(0, -200, 100))); });
	Aim(0.5f, FVector(60, -170, 92), FVector(60, -20, 0));
	Press(1.5f, EKeys::E);
	Check(1.5f, TEXT("E on the floor puts the fan down"), [Fan]() { return Fan() != nullptr; });
	Check(0.2f, TEXT("it does nothing until it is plugged in"), [Fan]() { return Fan() && !Fan()->IsOn(); });
	At(0.2f, [PC, Fan]()
	{
		const FVector F = Fan()->GetActorLocation() + FVector(0, 0, 30);
		const FVector Stand(F.X, F.Y - 120, 92);
		PC()->GetPawn()->SetActorLocation(Stand);
		PC()->SetControlRotation((F - Stand - FVector(0, 0, 70)).Rotation());
	});
	Press(1.f, EKeys::E);
	Check(0.8f, TEXT("E on the fan puts its plug in your hand"), [PC]() { return PC()->Route.IsValid(); });
	Aim(0.5f, FVector(210, 40, 92), FVector(348, 40, 40));
	Press(1.5f, EKeys::E);
	Check(1.2f, TEXT("E on an outlet plugs the fan in and it runs"), [Fan]() { return Fan() && Fan()->IsOn(); });

	// the window AC
	At(1.f, [this, PC]() { PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("ac_window"), FVector(0, 0, 100))); });
	Aim(0.5f, FVector(-100, 0, 92), FVector(-100, 120, 0));
	Press(1.f, EKeys::E);
	Check(1.5f, TEXT("E on the floor puts the AC down"), [this, PC]() { return !TyHeat::WindowAC(GetWorld()) && !PC()->Held; });
	At(0.3f, [this, PC]()
	{
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
			if (It->PartId == FName("ac_window")) { PC()->HoldActor(*It); break; }
	});
	Aim(0.3f, FVector(215, 135, 92), FVector(348, 135, 145));
	Press(1.5f, EKeys::E);
	Check(1.f, TEXT("E at the window mounts the AC"), [this, PC]() { return TyHeat::WindowAC(GetWorld()) && !PC()->Held; });
	At(0.3f, [this, PC]() { PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("fan_window"), FVector(0, 0, 100))); });
	Aim(0.6f, FVector(215, 135, 92), FVector(322, 135, 145));
	Press(1.5f, EKeys::E);
	Check(1.f, TEXT("E at a full window swaps the window fan in and hands you the AC"), [this, PC]()
	{
		ACoolerActor* In = TyHeat::WindowAC(GetWorld());
		APartActor* H = Cast<APartActor>(PC()->Held);
		return In && In->IsWinFan() && H && H->PartId == FName("ac_window");
	});
	Press(1.5f, EKeys::E);
	Check(1.f, TEXT("and swaps them back"), [this, PC]()
	{
		ACoolerActor* In = TyHeat::WindowAC(GetWorld());
		APartActor* H = Cast<APartActor>(PC()->Held);
		return In && In->IsAC() && H && H->PartId == FName("fan_window");
	});
	At(0.3f, [PC]() { if (AActor* H = PC()->Held) { PC()->ReleaseHeld(); H->Destroy(); } });
	Aim(0.5f, FVector(215, 135, 92), FVector(322, 135, 145));
	Press(1.f, EKeys::E);
	Check(0.8f, TEXT("E on the AC puts its plug in your hand"), [PC]() { return PC()->Route.IsValid(); });
	Aim(0.5f, FVector(215, 40, 92), FVector(348, 40, 39));
	Press(1.5f, EKeys::E);
	Check(1.2f, TEXT("E on an outlet plugs the AC in and it runs"), [this]() { return TyHeat::WindowAC(GetWorld()) && TyHeat::WindowAC(GetWorld())->IsOn(); });
	Check(1.f, TEXT("fan and AC show up in the power draw"), [this]()
	{
		float M = 0.f;
		for (APCBuildActor* B : GetMachines()) M += B->Watts;
		return FMath::Abs(TotalWatts - M - 560.f) < 5.f;
	});
	Check(55.f, TEXT("with cooling on, the garage comes back under 30"), [this]() { return RoomTemp < TyHeat::Comfort; });
	Info();
	Check(0.1f, TEXT("and the PCs earn full money again"), [this]() { return HeatEarn > 0.999f; });
	Aim(0.2f, FVector(-160, 90, 92), FVector(350, 40, 130));
	Shot(2.f, TEXT("heat_02_cool"));
	At(1.f, [this]() { TestLook(FVector(110, -40, 175), FVector(350, 90, 145)); });
	Shot(2.5f, TEXT("heat_03_window"));
	At(1.f, [this, Fan]()
	{
		const FTransform X = Fan()->GetActorTransform();
		TestLook(X.TransformPosition(FVector(135, -75, 85)), X.TransformPosition(FVector(0, 0, 28)));
	});
	Shot(2.5f, TEXT("heat_04_fan"));
	At(1.f, [this, PC]() { PC()->SetViewTarget(PC()->GetPawn()); TestCamActor = nullptr; });

	// shop
	At(1.f, [PC]() { PC()->SetUI(true); });
	At(2.5f, [PC]() { Cast<ATycoonHUD>(PC()->GetHUD())->WebUI->TestEval(2, TEXT("document.querySelector('.app.a-shop').click();")); });
	At(1.5f, [PC]() { Cast<ATycoonHUD>(PC()->GetHUD())->WebUI->TestEval(2, TEXT("document.querySelector('[data-cat=Cooling]').click();")); });
	Shot(2.f, TEXT("heat_05_shop"));
	At(1.f, [PC]() { PC()->SetUI(false); });

	// picking the fan up again
	At(1.f, [PC, Fan]()
	{
		const FVector F = Fan()->GetActorLocation() + FVector(0, 0, 30);
		const FVector Stand(F.X, F.Y - 120, 92);
		PC()->GetPawn()->SetActorLocation(Stand);
		PC()->SetControlRotation((F - Stand - FVector(0, 0, 70)).Rotation());
	});
	Press(1.f, EKeys::R);
	Check(1.f, TEXT("R picks the fan up and takes its cord with it"), [this, PC, Fan]()
	{
		int32 Cords = 0;
		for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
			if (!It->IsActorBeingDestroyed() && It->PartId == FName("cord_fan")) Cords++;
		return !Fan() && Cords == 0 && Cast<APartActor>(PC()->Held);
	});
	Aim(0.5f, FVector(60, -170, 92), FVector(60, -20, 0));
	Press(1.5f, EKeys::E);
	At(1.5f, [this, Fan]()
	{
		if (ACoolerActor* F = Fan()) { TyCable::Auto(this, F, EPort::Power); SyncCables(); }
	});
	Check(1.f, TEXT("and it works again once it is back down and plugged in"), [Fan]() { return Fan() && Fan()->IsOn(); });
	At(4.f, [this]() { SaveGame(); });
	End();
}
