#include "TycoonGame.h"
#include "TycoonProf.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonHall.h"
#include "TycoonCrew.h"
#include "TycoonLate.h"
#include "TycoonUI.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "Engine/RectLight.h"
#include "Engine/PointLight.h"
#include "Components/TextRenderComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "DrawDebugHelpers.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Math/RotationMatrix.h"

static const float kPowerRate = 0.0004f; // dollars per watt-second
static const float kRevenueMul = 0.8000f;

ATycoonGameMode::ATycoonGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ATycoonCharacter::StaticClass();
	PlayerControllerClass = ATycoonPlayerController::StaticClass();
	HUDClass = ATycoonHUD::StaticClass();
}

void ATycoonGameMode::StartPlay()
{
	Super::StartPlay();
	BuildRoom(0);
	TeleportPlayers();
	ApplyExposure();
	ApplyLook();
	// scripted runs never touch the real save, unless they bring their own with -DtSave=
	const TCHAR* Cmd = FCommandLine::Get();
	FString TestSave;
	const bool bScripted = FString(Cmd).Contains(TEXT("-Dt"));
	bSaveEnabled = !bScripted || FParse::Value(Cmd, TEXT("DtSave="), TestSave);
	if (bSaveEnabled && LoadGame()) Notify(TEXT("Welcome back. Your game saves by itself."));
	else Notify(TEXT("Welcome to your garage. Your next step is at the top right. F1 explains it."));
	FString LookLabel;
	if (FParse::Value(Cmd, TEXT("DtLook="), LookLabel)) { bAutoTest = true; SetupLookTest(LookLabel); }
	int32 SavePhase = 0;
	if (FParse::Value(Cmd, TEXT("DtSaveTest="), SavePhase)) { bAutoTest = true; SetupSaveTest(SavePhase); }
	int32 HeatPhase = 0;
	if (FParse::Value(Cmd, TEXT("DtHeatTest="), HeatPhase) && FParse::Value(Cmd, TEXT("DtSave="), TestSave)) { bAutoTest = true; SetupHeatTest(HeatPhase); }
	if (FParse::Param(Cmd, TEXT("DtEcoTest"))) { bAutoTest = true; SetupEcoTest(); }
	if (FParse::Param(Cmd, TEXT("DtRulesTest"))) { bAutoTest = true; SetupRulesTest(); }
	int32 LatePhase = 0;
	if (FParse::Value(Cmd, TEXT("DtLateTest="), LatePhase) && FParse::Value(Cmd, TEXT("DtSave="), TestSave)) { bAutoTest = true; SetupLateTest(LatePhase); }
	int32 SrvPhase = 0;
	if (FParse::Value(Cmd, TEXT("DtSrvTest="), SrvPhase) && FParse::Value(Cmd, TEXT("DtSave="), TestSave)) { bAutoTest = true; SetupServerTest(SrvPhase); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DtAutoTest"))) { bAutoTest = true; SetupAutoTest(); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DtFeel"))) { bAutoTest = true; SetupFeelTest(); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DtLaptop")))
	{
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			Cash = 5000;
			if (ATycoonPlayerController* P = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController())) P->SetUI(true);
		}), 8.f, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("DtUITest"))) { bAutoTest = true; SetupUITest(); }
	if (FParse::Param(Cmd, TEXT("DtHud"))) { bAutoTest = true; SetupHudShots(); }
	if (FParse::Param(Cmd, TEXT("DtInner"))) { bAutoTest = true; SetupInnerShots(); }
	{ int32 T10 = 0; if (FParse::Value(FCommandLine::Get(), TEXT("DtRound10="), T10) && T10 > 0) { bAutoTest = true; SetupRound10Test(T10); } }
	{ int32 Hall = 0; if (FParse::Value(Cmd, TEXT("DtHall="), Hall)) { bAutoTest = true; SetupHallTest(Hall); } }
	{ int32 R9 = 0; if (FParse::Value(Cmd, TEXT("DtRound9="), R9)) { bAutoTest = true; SetupRound9Test(R9); } }
	if (FParse::Param(Cmd, TEXT("DtRoom9"))) { bAutoTest = true; SetupRoom9Shots(); }
	if (FParse::Param(Cmd, TEXT("DtRound8"))) { bAutoTest = true; SetupRound8Test(!TestSave.IsEmpty()); }
	if (FParse::Param(Cmd, TEXT("DtRound7"))) { bAutoTest = true; SetupRound7Test(); }
	if (FParse::Param(Cmd, TEXT("DtRound6"))) { bAutoTest = true; SetupRound6Test(); }
	if (FParse::Param(Cmd, TEXT("DtRound5"))) { bAutoTest = true; SetupRound5Test(); }
	if (FParse::Param(Cmd, TEXT("DtRound4"))) { bAutoTest = true; SetupRound4Test(); }
	if (FParse::Param(Cmd, TEXT("DtLayoutTest"))) { bAutoTest = true; SetupLayoutTest(); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DtRooms"))) { bAutoTest = true; SetupRoomShots(); }
	if (FParse::Param(Cmd, TEXT("DtMenuArt"))) { bAutoTest = true; SetupMenuArt(); }
	if (FParse::Param(Cmd, TEXT("DtOpen"))) { bAutoTest = true; SetupOpenTest(); }
	if (FParse::Param(Cmd, TEXT("DtMenuShot"))) { bAutoTest = true; SetupMenuShots(); }
}

static float FaceYaw(const FVector& Dir) // yaw that points a PC's glass side (+Y) along Dir
{
	return FMath::RadiansToDegrees(FMath::Atan2(-Dir.X, Dir.Y));
}

APCBuildActor* ATycoonGameMode::BuildTestPC(bool bFrame, bool bFinish, FVector Loc, FRotator Rot)
{
	APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), bFrame ? FName("case_frame8") : FName("case_mid"), Loc, Rot);
	TArray<FName> Parts;
	if (bFrame) Parts = {"mb_mining", "cpu_r5_3600", "cool_212", "ram_ddr4_8", "sto_2", "psu_1600", "amd_rx580", "amd_rx580", "amd_rx580", "amd_rx580"};
	else Parts = {"mb_b450", "cpu_r5_5600", "cool_aio360", "ram_ddr4_16", "ram_ddr4_16", "sto_2", "psu_750", "nv_rtx3060"};
	for (FName P : Parts)
	{
		const FString Err = B->TryInstall(P);
		if (!Err.IsEmpty()) UE_LOG(LogTemp, Warning, TEXT("[AutoTest] install %s failed: %s"), *P.ToString(), *Err);
	}
	if (bFinish)
	{
		const FString Err = B->TryBoot(); B->bOn = true; // test machines come switched on
		UE_LOG(LogTemp, Display, TEXT("[AutoTest] boot %s -> %s"), *B->State.Summary(), Err.IsEmpty() ? TEXT("OK") : *Err);
		B->MachineName = bFrame ? TEXT("Mining Rig") : TEXT("Test PC");
	}
	return B;
}

void ATycoonGameMode::TestCam(FVector Loc, float Yaw, float Pitch)
{
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		if (APawn* P = PC->GetPawn()) { P->SetActorLocation(Loc); PC->SetControlRotation(FRotator(Pitch, Yaw, 0)); }
}

void ATycoonGameMode::TestLook(FVector Loc, FVector At)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;
	if (!TestCamActor)
	{
		TestCamActor = GetWorld()->SpawnActor<ACameraActor>();
		PC->SetViewTarget(TestCamActor);
	}
	UCameraComponent* Cam = TestCamActor->GetCameraComponent();
	FPostProcessSettings& P = Cam->PostProcessSettings;
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = Rooms[Stage].Exposure;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;
	Cam->PostProcessBlendWeight = 1.f;
	TestCamActor->SetActorLocationAndRotation(Loc, (At - Loc).Rotation());
}

void ATycoonGameMode::TestShot(const FString& Name)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Shots") / (Name + TEXT(".png"));
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1600x900 filename=\"%s\""), *Path));
}

void ATycoonGameMode::SetupAutoTest()
{
	auto Add = [this](float T, TFunction<void()> F) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	const FVector O0 = Rooms[0].Origin;
	auto Row = [this, O0](std::initializer_list<const TCHAR*> Ids, float X, float Y0, float Step)
	{
		float Y = Y0;
		for (const TCHAR* Id : Ids) { APartActor::Spawn(GetWorld(), FName(Id), O0 + FVector(X, Y, 0.5f), FRotator(0, 0, 0)); Y += Step; }
	};
	Add(1.f, [this]() { Cash = 1000000; });
	Add(1.5f, [this, O0, Row]()
	{
		Row({TEXT("nv_rtx4090"), TEXT("amd_rx580"), TEXT("intel_b580"), TEXT("nv_h100")}, -20.f, -70.f, 46.f);
		Row({TEXT("cpu_epyc"), TEXT("cpu_r5_5600"), TEXT("ram_ddr5_32"), TEXT("ram_ddr4_16"), TEXT("sto_1"), TEXT("sto_4"), TEXT("sto_6")}, 60.f, -80.f, 30.f);
		Row({TEXT("mb_a320"), TEXT("mb_b450"), TEXT("psu_750"), TEXT("cool_aio360"), TEXT("cool_212"), TEXT("cool_stock")}, 120.f, -110.f, 48.f);
		APCBuildActor* T = BuildTestPC(false, true, O0 + FVector(-20.f, 150.f, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		APCBuildActor* F = BuildTestPC(true, true, O0 + FVector(-20.f, -170.f, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		PlaceMachineAt(T, T->GetActorLocation(), T->GetActorRotation());
		TyCable::AutoAll(this, T);
		PlaceMachineAt(F, F->GetActorLocation(), F->GetActorRotation());
		TyCable::AutoAll(this, F);
		APCBuildActor* U = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O0 + FVector(200.f, 60.f, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		for (FName P : {FName("mb_b450"), FName("cpu_r5_3600"), FName("cool_212"), FName("ram_ddr4_8"), FName("sto_2")}) U->TryInstall(P);
		for (const TCHAR* P : {TEXT("nv_rtx3060"), TEXT("case_mini"), TEXT("psu_450"), TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("ram_ddr4_32")}) BuyPart(FName(P));
	});
	Add(4.0f, [this, O0]() { TestLook(O0 + FVector(-60, -47, 45), O0 + FVector(-8, -47, 3)); });
	Add(5.6f, [this]() { TestShot(TEXT("01_gpu_a")); });
	Add(7.2f, [this, O0]() { TestLook(O0 + FVector(-60, 45, 45), O0 + FVector(-8, 45, 3)); });
	Add(8.8f, [this]() { TestShot(TEXT("02_gpu_b")); });
	Add(10.4f, [this, O0]() { TestLook(O0 + FVector(25, -45, 32), O0 + FVector(60, -45, 1)); });
	Add(12.0f, [this]() { TestShot(TEXT("03_cpu_ram")); });
	Add(13.6f, [this, O0]() { TestLook(O0 + FVector(25, 70, 32), O0 + FVector(60, 70, 1)); });
	Add(15.2f, [this]() { TestShot(TEXT("04_storage")); });
	Add(16.8f, [this, O0]() { TestLook(O0 + FVector(75, -86, 50), O0 + FVector(120, -86, 2)); });
	Add(18.4f, [this]() { TestShot(TEXT("05_boards")); });
	Add(20.0f, [this, O0]() { TestLook(O0 + FVector(75, 70, 45), O0 + FVector(120, 70, 2)); });
	Add(21.6f, [this]() { TestShot(TEXT("06_psu_coolers")); });
	Add(23.2f, [this, O0]() { TestLook(O0 + FVector(-75, 150, 38), O0 + FVector(-20, 150, 24)); });
	Add(24.8f, [this]() { TestShot(TEXT("07_tower")); });
	Add(26.4f, [this, O0]() { TestLook(O0 + FVector(-70, -170, 60), O0 + FVector(-20, -170, 8)); });
	Add(28.0f, [this]() { TestShot(TEXT("08_rig")); });
	Add(29.6f, [this, O0]() { TestLook(O0 + FVector(140, 60, 55), O0 + FVector(200, 60, 22)); });
	Add(31.2f, [this]() { TestShot(TEXT("09_building")); });
	Add(32.8f, [this, O0]() { TestLook(O0 + FVector(-100, 200, 120), O0 + FVector(-90, 270, 60)); });
	Add(34.4f, [this]() { TestShot(TEXT("10_cable")); });
	Add(36.0f, [this, O0]() { TestLook(O0 + FVector(-40, 0, 110), O0 + FVector(-Rooms[0].HX + 110, 0, 20)); });
	Add(37.6f, [this]() { TestShot(TEXT("11_door")); });
	Add(39.2f, [this]() { if (ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController())) { PC->SetUI(true); PC->Tab = 1; } });
	Add(40.8f, [this]() { TestShot(TEXT("12_machines")); });
	Add(43.4f, [this]()
	{
		if (ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController())) PC->SetUI(false);
		Upgrade();
	});
	Add(47.4f, [this]() { const FVector O = Rooms[1].Origin; TestLook(O + FVector(-Rooms[1].HX + 350, 0, 110), O + FVector(-Rooms[1].HX + 60, 0, 30)); });
	Add(48.4f, [this]() { TestShot(TEXT("10_warehouse_dock")); });
	Add(49.4f, [this]() { const FVector O = Rooms[1].Origin; TestLook(O + FVector(-300, -230, 100), O + FVector(100, -230, 40)); });
	Add(50.4f, [this]() { TestShot(TEXT("11_warehouse_aisle")); });
	Add(51.4f, [this]() { Upgrade(); });
	Add(55.4f, [this]() { const FVector O = Rooms[2].Origin; TestLook(O + FVector(-Rooms[2].HX + 450, 0, 130), O + FVector(-Rooms[2].HX + 60, 0, 80)); });
	Add(56.4f, [this]() { TestShot(TEXT("12_datacenter_port")); });
	Add(57.4f, [this]() { const FVector O = Rooms[2].Origin; TestLook(O + FVector(-1750, -1000, 120), O + FVector(-1000, -920, 60)); });
	Add(58.4f, [this]() { TestShot(TEXT("13_datacenter_aisle")); });
	Add(60.4f, [this]()
	{
		UE_LOG(LogTemp, Display, TEXT("[AutoTest] done. cash=%.0f income=%.2f watts=%.0f machines=%d"), Cash, TotalIncome, TotalWatts, GetMachines().Num());
		FPlatformMisc::RequestExit(false);
	});
}

void ATycoonGameMode::SetupFeelTest()
{
	TSharedRef<float> Clock = MakeShared<float>(2.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	const FVector O = Rooms[0].Origin;
	TSharedRef<TWeakObjectPtr<APCBuildActor>> Case = MakeShared<TWeakObjectPtr<APCBuildActor>>();
	auto Find = [this](const TCHAR* Id) -> APartActor*
	{
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
			if (It->PartId == FName(Id) && !It->IsHidden() && !It->IsActorBeingDestroyed()) return *It;
		return nullptr;
	};
	auto Shot = [this, At](float Wait, const TCHAR* Name) { FString N(Name); At(Wait, [this, N]() { TestShot(N); }); };
	auto Fit = [At, PC, Find](const TCHAR* Id) { FString S(Id); At(0.6f, [PC, Find, S]() { PC()->BeginFit(Find(*S)); }); };
	auto Next = [At, PC](float Wait) { At(Wait, [PC]() { if (PC()->Build.bFitting()) PC()->FinishStep(); }); };

	At(0.f, [this, O, Case]()
	{
		Cash = 1000000;
		*Case = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O + FVector(40, 0, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		float Y = -110.f;
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")})
		{
			APartActor::Spawn(GetWorld(), FName(Id), O + FVector(-30, Y, 0.5f));
			Y += 38.f;
		}
	});
	At(1.f, [this, PC, O]()
	{
		APartActor* A = APartActor::Spawn(GetWorld(), FName("psu_450"), O + FVector(-150, 60, 0.5f));
		TestCam(O + FVector(-210, 70, 92), 0.f, -42.f);
		PC()->HoldActor(A);
	});
	Shot(3.f, TEXT("f01_ghost_green"));
	At(1.5f, [this, O]() { TestCam(O + FVector(-60, 0, 92), 0.f, -52.f); });
	Shot(2.f, TEXT("f02_ghost_red"));
	At(1.5f, [PC, Case]() { PC()->EnterBuild(Case->Get(), nullptr); });
	Fit(TEXT("mb_b450"));
	Shot(2.5f, TEXT("f03_board_place"));
	Next(1.f);
	Shot(1.5f, TEXT("f04_board_screws"));
	Next(1.f);
	Fit(TEXT("cpu_r5_5600"));
	Next(1.5f);
	Shot(1.5f, TEXT("f05_cpu_lever"));
	Next(1.f);
	Fit(TEXT("cool_212"));
	Shot(1.5f, TEXT("f06_paste"));
	Next(1.f);
	Next(1.2f);
	Shot(1.5f, TEXT("f07_cooler_screws"));
	Next(1.f);
	Fit(TEXT("ram_ddr4_16"));
	Next(1.5f);
	Shot(1.5f, TEXT("f08_ram_push"));
	Next(1.f);
	Fit(TEXT("sto_2"));
	Next(1.2f);
	Next(1.f);
	Fit(TEXT("nv_rtx3060"));
	Next(1.5f);
	Shot(1.5f, TEXT("f09_gpu_push"));
	Next(1.f);
	Next(1.f);
	Fit(TEXT("psu_750"));
	Next(1.5f);
	Next(1.2f);
	Shot(1.5f, TEXT("f10_psu_cable"));
	Next(1.f);
	Shot(2.f, TEXT("f11_ready"));
	At(1.5f, [PC]() { PC()->BuildPower(); });
	Shot(2.5f, TEXT("f12_booted"));
	At(1.5f, [this, PC, Case, O]()
	{
		PlaceMachineAt(Case->Get(), O + FVector(40, 0, 0.5f), Case->Get()->GetActorRotation());
		TyCable::AutoAll(this, Case->Get());
		TickMarket();
		PC()->SetUI(true);
	});
	Shot(2.f, TEXT("f13_desktop"));
	At(1.f, [PC]() { PC()->App = 1; PC()->Site = 0; PC()->ShopCat = 1; });
	Shot(1.5f, TEXT("f14_parthaus"));
	At(1.f, [this, PC]() { PC()->Site = 1; BuyCoins(1000); News = TEXT("Major pizza chain now accepts GarageCoin."); });
	Shot(1.5f, TEXT("f15_coinbay"));
	At(1.f, [PC]() { PC()->Site = 2; });
	Shot(1.5f, TEXT("f16_crewup"));
	At(1.f, [PC]() { PC()->Site = 3; });
	Shot(1.5f, TEXT("f17_spacefinder"));
	At(1.f, [PC]() { auto* C = PC(); C->App = 2; C->TermLog.Reset(); C->TermExec(TEXT("help")); C->TermExec(TEXT("run 1 mine")); C->TermExec(TEXT("ls")); C->TermExec(TEXT("wallet")); });
	Shot(1.5f, TEXT("f18_terminal"));
	At(1.f, [this, PC, O]()
	{
		PC()->SetUI(false);
		APCBuildActor* Rig = BuildTestPC(true, true, O + FVector(120, 0, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		TestLook(O + FVector(40, -40, 95), O + FVector(120, 0, 10));
	});
	Shot(2.5f, TEXT("f19_rig"));
	At(2.f, [this, Case]()
	{
		const APCBuildActor* B = Case->Get();
		UE_LOG(LogTemp, Display, TEXT("[Feel] done. finished=%d parts=%d"), B ? (int32)B->bFinished : -1, B ? B->State.History.Num() : -1);
		FBuildState S;
		S.Case = FName("case_mid");
		S.Install(*FCatalog::Find(FName("mb_b450")));
		S.Install(*FCatalog::Find(FName("nv_rtx3060")));
		S.Install(*FCatalog::Find(FName("nv_rtx3060")));
		UE_LOG(LogTemp, Display, TEXT("[Feel] third card on ATX -> %s"), *S.CanInstall(*FCatalog::Find(FName("nv_rtx3060"))));
		FBuildState T;
		T.Case = FName("case_mid");
		UE_LOG(LogTemp, Display, TEXT("[Feel] rig board in tower -> %s"), *T.CanInstall(*FCatalog::Find(FName("mb_mining"))));
		FPlatformMisc::RequestExit(false);
	});
}


void ATycoonGameMode::SetupUITest()
{
	TySfx::TestVolume = 0.001f; // inaudible while testing
	TSharedRef<float> Clock = MakeShared<float>(8.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto UI = [PC]() { return Cast<ATycoonHUD>(PC()->GetHUD())->WebUI; };
	TSharedRef<TWeakObjectPtr<APCBuildActor>> Case = MakeShared<TWeakObjectPtr<APCBuildActor>>();
	TSharedRef<double> Mark = MakeShared<double>(0.0);
	auto Check = [At](float Wait, const TCHAR* Name, TFunction<bool()> F)
	{
		FString N(Name);
		At(Wait, [N, F]() { UE_LOG(LogTemp, Display, TEXT("[UITest] %s  %s"), F() ? TEXT("PASS") : TEXT("FAIL"), *N); });
	};
	auto JS = [At, UI](int32 Which, FString Code) { At(1.f, [UI, Which, Code]() { UI()->TestEval(Which, Code); }); };
	auto Click = [JS](int32 Which, const FString& Sel) { JS(Which, FString::Printf(TEXT("document.querySelector('%s').click();"), *Sel)); };
	auto Part = [JS](const FString& Id) { JS(1, FString::Printf(TEXT("[...document.querySelectorAll('.part')].find(e=>e.querySelector('img').src.endsWith('/%s.png')).click();"), *Id)); };
	auto Shot = [At](const TCHAR* Name)
	{
		FString N(Name);
		At(1.f, [N]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (N + TEXT(".png")), true, false); });
	};
	auto Key = [](const FKey& K, EInputEvent E)
	{
		UGameViewportClient* V = GEngine->GameViewport;
		V->InputKey(FInputKeyEventArgs(V->Viewport, FInputDeviceId::CreateFromInternalId(0), K, E, FPlatformTime::Cycles64()));
	};

	Check(0.f, TEXT("all three web views loaded"), [PC]() { return Cast<ATycoonHUD>(PC()->GetHUD())->WebReady(); });

	At(0.5f, [Key]() { Key(EKeys::F1, IE_Pressed); });
	At(0.3f, [Key]() { Key(EKeys::F1, IE_Released); });
	Check(1.f, TEXT("F1 opens the controls screen"), [PC]() { return PC()->bHelp; });
	Check(0.1f, TEXT("F1 leaves the render mode normal"), []() { return GEngine->GameViewport->ViewModeIndex == VMI_Lit; });
	Shot(TEXT("u01_help"));
	At(1.f, [PC]() { PC()->bHelp = false; });

	At(0.5f, [this, PC, Case]()
	{
		Cash = 1000;
		const FVector O = Rooms[0].Origin;
		*Case = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O + FVector(40, 0, 0.5f), FRotator(0, FaceYaw(FVector(-1, 0, 0)), 0));
		float Y = -110.f;
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")})
		{
			APartActor::Spawn(GetWorld(), FName(Id), O + FVector(-30, Y, 0.5f));
			Y += 38.f;
		}
		PC()->EnterBuild(Case->Get(), nullptr);
	});
	Check(2.f, TEXT("build mode opens"), [PC]() { return PC()->Build.bActive(); });
	Shot(TEXT("u02_tray"));

	Part(TEXT("cool_212"));
	Check(1.5f, TEXT("cooler is refused before there is a motherboard"), [PC, Case]() { return !PC()->Build.bFitting() && Case->Get()->State.History.Num() == 0; });

	auto Fit = [At, Check, Part, PC, Case, Mark](const TCHAR* Id)
	{
		FString S(Id);
		At(0.2f, [Mark, Case]() { *Mark = Case->Get()->State.History.Num(); });
		Part(S);
		Check(4.f, *(S + TEXT(": ends up installed")), [PC, Case, Mark]() { return !PC()->Build.bFitting() && Case->Get()->State.History.Num() == (int32)*Mark + 1; });
	};

	Fit(TEXT("mb_b450"));
	Click(1, TEXT("[data-cmd=remove]"));
	Check(2.f, TEXT("Take out last part removes the motherboard"), [Case]() { return Case->Get()->State.History.Num() == 0; });
	Fit(TEXT("mb_b450"));
	Fit(TEXT("cpu_r5_5600"));
	Shot(TEXT("u03_midbuild"));
	Fit(TEXT("cool_212"));
	Fit(TEXT("ram_ddr4_16"));
	Fit(TEXT("sto_2"));
	Fit(TEXT("nv_rtx3060"));
	Fit(TEXT("psu_750"));

	Click(1, TEXT("[data-cmd=done]"));
	Check(1.5f, TEXT("Done leaves build mode"), [PC]() { return !PC()->Build.bActive(); });
	At(1.f, [PC, Case]() { PC()->EnterBuild(Case->Get(), nullptr); });
	JS(1, TEXT("document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}));"));
	Check(1.5f, TEXT("Esc from the tray leaves build mode"), [PC]() { return !PC()->Build.bActive(); });
	At(1.f, [PC, Case]() { PC()->EnterBuild(Case->Get(), nullptr); });
	At(2.f, []() {});
	Click(1, TEXT("[data-cmd=power]"));
	Check(3.f, TEXT("Finish build closes the PC, switched off"), [Case]() { return Case->Get()->bFinished && !Case->Get()->bOn; });
	At(0.2f, [Case]() { Case->Get()->bOn = true; }); // the power button has its own test

	At(2.f, [this, PC, Case]()
	{
		if (PC()->Build.bActive()) PC()->ExitBuild();
		PlaceMachineAt(Case->Get(), Rooms[0].Origin + FVector(40, 0, 0.5f), FRotator::ZeroRotator);
	});
	Check(1.5f, TEXT("a placed PC is not plugged in by itself"), [Case]() { return !Case->Get()->Outlet && !Case->Get()->Net; });
	auto Aim = [this, PC, At](float Wait, FVector Stand, FVector Target)
	{
		At(Wait, [this, PC, Stand, Target]()
		{
			APawn* P = PC()->GetPawn();
			P->SetActorLocation(Rooms[0].Origin + Stand);
			const FVector Eye = Stand + FVector(0, 0, 70);
			PC()->SetControlRotation((Target - Eye).Rotation());
		});
	};
	auto Press = [At, Key](float Wait, FKey K)
	{
		At(Wait, [Key, K]() { Key(K, IE_Pressed); });
		At(0.15f, [Key, K]() { Key(K, IE_Released); });
	};
	auto Stroll = [this, PC, At](TArray<FVector> Way, FVector Target)
	{
		for (int32 i = 0; i + 1 < Way.Num(); i++)
		{
			const int32 N = FMath::CeilToInt32(FVector::Dist(Way[i], Way[i + 1]) / 7.f);
			for (int32 k = 1; k <= N; k++)
			{
				const FVector Stand = FMath::Lerp(Way[i], Way[i + 1], (float)k / N);
				At(0.05f, [this, PC, Stand, Target]()
				{
					PC()->GetPawn()->SetActorLocation(Rooms[0].Origin + Stand);
					PC()->SetControlRotation((Target - Stand - FVector(0, 0, 70)).Rotation());
				});
			}
		}
	};
	auto Hold = [this, PC, At](const TCHAR* Id)
	{
		At(0.5f, [this, PC, Id]() { PC()->HoldActor(APartActor::Spawn(GetWorld(), FName(Id), Rooms[0].Origin + FVector(40, -60, 100))); });
	};
	Hold(TEXT("cable_power_10"));
	Aim(0.5f, FVector(40, -135, 92), FVector(40, 0, 25));
	Press(1.f, EKeys::E);
	Check(0.8f, TEXT("E on the PC with a power cable starts a cable run"), [PC]() { return PC()->Route.IsValid(); });
	Stroll({FVector(-40, -120, 92), FVector(-220, -60, 92), FVector(-200, 130, 92), FVector(60, -140, 92), FVector(230, -40, 92), FVector(210, 40, 92)}, FVector(348, 40, 40));
	Check(0.5f, TEXT("the cable takes a short way to you, however you walked"), [PC]()
	{
		ACableActor* C = PC()->Route.Get();
		if (!C || C->Path.Num() < 3) return false;
		const FVector Hand = C->Path.Last();
		const float L = C->LengthTo(Hand), Straight = FVector::Dist(C->StartPort().GetLocation(), Hand);
		UE_LOG(LogTemp, Display, TEXT("[UITest] info: trail %.0f cm, straight line %.0f cm, %d points"), L, Straight, C->Trail.Num());
		return L < Straight * 1.3f + 40.f;
	});
	Check(0.3f, TEXT("a cable goes around a PC that is in the way"), [this]()
	{
		const FVector O = Rooms[0].Origin;
		TArray<FVector> Way;
		if (!TyCable::FloorPath(GetWorld(), O + FVector(-45, 0, 0), O + FVector(125, 0, 0), 2000.f, Way)) return false;
		float L = 0.f;
		for (int32 i = 1; i < Way.Num(); i++) L += FVector::Dist(Way[i - 1], Way[i]);
		UE_LOG(LogTemp, Display, TEXT("[UITest] info: around the PC %.0f cm for 170 cm straight"), L);
		return Way.Num() > 2 && L > 174.f && L < 330.f;
	});
	Aim(0.8f, FVector(210, 40, 92), FVector(348, 40, 40));
	At(1.5f, [this]() { TestShot(TEXT("cable_01_routing")); });
	Press(1.5f, EKeys::E);
	Check(1.f, TEXT("E on the outlet plugs it in: power, but no internet yet"), [Case]() { return Case->Get()->Outlet && !Case->Get()->Net; });
	Check(1.5f, TEXT("without internet it earns nothing"), [Case]() { return !Case->Get()->bRunning; });
	Hold(TEXT("cable_net_10"));
	Aim(0.5f, FVector(40, -135, 92), FVector(40, 0, 25));
	Press(1.f, EKeys::E);
	Stroll({FVector(-10, -125, 92), FVector(140, -100, 92), FVector(180, -150, 92)}, FVector(190, -297, 203));
	Aim(0.3f, FVector(180, -150, 92), FVector(190, -297, 203));
	Press(1.5f, EKeys::E);
	Check(1.f, TEXT("placed PC is plugged in: power and ethernet to the network box"), [Case]() { return Case->Get()->Outlet && Case->Get()->Net; });
	At(0.5f, [this]() { TestLook(Rooms[0].Origin + FVector(-170, -110, 205), Rooms[0].Origin + FVector(110, 240, 60)); });
	At(2.5f, [this]() { TestShot(TEXT("cable_02_done")); });
	At(1.f, [this, PC]() { PC()->SetViewTarget(PC()->GetPawn()); TestCamActor = nullptr; });
	Aim(0.8f, FVector(210, 40, 92), FVector(348, 40, 40));
	Press(1.f, EKeys::E);
	Check(1.f, TEXT("E on the outlet with empty hands unplugs the cable into your hands"), [PC, Case]() { return !Case->Get()->Outlet && Cast<APartActor>(PC()->Held); });
	At(0.5f, [this, PC, Case]()
	{
		if (AActor* H = PC()->Held) { PC()->ReleaseHeld(); H->Destroy(); }
		ACableActor* C = TyCable::Auto(this, Case->Get(), EPort::Power, Rooms[0].Outlets[3]);
		SyncCables();
		if (C) { C->To = nullptr; C->Rebuild(); }
		SyncCables();
	});
	Press(1.f, EKeys::E);
	Check(1.f, TEXT("a loose cable plugs back in at the outlet"), [Case]() { return Case->Get()->Outlet != nullptr; });
	At(0.5f, [PC]() { PC()->SetUI(true); });
	At(2.f, []() {});
	Click(2, TEXT(".app.a-term"));
	At(1.f, []() {});
	At(0.5f, [PC]() { PC()->TermExec(TEXT("help")); PC()->TermExec(TEXT("set all hosting")); });
	Check(2.f, TEXT("set all hosting sets the job"), [Case]() { return Case->Get()->WorkloadIdx == 0 && Case->Get()->bRunning; });
	At(0.2f, [this, Mark]() { *Mark = Cash; });
	Check(6.f, TEXT("web hosting pays cash"), [this, Mark]() { return Cash > *Mark; });
	At(0.5f, [PC, Case]() { PC()->TermExec(FString::Printf(TEXT("set %s mine garagecoin"), *Case->Get()->Handle())); });
	Check(2.f, TEXT("set pc mine garagecoin sets the job and the coin"), [Case]() { return Case->Get()->WorkloadIdx == 2 && Case->Get()->CoinPick == 0 && Case->Get()->bRunning; });
	At(0.2f, [this, Mark]() { *Mark = Coins; });
	Check(6.f, TEXT("mining pays coins"), [this, Mark]() { return Coins > *Mark; });
	At(0.5f, [PC]() { PC()->TermExec(TEXT("ls")); });
	Shot(TEXT("u04_terminal"));
	At(0.5f, [PC, Case]() { PC()->TermExec(FString::Printf(TEXT("name %s beast"), *Case->Get()->Handle())); PC()->TermExec(TEXT("stop beast")); });
	Check(2.f, TEXT("a renamed machine can be stopped by its new name"), [Case]() { return Case->Get()->Handle() == TEXT("beast") && Case->Get()->WorkloadIdx < 0 && !Case->Get()->bRunning; });
	Click(2, TEXT(".app.a-off"));
	Check(1.5f, TEXT("power button closes the laptop"), [PC]() { return !PC()->bUIOpen; });

	// ---- dock windows and prebuilts
	Check(0.2f, TEXT("powering on a PC learns its design"), [this]() { return Designs.Num() == 1; });
	At(0.5f, [this, PC]() { Cash = 100000; PC()->SetUI(true); });
	At(2.f, []() {});
	Click(2, TEXT("[data-app=desk]"));
	At(1.5f, []() {});
	Shot(TEXT("u05_desktop"));
	Click(2, TEXT(".app.a-shop"));
	At(1.5f, []() {});
	Click(2, TEXT("[data-cat=Prebuilt]"));
	At(1.5f, []() {});
	Shot(TEXT("u06_prebuilt"));
	Click(2, TEXT("[data-cmd=\"prebuilt 0\"]"));
	Check(2.f, TEXT("ordering a prebuilt charges for it and schedules it"), [this]() { return Pending.Num() == 1 && Pending[0].bPrebuilt && Cash < 100000; });
	Click(2, TEXT("[data-cat=GPU]"));
	At(1.5f, []() {});
	Shot(TEXT("u07_gpus"));
	At(0.5f, [this, Mark]() { APartActor::Spawn(GetWorld(), FName("amd_rx580"), Rooms[0].Origin + FVector(-120, -60, 1)); *Mark = Cash; });
	Click(2, TEXT("[data-cat=Sell]"));
	At(1.5f, []() {});
	Shot(TEXT("u08_sell"));
	Click(2, TEXT("[data-cmd=\"sellpart amd_rx580\"]"));
	Check(1.5f, TEXT("selling a loose graphics card pays 60% and removes it"), [this, Mark]() { return Sellable(FName("amd_rx580")).Num() == 0 && Cash >= *Mark + 80; });
	Click(2, TEXT("#title [data-app=desk]"));
	At(1.5f, []() {});
	Click(2, TEXT(".app.a-off"));
	Check(14.f, TEXT("the prebuilt arrives assembled"), [this, Case]()
	{
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
			if (*It != Case->Get() && It->bFinished && It->State.Cpu == FName("cpu_ath3000") && It->State.CheckBoot().IsEmpty()) return Pending.Num() == 0;
		return false;
	});

	At(0.2f, [this, Case]()
	{
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (*It != Case->Get()) It->Destroy();
	});

	// ---- sound
	auto Heard = [Check](const TCHAR* Name)
	{
		FString N(Name);
		Check(0.1f, *(TEXT("sound: ") + N), [N]() { return TySfx::Played(*N) > 0; });
	};
	At(1.f, [this]() { TySfx::Volume = 1.f; /* whatever the player has it set to */ Cash = 1000000; BuyPart(FName("sto_2")); BuyCoins(100); Stage = 1; HireTech(1); Stage = 0; BuyBreaker(); });
	Check(12.f, TEXT("ordered part was delivered"), [this]() { return Pending.Num() == 0; });
	At(0.5f, [this, PC]()
	{
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It)
			if (It->Kind == ECardboard::Package) { TyLayout::Unpack(this, *It); break; }
	});
	At(2.f, [this, PC]()
	{
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
			if (It->PartId == FName("sto_2")) { PC()->HoldActor(*It); break; }
	});
	At(0.2f, [this, PC]()
	{
		PC()->SetUI(false);
		PC()->GetPawn()->SetActorLocation(Rooms[0].Origin + FVector(60, 40, 92));
		PC()->SetControlRotation(FRotator(-55, 180, 0));
	});
	At(2.f, [PC]() { PC()->SetDownHeld(); });
	At(0.5f, [Case]() { Case->Get()->WorkloadIdx = 0; });
	Check(2.5f, TEXT("running PC has a fan sound"), []() { return TySfx::FanCount() == 1; });
	At(0.5f, [this]() { TestSupply = -1.0e6f; });
	Check(2.f, TEXT("using too much power trips the main breaker"), [this]() { return bTripped; });
	Check(2.f, TEXT("fan stops when the power trips"), []() { return TySfx::FanCount() == 0; });
	At(0.5f, [this]() { TestSupply = 0.f; ResetBreaker(); });
	At(1.5f, [this]() { Upgrade(); });
	for (const TCHAR* N : {TEXT("error"), TEXT("snap"), TEXT("install"), TEXT("plug"), TEXT("laptop_open"), TEXT("laptop_close"),
		TEXT("order"), TEXT("delivery"), TEXT("coins"), TEXT("hire"), TEXT("zap"), TEXT("unbox"), TEXT("pickup"), TEXT("putdown"),
		TEXT("trip"), TEXT("reset"), TEXT("move")}) Heard(N);

	At(2.f, []() { UE_LOG(LogTemp, Display, TEXT("[UITest] finished")); FPlatformMisc::RequestExit(false); });
}

void ATycoonGameMode::SetupSaveTest(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	auto At = [this](float T, TFunction<void()> F) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	auto Check = [](bool b, const TCHAR* Name) { UE_LOG(LogTemp, Display, TEXT("[SaveTest] %s  %s"), b ? TEXT("PASS") : TEXT("FAIL"), Name); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Term = [PC](const TCHAR* Line) { PC()->TermExec(Line); };
	if (Phase == 1)
	{
		At(5.f, [this]()
		{
			Cash = 1000000;
			Upgrade();
			Cash = 54321; Coins = 12.5; Techs = 2; ElecJobs[1] = 1; PcCounter = 7;
			ATycoonProp* O = Rooms[1].Outlets[0];
			const FVector P = FVector(O->GetActorLocation().X, O->GetActorLocation().Y, Rooms[1].Origin.Z) + O->Facing * 85.f;
			APCBuildActor* Done = BuildTestPC(false, true, P, FRotator(0, 30, 0));
			PlaceMachineAt(Done, P, FRotator(0, 30, 0));
			TyCable::Auto(this, Done, EPort::Power, O);
			TyCable::Auto(this, Done, EPort::Ethernet);
			Done->WorkloadIdx = 2;
			APCBuildActor* Half = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), Rooms[1].Origin + FVector(0, 0, 0.5f));
			for (FName Id : {FName("mb_b450"), FName("cpu_r5_5600"), FName("cool_212")}) Half->TryInstall(Id);
			APartActor::Spawn(GetWorld(), FName("nv_rtx3060"), Rooms[1].Origin + FVector(100, 100, 0.5f), FRotator::ZeroRotator, true);
			APartActor::Spawn(GetWorld(), FName("psu_750"), Rooms[1].Origin + FVector(160, 100, 0.5f));
			FPendingDelivery D; D.Items = {FName("sto_2")}; D.Due = GetWorld()->GetTimeSeconds() + 600; Pending.Add(D);
			// a design with no machine left standing, and a prebuilt order for it
			APCBuildActor* Rig = BuildTestPC(true, true, Rooms[1].Origin + FVector(0, 0, 90000), FRotator::ZeroRotator);
			LearnDesign(Rig->State);
			FPendingDelivery Pre; Pre.bPrebuilt = true; Pre.Prebuilt = Rig->State; Pre.Due = D.Due; Pending.Add(Pre);
			Rig->Destroy();
			// an extension cord with a fan in it, and a server with only its network cable plugged in
			ACoolerActor* Cord = ACoolerActor::Spawn(GetWorld(), FName("power_strip"), P + FVector(0, 0, 0.5f), FRotator::ZeroRotator);
			TyCable::Auto(this, Cord, EPort::Power, O);
			ACoolerActor* Fan = ACoolerActor::Spawn(GetWorld(), FName("fan_box"), P + FVector(60, 0, 0.5f), FRotator::ZeroRotator);
			TyCable::Auto(this, Fan, EPort::Power, Cord->Strip);
			SyncCables();
			ARackActor* Rk = ARackActor::Spawn(GetWorld(), Rooms[1].Origin + FVector(300, 300, 0.5f), FRotator::ZeroRotator);
			APCBuildActor* Srv = APCBuildActor::Spawn(GetWorld(), FName("case_node"), Rooms[1].Origin + FVector(300, 300, 500));
			Srv->bFinished = true; Srv->Patch = 2;
			Rk->Mount(Srv, 0);
		});
		At(13.f, []()
		{
			UE_LOG(LogTemp, Display, TEXT("[SaveTest] crashing now"));
			GLog->Flush();
			FPlatformMisc::RequestExit(true);
		});
		return;
	}
	static bool bDidReset = false;
	if (Phase == 3 && bDidReset)
	{
		At(5.f, [this, Check]()
		{
			int32 N = 0;
			for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) N++;
			Check(Stage == 0, TEXT("new game starts in the garage"));
			Check(FMath::Abs(Cash - 600) < 1, TEXT("new game starts with $600"));
			Check(N == 0 && Coins == 0 && Techs == 0, TEXT("new game has no PCs, coins or staff"));
			FPlatformMisc::RequestExit(false);
		});
		return;
	}
	At(5.f, [this, Check]()
	{
		APCBuildActor *Done = nullptr, *Half = nullptr;
		int32 Boxed = 0, Loose = 0;
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (!It->IsNode()) (It->bFinished ? Done : Half) = *It;
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
		{
			if (It->PartId == FName("nv_rtx3060") && It->bBoxed) Boxed++;
			if (It->PartId == FName("psu_750") && !It->bBoxed) Loose++;
		}
		Check(Stage == 1, TEXT("still in the warehouse"));
		Check(FMath::Abs(Cash - 54321) < 500, TEXT("cash is back"));
		Check(Coins >= 12.5 && Coins < 40, TEXT("coins are back"));
		Check(Techs == 2 && ElecJobs[1] == 1 && Capacity() == Supply(1) + SupplyAdd(1), TEXT("engineers and wiring upgrade are back"));
		Check(PcCounter == 7, TEXT("PC numbering continues"));
		Check(Done && Done->State.Gpus.Num() == 1 && Done->State.Rams.Num() == 2, TEXT("finished PC has all its parts"));
		Check(Done && Done->Outlet == Rooms[1].Outlets[0], TEXT("finished PC is in the same outlet"));
		Check(Done && Done->Net, TEXT("finished PC still has its ethernet cable"));
		Check(Done && Done->WorkloadIdx == 2 && Done->bRunning, TEXT("finished PC is still mining"));
		Check(Half && Half->State.History.Num() == 3 && !Half->State.Cooler.IsNone(), TEXT("half-built PC is still half built"));
		Check(Boxed == 0, TEXT("nothing comes back in a box"));
		Check(Loose == 1, TEXT("loose part is still on the floor"));
		bool bFanOnCord = false, bCordIn = false, bHalfCabled = false;
		for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
		{
			if (It->IsStrip()) bCordIn = It->Outlet == Rooms[1].Outlets[0];
			else if (It->PartId == FName("fan_box")) bFanOnCord = It->Outlet && It->Outlet->bStrip;
		}
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (It->IsNode()) bHalfCabled = It->Rack && It->Patch == 2;
		Check(bCordIn, TEXT("the extension cord is still in the wall"));
		Check(bFanOnCord, TEXT("the fan is still plugged into the extension cord"));
		Check(bHalfCabled, TEXT("a half-cabled server is still half cabled"));
		Check(Pending.Num() == 2 && Pending[0].Due - GetWorld()->GetTimeSeconds() > 500, TEXT("order is still on its way"));
		Check(Pending.Num() == 2 && Pending[1].bPrebuilt && Pending[1].Prebuilt.Gpus.Num() == 4, TEXT("prebuilt order is still on its way"));
		bool bRig = false;
		for (const FBuildState& B : Designs) bRig |= B.Case == FName("case_frame8");
		Check(bRig, TEXT("learned designs are back"));
	});
	if (Phase == 3)
	{
		At(6.f, [Term]() { Term(TEXT("newgame")); });
		At(10.f, [this, Check, Term]()
		{
			Check(Stage == 1, TEXT("typing newgame alone only asks for confirmation"));
			bDidReset = true;
			Term(TEXT("newgame yes"));
		});
	}
	else At(7.f, []() { FPlatformMisc::RequestExit(false); });
}

void ATycoonGameMode::SetupServerTest(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	static float Clock; Clock = 0.f;
	auto At = [this](float Wait, TFunction<void()> F) { Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(Clock, F)); };
	auto Check = [](bool b, const TCHAR* Name) { UE_LOG(LogTemp, Display, TEXT("[SrvTest] %s  %s"), b ? TEXT("PASS") : TEXT("FAIL"), Name); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(Name) + TEXT(".png")), true, false); };
	auto FirstRack = [this]() -> ARackActor* { for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) return *It; return nullptr; };
	static APCBuildActor* Node; Node = nullptr;
	const FVector RackAt = FVector(20000 - 440, -640, 0.5f);

	if (Phase == 2)
	{
		At(6.f, [this, Check, FirstRack]()
		{
			ARackActor* R = FirstRack();
			Check(Stage == 2, TEXT("reload: still in the datacenter"));
			Check(R && R->bSwitch, TEXT("reload: rack and its switch are back"));
			Check(R && R->Outlet && R->Outlet->bRackFeed, TEXT("reload: rack is on its power feed"));
			Check(R && R->Net, TEXT("reload: rack still has its fiber"));
			Check(R && R->Nodes().Num() == 4, TEXT("reload: four servers are still racked"));
			Check(R && R->Nodes().Num() > 0 && R->Nodes()[0]->State.Gpus.Num() == 8, TEXT("reload: first server still has 8 cards"));
			Check(R && R->Nodes().Num() > 0 && R->Nodes()[0]->bRunning, TEXT("reload: servers are running"));
			FPlatformMisc::RequestExit(false);
		});
		return;
	}

	if (Phase == 3)
	{
		At(5.f, [this]() { Cash = 10000000; Upgrade(); });
		At(2.f, [this]() { Upgrade(); });
		struct FPic { const TCHAR* Id; FVector Eye; FVector At; };
		static const FPic Pics[] = {
			{TEXT("case_node"), FVector(75, 120, 75), FVector(0, 6, 6)},
			{TEXT("cool_sp5"), FVector(19, 27, 21), FVector(0, 0, 5)},
			{TEXT("psu_srv"), FVector(26, 34, 28), FVector(0, 0, 4)},
			{TEXT("rack_42"), FVector(190, 285, 175), FVector(0, 0, 98)},
			{TEXT("net_switch"), FVector(38, 72, 38), FVector(0, 3, 1)},
			{TEXT("net_switch_100"), FVector(38, 72, 38), FVector(0, 3, 1)},
			{TEXT("net_switch_ib"), FVector(38, 72, 38), FVector(0, 3, 1)},
			{TEXT("rack_liquid"), FVector(70, 108, 70), FVector(0, 0, 15)},
			{TEXT("fan_drum"), FVector(105, 190, 110), FVector(0, 0, 50)},
			{TEXT("ac_floor"), FVector(165, 285, 190), FVector(0, 0, 88)}};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Pics); i++)
		{
			static AActor* Shown; Shown = nullptr;
			At(1.f, [this, i]()
			{
				const FVector Spot = Rooms[2].Origin + FVector(-900, 620, 0.5f);
				const FPartDef* D = FCatalog::Find(FName(Pics[i].Id));
				if (D->Cat == EPartCat::Case)
				{
					APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), D->Id, Spot);
					B->bFinished = true; B->bRunning = true; B->Rebuild();
					Shown = B;
				}
				else
				{
					APartActor* A = GetWorld()->SpawnActor<APartActor>(Spot, FRotator::ZeroRotator);
					A->PartId = D->Id;
					A->Vis.Init(A, A->Pivot, true);
					BuildPartVisual(A->Vis, *D, FTransform::Identity, true);
					A->SetActorLocation(Spot);
					Shown = A;
				}
				TestLook(Spot + Pics[i].Eye, Spot + Pics[i].At);
			});
			At(3.f, [i]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(TEXT("thumb_")) + Pics[i].Id + TEXT(".png")), false, false); });
			At(1.f, []() { if (Shown) Shown->Destroy(); });
		}
		At(1.f, []() { FPlatformMisc::RequestExit(false); });
		return;
	}

	At(5.f, [this]() { Cash = 10000000; Upgrade(); });
	At(2.f, [this, Check]()
	{
		Upgrade();
		Check(Stage == 2, TEXT("in the datacenter"));
		int32 Feeds = 0;
		for (ATycoonProp* O : Rooms[2].Outlets) Feeds += O->bRackFeed ? 1 : 0;
		Check(Feeds == 128, TEXT("128 rack spaces, each with a power tap"));
		auto Try = [](const TCHAR* Case, const TCHAR* Board, const TCHAR* Part)
		{
			FBuildState B; B.Case = FName(Case);
			if (Board) B.Install(*FCatalog::Find(FName(Board)));
			return B.CanInstall(*FCatalog::Find(FName(Part)));
		};
		Check(!Try(TEXT("case_mid"), nullptr, TEXT("mb_server")).IsEmpty(), TEXT("server board refused in a tower"));
		Check(!Try(TEXT("case_frame8"), nullptr, TEXT("mb_server")).IsEmpty(), TEXT("server board refused in an open frame"));
		Check(!Try(TEXT("case_node"), nullptr, TEXT("mb_b450")).IsEmpty(), TEXT("desktop board refused in a server chassis"));
		Check(Try(TEXT("case_node"), nullptr, TEXT("mb_server")).IsEmpty(), TEXT("server board fits the server chassis"));
		Check(!Try(TEXT("case_node"), TEXT("mb_server"), TEXT("psu_1600")).IsEmpty(), TEXT("desktop PSU refused in a server"));
		Check(!Try(TEXT("case_mid"), nullptr, TEXT("psu_srv")).IsEmpty(), TEXT("server PSU refused in a tower"));
	});
	// rack
	At(2.f, [this, RackAt]() { ARackActor::Spawn(GetWorld(), RackAt, FRotator(0, 180, 0)); });
	At(2.5f, [this, Check, FirstRack, PC]()
	{
		ARackActor* R = FirstRack();
		Check(R && R->Space && FVector::Dist2D(R->GetActorLocation(), R->Space->GetActorLocation()) < 1.f, TEXT("a rack snaps into the marked space"));
		Check(R && !R->Outlet && !R->Net, TEXT("but it is not plugged in by itself"));
		TyCable::AutoAll(this, R);
		Check(R && R->Outlet && R->Outlet->bRackFeed, TEXT("a rack power feed connects it to the tap"));
		Check(R && R->Net && R->Net->PortKind == (uint8)EPort::Fiber, TEXT("a fiber cable connects it to the overhead drop"));
		APCBuildActor* Pc = APCBuildActor::Spawn(R->GetWorld(), FName("case_mid"), R->GetActorLocation() + FVector(150, -200, 0));
		Pc->bFinished = true;
		PC()->HoldActor(Pc);
		Check(!PC()->BeginRack(R), TEXT("a normal PC can't be racked"));
		PC()->ReleaseHeld();
		Pc->Destroy();
		Node = APCBuildActor::Spawn(R->GetWorld(), FName("case_node"), R->GetActorLocation() + FVector(150, -200, 0));
		Node->bFinished = true;
		PC()->HoldActor(Node);
		Check(!PC()->BeginRack(R), TEXT("a server can't be racked before the switch is in"));
		PC()->ReleaseHeld();
		Node->Destroy();
		Node = nullptr;
		APartActor* Sw = APartActor::Spawn(R->GetWorld(), FName("net_switch"), R->GetActorLocation());
		PC()->HoldActor(Sw);
		Check(PC()->BeginRack(R) && PC()->Build.bFitting(), TEXT("switch starts sliding in by itself"));
		PC()->Build.Dur = 1000.f;
	});
	At(0.6f, [Shot]() { Shot(TEXT("srv_01_switch")); });
	At(0.1f, [PC]() { PC()->ExitBuild(); });
	At(1.f, [Check, FirstRack, PC]()
	{
		Check(Cast<APartActor>(PC()->Held) != nullptr && !FirstRack()->bSwitch, TEXT("backing out puts the switch back in your hands"));
		PC()->BeginRack(FirstRack());
		PC()->FinishStep();
		Check(FirstRack()->bSwitch && !PC()->Build.bActive(), TEXT("finishing the steps fits the switch"));
	});
	// build a server, part by part
	At(1.5f, [this, PC]()
	{
		Node = APCBuildActor::Spawn(GetWorld(), FName("case_node"), Rooms[2].Origin + FVector(-900, 500, 0.5f));
		PC()->EnterBuild(Node, nullptr);
	});
	At(1.5f, [this, Check, PC]()
	{
		int32 Ok = 0;
		for (const TCHAR* Id : {TEXT("mb_server"), TEXT("cpu_epyc"), TEXT("cool_sp5"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"),
			TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("ram_ddr5_64"), TEXT("sto_6"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100")})
		{
			APartActor* P = APartActor::Spawn(GetWorld(), FName(Id), Node->GetActorLocation() + FVector(0, 0, 3000));
			const int32 Before = Node->State.History.Num();
			PC()->BeginFit(P);
			for (int32 k = 0; k < 6 && PC()->Build.bFitting(); k++) PC()->FinishStep();
			Ok += Node->State.History.Num() == Before + 1 ? 1 : 0;
		}
		Check(Ok == 17, TEXT("board, EPYC, heatsink, 8 RAM, drive and 5 cards all fit from the tray"));
	});
	At(2.5f, [Shot]() { Shot(TEXT("srv_02_building")); });
	At(1.f, [this, Check, PC]()
	{
		int32 Ok = 0;
		for (const TCHAR* Id : {TEXT("nv_h100"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("psu_srv"), TEXT("psu_srv"), TEXT("psu_srv")})
		{
			APartActor* P = APartActor::Spawn(GetWorld(), FName(Id), Node->GetActorLocation() + FVector(0, 0, 3000));
			const int32 Before = Node->State.History.Num();
			PC()->BeginFit(P);
			for (int32 k = 0; k < 6 && PC()->Build.bFitting(); k++) PC()->FinishStep();
			Ok += Node->State.History.Num() == Before + 1 ? 1 : 0;
		}
		Check(Ok == 6, TEXT("8th card and three server supplies fit"));
	});
	At(2.5f, [Shot]() { Shot(TEXT("srv_03_full")); });
	At(1.f, [Check, PC]()
	{
		PC()->BuildPower();
		Check(Node->bFinished && !Node->bOn && Node->MachineName.StartsWith(TEXT("Server")), TEXT("the server is finished, switched off and called Server NN"));
		Node->bOn = true;
	});
	At(2.5f, [Check, FirstRack, PC]()
	{
		Check(Node->Outlet == nullptr && !Node->bRunning, TEXT("a server on the floor earns nothing"));
		PC()->HoldActor(Node);
		Check(PC()->BeginRack(FirstRack()) && PC()->Build.bFitting(), TEXT("racking a server is a single press of E"));
	});
	At(4.f, [Check, FirstRack, PC]()
	{
		Check(Node->Rack == FirstRack() && Node->RackSlot == 0 && !PC()->Build.bActive(), TEXT("and it slides into slot 1 by itself"));
		Check(Node->Patch == 0 && !Node->IsLive(), TEXT("a freshly racked server has no cables in it"));
		Node->Patch = 3; Node->bOn = true; // cabling and the power button are checked in -DtRound6
	});
	At(3.f, [this, Check, FirstRack]()
	{
		Check(Node->bRunning && Node->Income > 0.f, TEXT("the racked server is running and earning"));
		Check(FirstRack()->Outlet->Load > 3000.f, TEXT("its power draw lands on the rack's feed"));
		Check(GetMachines().Contains(Node), TEXT("it shows up in the laptop's machine list"));
		UE_LOG(LogTemp, Display, TEXT("[SrvTest] info: income %.0f/s, %.0fW, job %d"), Node->Income, Node->Watts, Node->WorkloadIdx);
		for (int32 i = 1; i < 4; i++)
		{
			APCBuildActor* N = APCBuildActor::Spawn(GetWorld(), FName("case_node"), Node->GetActorLocation() + FVector(0, 0, 500));
			N->State = Node->State; N->bFinished = true; N->Patch = 3; N->MachineName = FString::Printf(TEXT("Server %02d"), ++ServerCounter);
			N->Rebuild();
			FirstRack()->Mount(N, FirstRack()->FreeSlot());
			AutoWorkload(N);
		}
	});
	At(3.f, [this, Check, FirstRack]()
	{
		int32 Running = 0;
		for (APCBuildActor* N : FirstRack()->Nodes()) Running += N->bRunning ? 1 : 0;
		Check(Running == 4, TEXT("four servers run off one feed"));
		TestLook(FirstRack()->GetActorTransform().TransformPosition(FVector(-150, 250, 175)), FirstRack()->GetActorTransform().TransformPosition(FVector(0, 20, 95)));
	});
	At(3.f, [Shot]() { Shot(TEXT("srv_07_rack")); });
	At(1.5f, [this]() { TestLook(Rooms[2].Origin + FVector(-900, -590, 175), Rooms[2].Origin + FVector(300, -640, 110)); });
	At(3.f, [Shot]() { Shot(TEXT("srv_08_bay")); });
	// too many servers on one feed
	At(1.5f, [this, FirstRack]()
	{
		for (int32 i = 4; i < 8; i++)
		{
			APCBuildActor* N = APCBuildActor::Spawn(GetWorld(), FName("case_node"), Node->GetActorLocation() + FVector(0, 0, 500));
			N->State = Node->State; N->bFinished = true; N->Patch = 3; N->MachineName = TEXT("Extra");
			N->Rebuild();
			FirstRack()->Mount(N, FirstRack()->FreeSlot());
			AutoWorkload(N);
		}
	});
	At(3.f, [this, Check, FirstRack]()
	{
		Check(FirstRack()->FreeSlot() == -1, TEXT("eight servers fill the rack"));
		Check(!bTripped, TEXT("eight H100 servers run off one feed"));
		TestSupply = PotentialDraw * 0.75f - Capacity();
	});
	At(1.f, [this, Check, FirstRack]()
	{
		Check(FirstRack()->Outlet->bTripped, TEXT("more than the building has trips the main breaker"));
		for (APCBuildActor* N : FirstRack()->Nodes()) if (N->MachineName == TEXT("Extra")) { FirstRack()->Unmount(N); N->Destroy(); }
	});
	At(2.5f, [this, Check, FirstRack]()
	{
		ResetBreaker();
		Check(!FirstRack()->Outlet->bTripped, TEXT("pulling servers out lets the breaker reset"));
	});
	At(2.f, [this, Check, FirstRack, PC]()
	{
		int32 Running = 0;
		for (APCBuildActor* N : FirstRack()->Nodes()) Running += N->bRunning ? 1 : 0;
		Check(Running == 4, TEXT("and the four that stayed come back online"));
		PC()->SetViewTarget(PC()->GetPawn());
		TestCamActor = nullptr;
		PC()->SetUI(true);
	});
	At(2.f, [this, PC]()
	{
		if (ATycoonHUD* H = Cast<ATycoonHUD>(PC()->GetHUD())) if (H->WebUI) H->WebUI->TestEval(2, TEXT("document.querySelector('.app.a-shop')?.click(); setTimeout(()=>document.querySelector('[data-cat=Rack]')?.click(), 500);"));
	});
	At(3.f, [Shot]() { Shot(TEXT("srv_09_shop")); });
	At(2.5f, [this]()
	{
		SaveGame();
		FPlatformMisc::RequestExit(false);
	});
}

void ATycoonGameMode::SetupRoomShots()
{
	auto Add = [this](float T, TFunction<void()> F) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	for (int32 i = 0; i < 3; i++)
	{
		Add(2.f + i * 9.f, [this, i]()
		{
			if (!Rooms[i].bBuilt) BuildRoom(i);
			Stage = i;
			const FRoom& R = Rooms[i];
			TestLook(R.Origin + FVector(-R.HX * 0.88f, -R.HY * 0.82f, FMath::Min(R.H * 0.72f, 230.f)), R.Origin + FVector(R.HX * 0.45f, R.HY * 0.35f, 90.f));
		});
		Add(9.f + i * 9.f, [this, i]() { TestShot(FString::Printf(TEXT("room%d"), i)); });
	}
	struct FView { int32 Room; const TCHAR* Name; FVector Eye; FVector At; };
	static const FView Views[] = {
		{0, TEXT("prop_garage_door"), FVector(-40, -40, 165), FVector(350, -120, 110)},
		{0, TEXT("prop_garage_bench"), FVector(-40, -130, 175), FVector(120, 300, 120)},
		{0, TEXT("prop_garage_roller"), FVector(200, 120, 165), FVector(-350, -30, 110)},
		{0, TEXT("prop_garage_desk"), FVector(10, 90, 165), FVector(-110, -300, 90)},
		{1, TEXT("prop_wh_dock"), FVector(120, 320, 260), FVector(-1000, -120, 180)},
		{1, TEXT("prop_wh_back"), FVector(120, 200, 260), FVector(850, 600, 130)},
		{1, TEXT("prop_wh_office"), FVector(250, -640, 180), FVector(720, -560, 110)},
		{2, TEXT("prop_dc_coldaisle"), FVector(-900, 0, 170), FVector(700, 0, 120)},
		{2, TEXT("prop_dc_overview"), FVector(-1150, -1350, 400), FVector(500, 300, 60)},
		{2, TEXT("prop_dc_hotdoor"), FVector(-900, -120, 175), FVector(-500, -330, 120)},
	};
	for (int32 v = 0; v < UE_ARRAY_COUNT(Views); v++)
	{
		Add(31.f + v * 4.f, [this, v]()
		{
			Stage = Views[v].Room;
			TestLook(Rooms[Stage].Origin + Views[v].Eye, Rooms[Stage].Origin + Views[v].At);
		});
		Add(34.f + v * 4.f, [this, v]() { TestShot(Views[v].Name); });
	}
	Add(31.f + UE_ARRAY_COUNT(Views) * 4.f + 3.f, []() { FPlatformMisc::RequestExit(false); });
}

FString ATycoonGameMode::StageName() const
{
	return Stage == 0 ? TEXT("Garage") : Stage == 1 ? TEXT("Small Warehouse") : TEXT("Datacenter");
}

void ATycoonGameMode::Notify(const FString& Text)
{
	FToast M; M.Text = Text; M.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Msgs.Add(M);
	if (Msgs.Num() > 8) Msgs.RemoveAt(0);
	UE_LOG(LogTemp, Display, TEXT("[Tycoon] %s"), *Text);
}

float ATycoonGameMode::Capacity() const
{
	float Sum = Supply(Stage);
	for (int32 i = 0; i < ElecJobs[Stage]; i++) Sum += SupplyAdd(Stage, i);
	return FMath::Max(0.f, Sum + TestSupply);
}

// ---------------------------------------------------------------- economy

int32 ATycoonGameMode::CoinFor(const APCBuildActor* M) const
{
	if (M->CoinPick >= 0 && M->CoinPick < TyCoin::Num) return M->CoinPick;
	return MineCoin;
}

void ATycoonGameMode::MineAll(int32 c)
{
	MineCoin = FMath::Clamp(c, 0, TyCoin::Num - 1);
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) It->CoinPick = -1;
}

int32 ATycoonGameMode::MinersOn(int32 c) const
{
	int32 N = 0;
	for (const APCBuildActor* M : GetMachines()) N += M->WorkloadIdx == 2 && (c < 0 || CoinFor(M) == c) ? 1 : 0;
	return N;
}

float ATycoonGameMode::EvalWorkload(const FMachineStats& S, int32 Idx, float& OutWatts, int32 CoinIdx) const
{
	const TArray<FWorkloadDef>& W = Workloads();
	if (!W.IsValidIndex(Idx)) return -1.f;
	const FWorkloadDef& D = W[Idx];
	if (D.Stage > Stage) return -1.f;
	if (S.CpuScore <= 0.f) return -1.f;
	if (D.bNeedsGpu && S.GpuCount == 0) return -1.f;
	if (S.MaxVramGB < D.MinVramGB || S.RamGB < D.MinRamGB || S.StorageGB < D.MinStorageGB) return -1.f;
	float Rate = 0.f;
	const float C = S.CpuScore;
	// the processor has to keep every graphics card fed with work
	const float Feed = 0.75f + FMath::Min(C / FMath::Max(S.GpuCount, 1), 36.f) / 55.f;
	// AI customers load big models: they want plenty of memory next to the VRAM, and an SSD
	const float Loading = (0.82f + 0.3f * FMath::Min(S.RamGB / (float)FMath::Max(S.VramGB, 1), 1.5f) / 1.5f) * (S.bSsd ? 1.f : 0.8f);
	// each line of work cares about different parts. Balanced with -DtEcoTest
	switch (Idx)
	{
	case 0: Rate = 0.165f * (FMath::Min(C, 14.f) + 0.45f * FMath::Max(C - 14.f, 0.f)) * (1.f + FMath::Min(S.RamGB, 192) / 64.f) * (1.f + FMath::Min(S.StorageGB, 4000) / 4000.f); break;
	case 1: Rate = 0.20f * S.RenderScore * Feed; break;
	case 2: Rate = 0.14f * S.MineScore * Coin[CoinIdx < 0 ? MineCoin : CoinIdx].Market; break;
	case 3: Rate = 0.17f * FMath::Min(S.AiScore, 160.f) * Demand * (1.f + FMath::Min(S.MaxVramGB, 192) / 96.f) * Loading; break;
	case 4: Rate = 0.07f * S.AiScore * (1.f + FMath::Min(S.MaxVramGB, 128) / 64.f) * Loading; break;
	case 5: Rate = 0.11f * S.AiScore * (1.f + FMath::Min(S.MaxVramGB, 96) / 48.f) * Loading; break;
	default: break;
	}
	OutWatts = S.Watts * D.PowerFactor;
	return Rate * kRevenueMul;
}

void ATycoonGameMode::AutoWorkload(APCBuildActor* M)
{
	const FMachineStats S = M->State.Stats();
	int32 Best = -1; float BestRate = 0.f;
	for (int32 i = 0; i < Workloads().Num(); i++)
	{
		float W = 0.f;
		const float R = EvalWorkload(S, i, W);
		if (R > BestRate) { BestRate = R; Best = i; }
	}
	M->WorkloadIdx = Best;
}

void ATycoonGameMode::CycleWorkload(APCBuildActor* M)
{
	const FMachineStats S = M->State.Stats();
	const int32 N = Workloads().Num();
	const int32 CurPos = M->WorkloadIdx < 0 ? N : M->WorkloadIdx;
	for (int32 k = 1; k <= N + 1; k++)
	{
		const int32 Pos = (CurPos + k) % (N + 1);
		const int32 Cand = Pos == N ? -1 : Pos;
		float W = 0.f;
		if (Cand == -1 || EvalWorkload(S, Cand, W) >= 0.f) { M->WorkloadIdx = Cand; return; }
	}
}

TArray<APCBuildActor*> ATycoonGameMode::GetMachines() const
{
	TArray<APCBuildActor*> Out;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
		if (It->bFinished && (It->IsNode() ? It->Rack != nullptr : !It->GetAttachParentActor())) Out.Add(*It);
	return Out;
}

bool ATycoonGameMode::ConnectRack(ARackActor* Rk, bool bQuiet)
{
	const FVector At = Rk->GetActorLocation();
	ATycoonProp* Best = nullptr; float BestD = 520.f;
	for (ATycoonProp* O : Rooms[Stage].Outlets)
	{
		if (!O->bRackFeed) continue;
		bool bTaken = false;
		for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) bTaken |= *It != Rk && It->Space == O;
		const float D = FVector::Dist2D(O->GetActorLocation(), At);
		if (!bTaken && D < BestD) { BestD = D; Best = O; }
	}
	Rk->Space = Best;
	if (!Best) return false;
	const FVector Space = Best->GetActorLocation();
	Rk->SetActorLocationAndRotation(FVector(Space.X, Space.Y, Rooms[Stage].Origin.Z + 0.5f), FRotator(0, FaceYaw(Best->Facing), 0));
	if (bQuiet) return true;
	TySfx::Play(GetWorld(), TEXT("putdown"));
	Notify(FString::Printf(TEXT("Rack is in space %d. It needs a rack power feed and a fiber cable, both plug into the top."), Best->OutletId - 4));
	return true;
}

void ATycoonGameMode::Unplug(APCBuildActor* M)
{
	if (!M) return;
	TyCable::Disconnect(GetWorld(), M, true);
	M->Outlet = nullptr;
	M->Net = nullptr;
	M->bRunning = false; M->Income = 0; M->Watts = 0;
}

void ATycoonGameMode::SyncCables()
{
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) { It->Outlet = nullptr; It->Net = nullptr; }
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) { It->Outlet = nullptr; It->Net = nullptr; }
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) It->Outlet = nullptr;
	for (TActorIterator<ACableActor> It(GetWorld()); It; ++It)
	{
		ACableActor* C = *It;
		if (C->IsActorBeingDestroyed()) continue;
		if (IsValid(C->Start)) continue; // started at an outlet, and still looking for its machine
		if (!IsValid(C->From)) { C->Destroy(); continue; }
		if (!C->To) continue;
		if (APCBuildActor* M = Cast<APCBuildActor>(C->From))
		{
			if (C->Kind == EPort::Power) M->Outlet = C->To;
			else if (C->Kind == EPort::Ethernet) M->Net = C->To;
		}
		else if (ACoolerActor* Fan = Cast<ACoolerActor>(C->From)) Fan->Outlet = C->To;
		else if (ARackActor* R = Cast<ARackActor>(C->From))
		{
			if (C->Kind == EPort::RackPower) R->Outlet = C->To;
			else if (C->Kind == EPort::Fiber) R->Net = C->To;
		}
	}
	// a racked server gets power and internet through its rack, and only once there is a switch
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
		if (It->Rack) { It->Outlet = It->Rack->bSwitch && (It->Patch & 1) ? It->Rack->Outlet : nullptr; It->Net = It->Rack->bSwitch && (It->Patch & 2) ? It->Rack->Net : nullptr; }
}

bool ATycoonGameMode::PlaceMachineAt(APCBuildActor* M, const FVector& Loc, const FRotator& Rot)
{
	if (!M) return false;
	M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	M->SetActorScale3D(FVector::OneVector);
	M->SetActorLocationAndRotation(Loc, Rot);
	M->SetActorEnableCollision(true);
	if (!M->bFinished) return true;
	if (M->IsNode()) { Notify(TEXT("Servers don't plug into the wall. Carry it to a rack and press E.")); return false; }
	if (M->WorkloadIdx < 0) AutoWorkload(M);
	EnsureName(M);
	if (!TyCable::Find(GetWorld(), M, EPort::Power)) Notify(FString::Printf(TEXT("%s is down. Now cable it up: a power cable to an outlet and an ethernet cable to the internet."), *M->MachineName));
	return true;
}

void ATycoonGameMode::Tick(float DT)
{
	TyProf::FScope P0(TEXT("Tick all"));
	Super::Tick(DT);
	TySfx::Tick(this);
	TickLookTest(DT);
	SaveT += DT;
	if (SaveT >= 2.f) { { TyProf::FScope P(TEXT("SaveGame")); SaveT = 0.f; SaveGame(); } }
	if (bAutoTest)
	{
		AutoT += DT;
		if (AutoIdx < AutoSteps.Num() && AutoT >= AutoSteps[AutoIdx].Key) AutoSteps[AutoIdx++].Value();
	}
	if (GetWorld()->IsPaused()) return;
	{ TyProf::FScope P(TEXT("TyBox::Settle")); TyBox::Settle(GetWorld(), DT); }
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Pending.Num() - 1; i >= 0; i--)
		if (Now >= Pending[i].Due)
		{
			if (Pending[i].Racks > 0)
			{
				const bool bStood = SpawnRack(Pending[i]);
				Pending[i].Due = Now + (bStood ? 0.45 : 4.0);
				const bool bFactory = Pending[i].bFactory, bLast = Pending[i].Racks <= 0;
				const FServerDesign Dz = Pending[i].Design;
				if (bLast)
				{
					Notify(bFactory ? TEXT("Your racks are in, with every server in place. They start as soon as there is power.") : TEXT("Your racks are in and cabled up. The servers come in parts at the loading docks."));
					Pending.RemoveAt(i);
				}
				if (bStood && !bFactory)
				{
					// the servers for it come in parts, like any others
					FPendingDelivery* Kits = Pending.FindByPredicate([&Dz](const FPendingDelivery& X) { return X.Kits > 0 && X.KitName == Dz.Name; });
					if (Kits) Kits->Kits += Dz.PerRack;
					else
					{
						const FBuildState Bz = Dz.Make();
						FPendingDelivery K;
						K.Items = {Bz.Case};
						K.Items.Append(Bz.History);
						K.Kits = Dz.PerRack;
						K.KitName = Dz.Name;
						K.Due = Now + 1.0;
						Pending.Add(K);
					}
				}
				continue;
			}
			if (Pending[i].Kits > 0)
			{
				// one box off the truck at a time, for as long as there is floor to put it on
				Pending[i].Due = Now + (SpawnKit(Pending[i]) ? 0.25 : 3.0);
				if (Pending[i].Kits <= 0) Pending.RemoveAt(i);
				continue;
			}
			const FPendingDelivery D = Pending[i];
			if (D.bPrebuilt && !SpawnPrebuilt(D.Prebuilt)) { Pending[i].Due = Now + 3.0; continue; } // no room for it yet
			Pending.RemoveAt(i);
			if (!D.bPrebuilt) SpawnDelivery(D.Items);
		}
	Accum += DT;
	const bool bSecond = Accum >= 1.f;
	if (bSecond)
	{
		Accum = 0.f;
		TickMarket();
		Demand = 1.f + 0.3f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.05f);
	}
	FRoom& R = Rooms[Stage];
	TArray<APCBuildActor*> Ms = GetMachines();
	if (bSecond)
		for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
			if (!It->Space && Stage == 2 && !It->GetAttachParentActor()) ConnectRack(*It);
	{ TyProf::FScope P(TEXT("SyncCables")); SyncCables(); }
	if (bSecond) { { TyProf::FScope P(TEXT("SyncStaff")); SyncStaff(); SyncBenches(); SyncAisles(); } }
	{ TyProf::FScope P(TEXT("TickTruck")); TickTruck(DT); }
	{ TyProf::FScope P(TEXT("TickCrew")); TickCrew(DT); }
	{ TyProf::FScope P(TEXT("BlinkServers")); BlinkServers(DT); }
	{ TyProf::FScope P(TEXT("TurnFans")); TurnFans(DT); }
	{
		// the first so many servers that can train are lent to the runs; the rest go on earning
		TArray<APCBuildActor*> Can;
		for (APCBuildActor* M : Ms) { M->bTraining = false; if (Stage == 2 && M->bOn && TrainsOn(M)) Can.Add(M); }
		TrainCount = Can.Num();
		ShareServers();
		for (int32 k = 0; k < TrainTake && k < Can.Num(); k++) Can[k]->bTraining = true;
	}
	{ TyProf::FScope P(TEXT("MeasureLinks")); MeasureLinks(Ms); }
	for (APCBuildActor* M : Ms)
		if (M->Outlet && M->Net) bPlaced = true;
	for (ATycoonProp* O : R.Outlets) { O->Load = 0.f; O->Used = 0; }
	struct FEval { APCBuildActor* M; float Rate; float W; };
	TArray<FEval> Ev;
	float Pot = 0.f;
	PotentialDraw = CrahWatts();
	for (APCBuildActor* M : Ms)
	{
		const FMachineStats S = M->State.Stats();
		float W = 0.f;
		float Rate = M->WorkloadIdx >= 0 ? EvalWorkload(S, M->WorkloadIdx, W, CoinFor(M)) : -1.f;
		if (Rate < 0.f || !M->Net) { Rate = 0.f; W = S.Watts * 0.12f; }
		if (M->bTraining) W = S.Watts;
		Pot += W;
		if (M->Outlet)
		{
			M->Outlet->Used++;
			if (M->bOn) { M->Outlet->Load += W; PotentialDraw += W; }
		}
		Ev.Add({M, Rate, W});
	}
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
		if (It->Outlet) { It->Outlet->Load += It->Watts(); It->Outlet->Used++; Pot += It->Watts(); PotentialDraw += It->Watts(); }
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
		if (It->Strip && It->Outlet) It->Outlet->Load += It->Strip->Load;
	// the main breaker takes the whole building with it
	if (!bTripped && PotentialDraw > Capacity())
	{
		TySfx::Play(GetWorld(), TEXT("trip"));
		for (ATycoonProp* O : R.Outlets)
			if (!O->bStrip) { O->bTripped = true; RefreshOutlet(O); }
		Notify(FString::Printf(TEXT("Main breaker tripped! You need %.0f W but only have %.0f W. Switch something off, then reset the breaker."), PotentialDraw, Capacity()));
	}
	bool bAny = false;
	for (const ATycoonProp* O : R.Outlets) bAny |= !O->bStrip && O->bTripped;
	bTripped = bAny;
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
		if (It->Strip) It->Strip->bTripped = !It->Outlet || It->Outlet->bTripped;
	float MachineWatts = 0.f;
	// a liquid cooled rack sends nearly all of its heat away in the water
	for (const FEval& E : Ev) if (E.M->Outlet && !E.M->Outlet->bTripped) MachineWatts += E.M->Rack && E.M->Rack->bLiquid ? E.W * TyHeat::LiquidAir : E.W;
	{ TyProf::FScope P(TEXT("TickHeat")); TickHeat(DT, MachineWatts); }
	float Watts = CrahWatts(), Income = 0.f, Mined[TyCoin::Num] = {};
	float AllRate = 0.f;
	TrainServers = 0;
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) if (It->IsOn()) Watts += It->Watts();
	const float TeamBoost = 1.f + 0.15f * Techs;
	for (const FEval& E : Ev)
	{
		const bool bPowered = E.M->Outlet && !E.M->Outlet->bTripped && E.M->bOn;
		const bool bOnRun = E.M->bTraining;
		if (bOnRun)
		{
			TrainServers++;
			AllRate += E.M->State.Stats().AiScore * HeatEarn * E.M->LinkFactor;
		}
		const bool bRun = bPowered && (E.Rate > 0.f || bOnRun);
		E.M->bRunning = bRun;
		E.M->Income = bRun && !bOnRun ? E.Rate * TeamBoost * HeatEarn * E.M->LinkFactor : 0.f;
		E.M->Watts = bPowered ? E.W : 0.f;
		if (bPowered) Watts += E.W;
		if (bRun) { if (E.M->WorkloadIdx == 2) Mined[CoinFor(E.M)] += E.M->Income; else Income += E.M->Income; }
		if (E.M->LookNow() != E.M->ShownLook) { TyProf::FScope P(TEXT("Rebuild looks")); E.M->Rebuild(); }
	}
	{ TyProf::FScope P(TEXT("TickTraining")); TickTraining(DT, AllRate); }
	Income += Royalties();
	PotentialWatts = Pot;
	TotalWatts = Watts;
	TotalIncome = Income;
	PowerCost = Watts * kPowerRate;
	for (int32 c = 0; c < TyCoin::Num; c++) Coin[c].Held += (double)Mined[c] / CoinPrice(c) * DT;
	Cash += (double)(Income - PowerCost) * DT;
	Lifetime += (double)Income * DT;
}

float ATycoonGameMode::CoinVsUsual(int32 i) const
{
	const TArray<float>& H = Coin[i].Hist;
	if (H.Num() == 0) return 1.f;
	float Avg = 0.f;
	for (float V : H) Avg += V;
	return CoinPrice(i) / FMath::Max(0.01f, Avg / H.Num());
}

void ATycoonGameMode::TickMarket()
{
	for (int32 c = 0; c < TyCoin::Num; c++)
	{
		const TyCoin::FDef& D = TyCoin::Def(c);
		FCoinState& C = Coin[c];
		if (C.Hist.Num() == 0)
		{
			float P = 1.f;
			for (int32 i = 0; i < 120; i++) { P = FMath::Clamp(P * (1.f + (FMath::FRand() - 0.5f) * (D.Jitter + 0.01f) - (P - 1.f) * D.Pull), 0.4f, 2.5f); C.Hist.Add(D.Base * P); }
			C.Market = P;
		}
		// every tick is its own coin toss, with the odd big one: no momentum, so the chart doesn't give away the next second
		float Move = (FMath::FRand() - 0.5f) * D.Jitter * (FMath::FRand() < 0.1f ? 3.f : 1.3f) - (C.Market - 1.f) * D.Pull;
		if (FMath::FRand() < 0.004f)
		{
			static const TCHAR* Up[] = {TEXT("Celebrity posts a picture of a garage. %s soars."), TEXT("Major pizza chain now accepts %s."), TEXT("Analyst says %s is 'probably fine'. Buyers pile in.")};
			static const TCHAR* Down[] = {TEXT("%s exchange CEO 'on holiday' with the company laptop."), TEXT("Regulator asks what %s is. No one knows."), TEXT("Whale sells all their %s to buy a boat.")};
			const bool bUp = FMath::FRand() < 0.5f;
			const FString Line = (bUp ? Up : Down)[FMath::RandRange(0, 2)];
			News = Line.Replace(TEXT("%s"), D.Name);
			Move += (bUp ? 1.f : -1.f) * (0.18f + FMath::FRand() * 0.22f);
			Notify(TEXT("CoinBay: ") + News);
		}
		C.Market = FMath::Clamp(C.Market * (1.f + Move), 0.2f, 5.f);
		C.Hist.Add(CoinPrice(c));
		while (C.Hist.Num() > 120) C.Hist.RemoveAt(0);
	}
	if (!bTrader) return;
	// Kev has no crystal ball: he compares what is on the screen right now
	if (bAutoMine)
	{
		int32 Best = MineCoin;
		for (int32 c = 0; c < TyCoin::Num; c++) if (Coin[c].Market > Coin[Best].Market) Best = c;
		// machines can each be on a coin of their own (set pc1 mine moonrock); Kev looks after those too
		bool bMove = Best != MineCoin && Coin[Best].Market > Coin[MineCoin].Market * 1.15f;
		int32 Worst = -1;
		for (APCBuildActor* M : GetMachines())
		{
			const int32 c = CoinFor(M);
			if (M->WorkloadIdx != 2 || !M->bRunning || Coin[Best].Market <= Coin[c].Market * 1.15f) continue;
			bMove = true;
			if (Worst < 0 || Coin[c].Market < Coin[Worst].Market) Worst = c;
		}
		if (bMove)
		{
			// he moves them as often as he likes, but only mentions it now and then
			const double T = GetWorld()->GetTimeSeconds();
			if (Worst >= 0 && T >= KevMoved) { KevMoved = T + 180.0; Notify(FString::Printf(TEXT("Kev moved your miners to %s. It pays %d%% more right now."), TyCoin::Def(Best).Name, FMath::RoundToInt((Coin[Best].Market / Coin[Worst].Market - 1.f) * 100.f))); }
			MineAll(Best);
		}
	}
	for (int32 c = 0; c < TyCoin::Num; c++)
	{
		const double Worth = Coin[c].Held * CoinPrice(c);
		if (Worth < 25.0) continue;
		// a price you set yourself goes before his own rule
		const bool bYours = SellAt[c] > 0.0;
		if (bYours ? CoinPrice(c) < SellAt[c] : !bAutoSell || CoinVsUsual(c) < 1.f + KevAt / 100.f) continue;
		SellCoins(1.0, c, true);
		KevSold += Worth;
		KevMonth += Worth;
		KevSales++;
		KevCoin = c;
	}
	// one message for the first sale, then quiet for five minutes however often the price crosses the line; CoinBay has the running total
	const double Clock = GetWorld()->GetTimeSeconds();
	if (KevSales > 0 && Clock >= KevQuiet)
	{
		Notify(KevSales == 1 ? FString::Printf(TEXT("Kev sold your %s for $%.0f. He keeps selling while the price is good."), TyCoin::Def(KevCoin).Name, KevSold)
			: FString::Printf(TEXT("Kev has sold coins for $%.0f since he last told you."), KevSold));
		KevQuiet = Clock + 300.0;
		KevSold = 0.0;
		KevSales = 0;
	}
}

void ATycoonGameMode::BuyCoins(double Usd, int32 i)
{
	if (Cash < Usd || Usd <= 0.0) return;
	TySfx::Play(GetWorld(), TEXT("coins"));
	Cash -= Usd;
	Coin[i].Held += Usd / CoinPrice(i);
}

void ATycoonGameMode::SellCoins(double Frac, int32 i, bool bQuiet)
{
	const double N = Coin[i].Held * FMath::Clamp(Frac, 0.0, 1.0);
	if (N > 0.0 && !bQuiet) TySfx::Play(GetWorld(), TEXT("coins"));
	Coin[i].Held -= N;
	Cash += N * CoinPrice(i);
}

void ATycoonGameMode::HireTech(int32 Delta)
{
	if (Delta > 0)
	{
		if (Stage == 0) { Notify(TEXT("There's no room for staff in a garage. You can hire once you move to the warehouse.")); return; }
		if (Cash < TechCost || Techs >= 5) return;
		Cash -= TechCost;
		TySfx::Play(GetWorld(), TEXT("hire"));
		Notify(Stage == 2 ? TEXT("Engineer hired. They brought their own workbench.") : TEXT("Engineer hired. Running machines earn 15% more."));
	}
	Techs = FMath::Clamp(Techs + Delta, 0, 5);
}

void ATycoonGameMode::ToggleTrader()
{
	if (bTrader) { bTrader = false; return; }
	if (Stage == 0) { Notify(TEXT("There's no room for staff in a garage. You can hire once you move to the warehouse.")); return; }
	if (Cash < TraderCost) return;
	Cash -= TraderCost;
	TySfx::Play(GetWorld(), TEXT("hire"));
	bTrader = true;
	Notify(TEXT("Kev is on the team. He keeps your miners on the coin that pays best. You can let him sell too, on CoinBay."));
}

void ATycoonGameMode::ResetBreaker()
{
	if (!bTripped) { Notify(TEXT("The breaker is fine.")); return; }
	if (PotentialDraw > Capacity())
	{
		TySfx::Play(GetWorld(), TEXT("error"));
		Notify(FString::Printf(TEXT("It would trip again: %.0f W on %.0f W. Switch a PC off or hire the electrician."), PotentialDraw, Capacity()));
		return;
	}
	for (ATycoonProp* O : Rooms[Stage].Outlets)
		if (!O->bStrip && O->bTripped) { O->bTripped = false; RefreshOutlet(O); }
	bTripped = false;
	TySfx::Play(GetWorld(), TEXT("reset"));
	Notify(TEXT("Breaker reset. Machines are back online."));
}

bool ATycoonGameMode::BuyBreaker()
{
	if (ElecJobs[Stage] >= MaxElecJobs(Stage)) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("This building can't get any more power.")); return false; }
	const int32 Price = ElecCost(Stage, ElecJobs[Stage]);
	if (Cash < Price) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash for the electrician.")); return false; }
	TySfx::Play(GetWorld(), TEXT("zap"));
	Cash -= Price;
	const float Add = SupplyAdd(Stage, ElecJobs[Stage]);
	ElecJobs[Stage]++;
	Notify(FString::Printf(TEXT("The electrician gave you %.0f W more. You now have %.0f W."), Add, Capacity()));
	return true;
}

FVector DeliverySpot(UWorld* W, FRoom& R)
{
	if (R.Delivery.Num() == 0) return R.Start;
	for (const FVector& S : R.Delivery)
	{
		bool bFree = true;
		for (TActorIterator<APartActor> It(W); It; ++It)
		{
			if (It->GetAttachParentActor()) continue;
			const FVector L = It->GetActorLocation();
			if (FVector::DistXY(L, S) < 48.f && FMath::Abs(L.Z - S.Z) < 60.f) { bFree = false; break; }
		}
		for (TActorIterator<APCBuildActor> It(W); It && bFree; ++It)
		{
			if (It->GetAttachParentActor()) continue;
			const FVector L = It->GetActorLocation();
			if (FVector::DistXY(L, S) < 58.f && FMath::Abs(L.Z - S.Z) < 60.f) bFree = false;
		}
		if (bFree) return S;
	}
	const int32 I = R.NextDelivery++;
	return R.Delivery[I % R.Delivery.Num()] + FVector(0, 0, 32.f * (1 + I / R.Delivery.Num()));
}

void ATycoonGameMode::EnsureName(APCBuildActor* M)
{
	TSet<FString> Taken;
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
		if (*It != M && It->bFinished && !It->IsActorBeingDestroyed() && !It->MachineName.IsEmpty()) Taken.Add(It->Handle());
	if (!M->MachineName.IsEmpty() && !Taken.Contains(M->Handle())) return;
	const TCHAR* Kind = M->IsNode() ? TEXT("Server") : TEXT("PC");
	for (int32 n = 1; ; n++)
	{
		M->MachineName = FString::Printf(TEXT("%s %02d"), Kind, n);
		if (!Taken.Contains(M->Handle())) break;
	}
}

static FString DesignKey(const FBuildState& B)
{
	auto List = [](TArray<FName> A)
	{
		A.Sort(FNameLexicalLess());
		FString Out;
		for (FName N : A) Out += N.ToString() + TEXT(",");
		return Out;
	};
	return B.Case.ToString() + TEXT("|") + B.Board.ToString() + TEXT("|") + B.Cpu.ToString() + TEXT("|") + B.Cooler.ToString()
		+ TEXT("|") + List(B.Rams) + TEXT("|") + List(B.Gpus) + TEXT("|") + List(B.Storages) + TEXT("|") + List(B.Psus);
}

void ATycoonGameMode::LearnDesign(const FBuildState& B)
{
	if (!FCatalog::Find(B.Case) || !B.CheckBoot().IsEmpty()) return;
	const FString Key = DesignKey(B);
	for (const FBuildState& D : Designs) if (DesignKey(D) == Key) return;
	Designs.Add(B);
	if (Designs.Num() > 24) Designs.RemoveAt(0);
}

int32 ATycoonGameMode::DesignPrice(const FBuildState& B) const
{
	int32 Sum = 0;
	auto Add = [&Sum](FName Id) { if (const FPartDef* D = FCatalog::Find(Id)) Sum += D->Price; };
	Add(B.Case);
	for (FName Id : B.History) Add(Id);
	return Sum;
}

const TArray<ATycoonGameMode::FPrebuiltTier>& ATycoonGameMode::PrebuiltTiers()
{
	static TArray<FPrebuiltTier> Tiers;
	if (Tiers.Num() > 0) return Tiers;
	auto Add = [](const TCHAR* Name, float Premium, std::initializer_list<const TCHAR*> Parts)
	{
		FPrebuiltTier T{Name, Premium, FBuildState(), 0};
		int32 Sum = 0;
		for (const TCHAR* Id : Parts)
			if (const FPartDef* D = FCatalog::Find(FName(Id)))
			{
				T.State.Install(*D);
				Sum += D->Price;
			}
		T.Price = FMath::CeilToInt(Sum * (1.f + Premium) / 5.f) * 5;
		Tiers.Add(T);
	};
	// the premium is for not having to pick the parts or build it, so it grows with the work
	Add(TEXT("Basic"), 0.10f, {TEXT("case_mini"), TEXT("mb_a320"), TEXT("cpu_ath3000"), TEXT("cool_stock"), TEXT("ram_ddr4_8"), TEXT("sto_2"), TEXT("psu_450")});
	Add(TEXT("Gaming"), 0.15f, {TEXT("case_mid"), TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_8"), TEXT("ram_ddr4_8"), TEXT("sto_2"), TEXT("amd_rx580"), TEXT("psu_450")});
	Add(TEXT("Extreme"), 0.25f, {TEXT("case_mid"), TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("ram_ddr4_16"), TEXT("ram_ddr4_16"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx5090"), TEXT("nv_rtx5090"), TEXT("psu_1600")});
	return Tiers;
}

bool ATycoonGameMode::BuyPrebuilt(int32 Index)
{
	const TArray<FPrebuiltTier>& Tiers = PrebuiltTiers();
	if (!bBooted || !Tiers.IsValidIndex(Index)) return false;
	const int32 Price = Tiers[Index].Price;
	if (Cash < Price) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash.")); return false; }
	TySfx::Play(GetWorld(), TEXT("order"));
	Cash -= Price;
	static const float Delay[3] = {9.f, 7.f, 5.f};
	FPendingDelivery P;
	P.bPrebuilt = true;
	P.Prebuilt = Tiers[Index].State;
	P.Due = GetWorld()->GetTimeSeconds() + Delay[Stage];
	Pending.Add(P);
	Notify(FString::Printf(TEXT("Ordered the %s PC ($%d). It arrives assembled at the %s."), Tiers[Index].Name, Price, *Rooms[Stage].DeliveryName));
	return true;
}

bool ATycoonGameMode::KnowsBuild(const APCBuildActor* B) const
{
	const FPartDef* C = B ? FCatalog::Find(B->State.Case) : nullptr;
	if (!C) return false;
	for (const FBuildState& D : Designs)
		if (const FPartDef* X = FCatalog::Find(D.Case))
			if (X->Tag3 == C->Tag3) return true;
	return false;
}

int32 ATycoonGameMode::AutoAssemble(APCBuildActor* B, int32 MaxParts)
{
	if (!B || B->bFinished) return 0;
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController());
	TArray<APartActor*> Loose;
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
	{
		APartActor* P = *It;
		if (P->IsActorBeingDestroyed() || P->GetAttachParentActor() || !FCatalog::Find(P->PartId)) continue;
		if (PC && (P == PC->Held || P == PC->Ghost || P == PC->Build.Anim.Get() || P == PC->Build.Src.Get())) continue;
		if (FVector::Dist(P->GetActorLocation(), B->GetActorLocation()) > 900.f) continue;
		Loose.Add(P);
	}
	Loose.Sort([](const APartActor& A, const APartActor& C) { return FCatalog::Find(A.PartId)->Price > FCatalog::Find(C.PartId)->Price; });
	auto Put = [&](EPartCat Cat) -> bool
	{
		for (int32 i = 0; i < Loose.Num(); i++)
		{
			const FPartDef* D = FCatalog::Find(Loose[i]->PartId);
			if (D->Cat != Cat || !B->State.CanInstall(*D).IsEmpty()) continue;
			if (!B->TryInstall(D->Id).IsEmpty()) continue;
			if (Loose[i]->bBoxed) Loose[i]->Unbox();
			Loose[i]->Destroy();
			Loose.RemoveAt(i);
			return true;
		}
		return false;
	};
	int32 Done = 0;
	while (Done < MaxParts)
	{
		const FBuildState& St = B->State;
		bool bPut = false;
		if (St.Board.IsNone()) bPut = Put(EPartCat::Motherboard);
		else if (St.Cpu.IsNone() && Put(EPartCat::CPU)) bPut = true;
		else if (!St.Cpu.IsNone() && St.Cooler.IsNone() && Put(EPartCat::Cooler)) bPut = true;
		else if (Put(EPartCat::RAM)) bPut = true;
		else if (St.Storages.Num() == 0 && Put(EPartCat::Storage)) bPut = true;
		else if (St.Psus.Num() == 0 && Put(EPartCat::PSU)) bPut = true;
		else
		{
			// a card only goes in if the power supplies can carry it, with another supply added if one is lying around
			const FPartDef* Card = nullptr;
			for (APartActor* P : Loose)
			{
				const FPartDef* D = FCatalog::Find(P->PartId);
				if (D->Cat == EPartCat::GPU && St.CanInstall(*D).IsEmpty()) { Card = D; break; }
			}
			if (Card && St.Psus.Num() > 0)
			{
				const FMachineStats S = St.Stats();
				if (S.Watts + Card->Watts <= S.PsuWatts * 0.9f) bPut = Put(EPartCat::GPU);
				else bPut = Put(EPartCat::PSU);
			}
		}
		if (!bPut) break;
		Done++;
	}
	return Done;
}

bool ATycoonGameMode::SpawnPrebuilt(const FBuildState& Design)
{
	FRoom& R = Rooms[Stage];
	const FPartDef* CaseD = FCatalog::Find(Design.Case);
	if (!CaseD) return true;
	FVector At;
	bool bRoom = false;
	for (int32 i = 0; i < R.Delivery.Num() && !bRoom; i += 4) bRoom = FreeFloor(R.Delivery[i], PartHalfExtent(*CaseD), At);
	if (!bRoom) return false;
	APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), Design.Case, At);
	M->State = Design;
	M->bFinished = true;
	M->bOn = false;
	M->bStaffJob = true;
	const bool bNode = M->IsNode();
	EnsureName(M);
	M->Rebuild();
	AutoWorkload(M);
	TySfx::Play(GetWorld(), TEXT("delivery"));
	Notify(FString::Printf(TEXT("%s arrived assembled at the %s. %s"), *M->MachineName, *R.DeliveryName,
		bNode ? TEXT("Carry it to a rack.") : TEXT("Put it where you want it and cable it up.")));
	return true;
}

ARackActor* ATycoonGameMode::StandRack(bool bQuiet)
{
	if (Stage != 2) return nullptr;
	TSet<const ATycoonProp*> Taken;
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) if (It->Space) Taken.Add(It->Space);
	for (ATycoonProp* O : Rooms[2].Outlets)
	{
		if (!O->bRackFeed || Taken.Contains(O)) continue;
		ARackActor* Rk = ARackActor::Spawn(GetWorld(), O->GetActorLocation(), FRotator::ZeroRotator);
		ConnectRack(Rk, bQuiet);
		return Rk;
	}
	return nullptr;
}

void ATycoonGameMode::SpawnDelivery(const TArray<FName>& All)
{
	TArray<FName> Items;
	int32 Racked = 0, Cooled = 0;
	for (FName Id : All)
		if (Stage == 2 && Id == FName("rack_42")) { if (StandRack(true)) Racked++; else ToTruck(Id, 1); }
		else if (Stage == 2 && Id == FName("rack_liquid")) { if (FitLiquid()) Cooled++; else ToTruck(Id, 1); }
		else if (Stage == 1 && (Id == FName("fan_drum") || Id == FName("ac_floor"))) { if (!InstallCooler(Id)) Items.Add(Id); }
		else Items.Add(Id);
	if (Racked + Cooled > 0) TySfx::Play(GetWorld(), TEXT("delivery"));
	if (Racked > 0) Notify(Racked == 1 ? FString(TEXT("Your new rack has been installed at the end of the row.")) : FString::Printf(TEXT("Your %d new racks have been installed."), Racked));
	if (Cooled > 0) Notify(FString::Printf(TEXT("%d rack%s liquid cooling now."), Cooled, Cooled == 1 ? TEXT(" has") : TEXT("s have")));
	if (Items.Num() == 0) return;
	FRoom& R = Rooms[Stage];
	const FVector Half = TyBox::PackageHalf(Items);
	// the next clear spot in the delivery area
	for (int32 n = 0; n < FMath::Max(1, R.Delivery.Num()); n++)
	{
		const int32 Place = R.NextDelivery++;
		const FVector Spot = R.Delivery.Num() > 0 ? R.Delivery[Place % R.Delivery.Num()] : R.Start;
		const float Yaw = FMath::FRandRange(-12.f, 12.f);
		if (!TyLayout::RoomFor(GetWorld(), FVector(Spot.X, Spot.Y, R.Origin.Z + 0.5f), FRotator(0, Yaw, 0), Half, nullptr)) continue;
		ACardboardActor* Box = ACardboardActor::Spawn(GetWorld(), ECardboard::Package, TyBox::RestingPlace(GetWorld(), Spot, Half, Yaw), FRotator(0, Yaw, 0), Half, 1, Items);
		if (Docks.IsValidIndex(Place % 3) && Stage == 2) Docks[Place % 3]->Bring(Box);
		Notify(FString::Printf(TEXT("Your delivery is at the %s."), *R.DeliveryName));
		TySfx::Play(GetWorld(), TEXT("delivery"));
		return;
	}
	for (FName Id : Items) ToTruck(Id, 1);
	bUnboxed = true;
	Notify(FString::Printf(TEXT("The %s is full. Your order waits in the truck and comes in as soon as there is room."), *R.DeliveryName));
}

bool ATycoonGameMode::Order(const TArray<FName>& Items, int64 Price)
{
	if (Items.Num() == 0) return false;
	for (FName Id : Items)
	{
		const FPartDef* D = FCatalog::Find(Id);
		if (!D) return false;
		if (D->Stage > Stage) { Notify(TEXT("That item isn't available at your current location.")); return false; }
	}
	if (Cash < Price) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash.")); return false; }
	TySfx::Play(GetWorld(), TEXT("order"));
	Cash -= Price;
	bBoughtAny = true;
	static const float Delay[3] = {7.f, 5.f, 3.f};
	FPendingDelivery P;
	P.Items = Items;
	P.Due = GetWorld()->GetTimeSeconds() + Delay[Stage] + FMath::FRandRange(0.f, 2.f);
	Pending.Add(P);
	Notify(Items.Num() == 1
		? FString::Printf(TEXT("Ordered %s ($%lld). It will be delivered to the %s."), *FCatalog::Find(Items[0])->Label(), Price, *Rooms[Stage].DeliveryName)
		: FString::Printf(TEXT("Ordered %d things ($%lld). They arrive together at the %s."), Items.Num(), Price, *Rooms[Stage].DeliveryName));
	return true;
}

bool ATycoonGameMode::BuyPart(FName Id)
{
	const FPartDef* D = FCatalog::Find(Id);
	return D && Order({Id}, D->Price);
}

void ATycoonGameMode::CartAdd(FName Id, int32 Delta)
{
	CartSet(Id, Cart.FindRef(Id) + Delta);
}

void ATycoonGameMode::CartSet(FName Id, int32 Count)
{
	const FPartDef* D = FCatalog::Find(Id);
	if (!D || (Count > 0 && D->Stage > Stage)) return;
	Count = FMath::Clamp(Count, 0, MaxCart);
	if (Id == FName("rack_42") && Count > 0)
	{
		// racks are stood in their spaces by the movers, so there is no point in buying more than fit
		int32 Free = TyDC::Pods * 2 * TyDC::Spaces;
		for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) Free--;
		for (const FPendingDelivery& P : Pending) for (FName X : P.Items) Free -= X == Id ? 1 : 0;
		if (Count > Free)
		{
			Notify(Free <= 0 ? FString(TEXT("Every rack space in the hall is taken.")) : FString::Printf(TEXT("There is room for %d more racks."), Free));
			Count = FMath::Max(0, Free);
		}
	}
	if (Count == 0) Cart.Remove(Id);
	else Cart.Add(Id, Count);
}

int64 ATycoonGameMode::CartTotal() const
{
	int64 Sum = 0;
	for (const auto& KV : Cart)
		if (const FPartDef* D = FCatalog::Find(KV.Key)) Sum += (int64)D->Price * KV.Value;
	return Sum;
}

bool ATycoonGameMode::Checkout()
{
	TArray<FName> Items;
	for (const auto& KV : Cart)
		for (int32 i = 0; i < KV.Value; i++) Items.Add(KV.Key);
	if (!Order(Items, CartTotal())) return false;
	Cart.Reset();
	return true;
}

TArray<APartActor*> ATycoonGameMode::Sellable(FName Id) const
{
	TArray<APartActor*> Out;
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController());
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
	{
		APartActor* P = *It;
		if (P->IsActorBeingDestroyed() || P->GetAttachParentActor() || (!Id.IsNone() && P->PartId != Id)) continue;
		if (PC && (P == PC->Held || P == PC->Ghost || P == PC->Build.Anim.Get() || P == PC->Build.Src.Get())) continue;
		const FPartDef* D = FCatalog::Find(P->PartId);
		if (D && SellPrice(*D) > 0) Out.Add(P);
	}
	return Out;
}

TArray<ACoolerActor*> ATycoonGameMode::Standing(FName Id) const
{
	TArray<ACoolerActor*> Out;
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
	{
		const FPartDef* D = FCatalog::Find(It->PartId);
		if (!It->IsActorBeingDestroyed() && D && SellPrice(*D) > 0 && (Id.IsNone() || It->PartId == Id)) Out.Add(*It);
	}
	return Out;
}

int32 ATycoonGameMode::SellParts(FName Id, int32 Count)
{
	const FPartDef* D = FCatalog::Find(Id);
	if (!D) return 0;
	int32 N = 0;
	while (N < Count && SellPart(Id)) N++;
	if (N > 1)
	{
		// one line for the lot
		Msgs.RemoveAll([D](const FToast& T) { return T.Text.StartsWith(FString::Printf(TEXT("Sold %s for"), *D->Label())); });
		Notify(FString::Printf(TEXT("Sold %d of %s for $%lld."), N, *D->Label(), (int64)N * SellPrice(*D)));
	}
	return N;
}

bool ATycoonGameMode::SellPart(FName Id)
{
	const FPartDef* D = FCatalog::Find(Id);
	TArray<APartActor*> Have = Sellable(Id);
	TArray<ACoolerActor*> InUse = Standing(Id);
	if (!D || Id.IsNone() || Have.Num() + InUse.Num() == 0) return false;
	if (Have.Num() > 0) Have.Last()->Destroy();
	else
	{
		// nothing lying around: one that is set up in the room. Prefer one that isn't plugged in.
		ACoolerActor* Out = InUse[0];
		for (ACoolerActor* C : InUse) if (!C->Outlet) Out = C;
		TyCable::Disconnect(GetWorld(), Out, false);
		Out->DropStrip();
		Out->Destroy();
		SyncCables();
	}
	Cash += SellPrice(*D);
	TySfx::Play(GetWorld(), TEXT("coins"));
	Notify(FString::Printf(TEXT("Sold %s for $%d."), *D->Label(), SellPrice(*D)));
	return true;
}

TArray<APCBuildActor*> ATycoonGameMode::SellableMachines() const
{
	TArray<APCBuildActor*> Out;
	const ATycoonPlayerController* PC = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController());
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
	{
		APCBuildActor* M = *It;
		if (M->IsActorBeingDestroyed() || (M->GetAttachParentActor() && !M->Rack)) continue;
		if (PC && (M == PC->Held || M == PC->Ghost || M == PC->Build.PC.Get())) continue;
		Out.Add(M);
	}
	return Out;
}

int32 ATycoonGameMode::MachinePrice(const APCBuildActor* M)
{
	int32 Sum = 0;
	auto Add = [&Sum](FName Id) { if (const FPartDef* D = Id.IsNone() ? nullptr : FCatalog::Find(Id)) Sum += SellPrice(*D); };
	const FBuildState& S = M->State;
	Add(S.Case); Add(S.Board); Add(S.Cpu); Add(S.Cooler);
	for (FName Id : S.Rams) Add(Id);
	for (FName Id : S.Storages) Add(Id);
	for (FName Id : S.Psus) Add(Id);
	for (FName Id : S.Gpus) Add(Id);
	for (FName Id : M->Kit) Add(Id);
	return Sum;
}

bool ATycoonGameMode::SellMachine(uint32 Id)
{
	for (APCBuildActor* M : SellableMachines())
	{
		if (M->GetUniqueID() != Id) continue;
		const int32 Price = MachinePrice(M);
		const FString What = !M->MachineName.IsEmpty() ? M->MachineName : M->State.History.Num() > 1 ? FString(TEXT("the unfinished PC")) : FString(TEXT("the empty case"));
		if (M->Rack) M->Rack->Unmount(M);
		TyCable::Disconnect(GetWorld(), M, true);
		M->Destroy();
		SyncCables();
		Cash += Price;
		TySfx::Play(GetWorld(), TEXT("coins"));
		Notify(FString::Printf(TEXT("Sold %s for $%d."), *What, Price));
		return true;
	}
	return false;
}

int32 ATycoonGameMode::UpgradeCost() const
{
	static const int32 Cost[3] = {75000, 2000000, 0};
	return Cost[Stage];
}

void ATycoonGameMode::MoveEverything(int32 From, int32 To)
{
	FRoom& N = Rooms[To];
	TArray<int32> Placed;
	Placed.SetNumZeroed(N.Outlets.Num());
	TArray<APCBuildActor*> Ms = GetMachines();
	for (APCBuildActor* M : Ms)
	{
		if (M->Rack) continue;
		TyCable::Disconnect(GetWorld(), M, false);
		bool bDone = false;
		{
			FVector SL; FRotator SR;
			M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			if (TyLayout::FreeMachineSpot(GetWorld(), N, M, SL, SR)) { M->SetActorLocationAndRotation(SL, SR); bDone = true; }
		}
		for (int32 i = 0; i < N.Outlets.Num() && !bDone; i++)
		{
			ATycoonProp* O = N.Outlets[i];
			if (Placed[i] >= O->Sockets) continue;
			const FVector Right = FVector::CrossProduct(FVector::UpVector, O->Facing);
			const float Off = (Placed[i] - (O->Sockets - 1) * 0.5f) * 80.f;
			const FVector P = FVector(O->GetActorLocation().X, O->GetActorLocation().Y, N.Origin.Z) + O->Facing * 85.f + Right * Off;
			M->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			M->SetActorLocationAndRotation(P, FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-O->Facing.X, O->Facing.Y)), 0));
			Placed[i]++;
			bDone = true;
		}
		if (!bDone) M->SetActorLocation(DeliverySpot(GetWorld(), N));
	}
	{
		// the movers cable everything up again at the new place
		const int32 Was = Stage;
		Stage = To;
		for (APCBuildActor* M : Ms)
			if (!M->Rack) TyCable::AutoAll(this, M);
		Stage = Was;
	}
	// fans and the AC get packed up and come along as loose items
	const int32 WasAt = Stage;
	Stage = To;
	const FVector Dock = N.Delivery.Num() > 0 ? N.Delivery[0] : N.Start;
	TArray<APartActor*> Loose; // what comes off the truck below has its place already
	for (TActorIterator<APartActor> It(GetWorld()); It; ++It) if (!It->GetAttachParentActor() && !It->IsActorBeingDestroyed()) Loose.Add(*It);
	for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
	{
		if (It->IsActorBeingDestroyed()) continue;
		TyCable::Disconnect(GetWorld(), *It, false);
		It->DropStrip();
		ToTruck(It->PartId, 1);
		It->SetActorEnableCollision(false);
		It->Destroy();
	}
	for (APartActor* P : Loose)
	{
		FTransform Home;
		FVector Floor;
		if (TyLayout::PutAway(GetWorld(), N, P, Home)) P->SetActorTransform(Home);
		else if ((!TyLayout::Storable(P->PartId) || (FCatalog::Find(P->PartId) && FCatalog::Find(P->PartId)->Cat == EPartCat::Case)) && FreeFloor(Dock, P->Box->GetUnscaledBoxExtent(), Floor)) P->SetActorLocation(Floor);
		else { ToTruck(P->PartId, 1); P->Destroy(); }
	}
	Stage = WasAt;
	for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It)
		if (!It->GetAttachParentActor()) It->SetActorLocation(DeliverySpot(GetWorld(), N));
	for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
		if (!It->GetAttachParentActor() && !It->bFinished) It->SetActorLocation(DeliverySpot(GetWorld(), N));
}

bool ATycoonGameMode::Upgrade()
{
	if (Stage >= 2) { Notify(TEXT("You're already in the biggest facility. The gigafactory is coming soon.")); return false; }
	if (Cash < UpgradeCost()) { Notify(TEXT("Not enough cash to move.")); return false; }
	TySfx::Play(GetWorld(), TEXT("move"));
	Cash -= UpgradeCost();
	if (!Rooms[Stage + 1].bBuilt) BuildRoom(Stage + 1);
	MoveEverything(Stage, Stage + 1);
	Stage++;
	bTripped = false;
	TeleportPlayers();
	ApplyExposure();
	Notify(FString::Printf(TEXT("You moved into the %s. Your machines and parts came with you."), *StageName()));
	return true;
}

FString ATycoonGameMode::Objective() const
{
	if (!bBoughtAny) return TEXT("Go to the laptop (E) and order parts: a case, board, CPU, cooler, RAM, drive and PSU.");
	if (!bUnboxed) return TEXT("Your order arrives at the door. Open the package (E), then pick up a box (E) to unpack it.");
	if (!bCasePlaced) return TEXT("Put the case down anywhere you like (E on a table or the floor). Then install parts by aiming them at it.");
	if (!bBooted) return TEXT("Hold a part, aim at the case and press E to install it. Press F to power on when done.");
	if (!bPlaced) return TEXT("Put the PC down, then cable it: hold a cable, press E on the PC, walk it over to the outlet or network box and press E. Starting at the outlet works too.");
	return TEXT("Open the laptop > Machines to pick workloads. Earn cash, buy better parts, upgrade your building.");
}

void ATycoonGameMode::ApplyExposure()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (ATycoonCharacter* C = Cast<ATycoonCharacter>(It->Get()->GetPawn())) C->SetExposure(Rooms[Stage].Exposure);
	ApplyLook();
}

void ATycoonGameMode::TeleportPlayers()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APawn* P = It->Get()->GetPawn())
		{
			P->SetActorLocation(Rooms[Stage].Start);
			It->Get()->SetControlRotation(FRotator(0, 0, 0));
		}
	}
}

// ---------------------------------------------------------------- props
// Blender-made room props (Art/blender/props.py). Wall props have their front on +Y.
static void Prop(FPrimBatch& B, const TCHAR* Name, const FVector& Loc, float Yaw = 0.f, const TMap<FName, FLinearColor>& Tints = TMap<FName, FLinearColor>())
{
	const FString Path = FString::Printf(TEXT("/Game/Props/SM_P_%s.SM_P_%s"), Name, Name);
	if (!B.AddMesh(*Path, FTransform(FRotator(0, Yaw, 0), Loc), Tints)) UE_LOG(LogTemp, Error, TEXT("[Props] missing %s"), *Path);
}

// ---------------------------------------------------------------- lights

void ATycoonGameMode::AddRect(FVector Loc, float W, float Hh, float Cd, FLinearColor Col, float Atten)
{
	const FTransform T(FRotator(-90, 0, 0), Loc);
	ARectLight* A = GetWorld()->SpawnActorDeferred<ARectLight>(ARectLight::StaticClass(), T);
	A->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	A->FinishSpawning(T);
	if (URectLightComponent* C = Cast<URectLightComponent>(A->GetLightComponent()))
	{
		C->SetSourceWidth(W); C->SetSourceHeight(Hh);
		C->SetIntensity(Cd);
		C->SetLightColor(Col);
		C->SetAttenuationRadius(Atten);
	}
}

void ATycoonGameMode::AddPoint(FVector Loc, float Cd, FLinearColor Col, float Atten)
{
	const FTransform T(FRotator::ZeroRotator, Loc);
	APointLight* A = GetWorld()->SpawnActorDeferred<APointLight>(APointLight::StaticClass(), T);
	A->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	A->FinishSpawning(T);
	if (UPointLightComponent* C = Cast<UPointLightComponent>(A->GetLightComponent()))
	{
		C->SetIntensity(Cd); C->SetLightColor(Col); C->SetAttenuationRadius(Atten);
		C->SetCastShadows(false);
	}
}

// ---------------------------------------------------------------- rooms

static void Shell(FPrimBatch& B, FVector O, float HX, float HY, float H, FLinearColor Floor, float FloorRough, FLinearColor Wall, FLinearColor Ceil, bool bWindow = false)
{
	B.Box(O + FVector(0, 0, -10), FVector(2 * HX + 40, 2 * HY + 40, 20), Floor, 0.f, FloorRough, 0.f, true);
	B.Box(O + FVector(-HX - 10, 0, H * 0.5f), FVector(20, 2 * HY + 40, H), Wall, 0.f, 0.9f, 0.f, true);
	if (!bWindow) B.Box(O + FVector(HX + 10, 0, H * 0.5f), FVector(20, 2 * HY + 40, H), Wall, 0.f, 0.9f, 0.f, true);
	else
	{
		// the wall in four pieces, around a hole for the window
		const float Y0 = 62.f, Y1 = 208.f, Z0 = 124.f, Z1 = 234.f;
		auto Piece = [&](float A, float C, float Lo, float Hi) { B.Box(O + FVector(HX + 10, (A + C) * 0.5f, (Lo + Hi) * 0.5f), FVector(20, C - A, Hi - Lo), Wall, 0.f, 0.9f, 0.f, true); };
		Piece(-HY - 20, Y0, 0, H);
		Piece(Y1, HY + 20, 0, H);
		Piece(Y0, Y1, 0, Z0);
		Piece(Y0, Y1, Z1, H);
		B.Solid(O + FVector(HX + 22, (Y0 + Y1) * 0.5f, (Z0 + Z1) * 0.5f), FVector(4, Y1 - Y0, Z1 - Z0));
		// frame, sill and the top bar of the sash, which is pushed up
		const FLinearColor Trim(0.86f, 0.86f, 0.83f);
		const float Mid = (Y0 + Y1) * 0.5f;
		for (float Y : {Y0 - 4.f, Y1 + 4.f}) B.Box(O + FVector(HX - 1.5f, Y, (Z0 + Z1) * 0.5f), FVector(5, 9, Z1 - Z0 + 16), Trim);
		B.Box(O + FVector(HX - 1.5f, Mid, Z1 + 4), FVector(5, Y1 - Y0 + 16, 9), Trim);
		B.Box(O + FVector(HX - 6, Mid, Z0 - 2.5f), FVector(34, Y1 - Y0 + 24, 5), Trim);
		B.Box(O + FVector(HX + 6, Mid, 190), FVector(4, Y1 - Y0, 6), Trim);
		B.Box(O + FVector(HX + 6, Mid, 212), FVector(4, 5, Z1 - 190), Trim);
		// outside: a sky all the way round, grass, and asphalt from the garage door to the road
		for (const TCHAR* Name : {TEXT("SkyDome"), TEXT("Yard")})
		{
			Prop(B, Name, O + FVector(0, 0, -4));
			if (B.Meshes.Num() == 0) continue;
			UStaticMeshComponent* M = B.Meshes.Last();
			M->SetCastShadow(false);
			M->SetAffectDistanceFieldLighting(false);
			M->SetAffectDynamicIndirectLighting(false);
		}
		// a fence behind the house, with bushes over it
		const FLinearColor Hedge(0.06f, 0.2f, 0.04f), Wood(0.36f, 0.23f, 0.11f);
		for (int32 i = -40; i <= 40; i++) B.Box(O + FVector(HX + 420, Mid + i * 26.f, 66), FVector(5, 23.5f, 140), i % 2 ? Wood : Wood * 0.85f, 0.f, 0.9f, 0.3f);
		for (int32 i = -5; i <= 5; i++) B.Add(EShape::Sphere, O + FVector(HX + 600 + (i & 1) * 90, Mid + i * 230.f, 90), FVector(300, 290, 200 + (i & 1) * 60), FRotator::ZeroRotator, Hedge, 0.f, 0.95f, 0.25f);
	}
	B.Box(O + FVector(0, -HY - 10, H * 0.5f), FVector(2 * HX + 40, 20, H), Wall, 0.f, 0.9f, 0.f, true);
	B.Box(O + FVector(0, HY + 10, H * 0.5f), FVector(2 * HX + 40, 20, H), Wall, 0.f, 0.9f, 0.f, true);
	B.Box(O + FVector(0, 0, H + 10), FVector(2 * HX + 40, 2 * HY + 40, 20), Ceil, 0.f, 0.9f, 0.f, false);
}

ATycoonProp* ATycoonGameMode::AddNet(FRoom& R, FVector Loc, FVector Facing, int32 Ports, bool bFiber)
{
	const bool bBox = Ports == 12, bBig = Ports > 8 && !bBox;
	ATycoonProp* P = ATycoonProp::Spawn(GetWorld(), EPropType::Net, Loc,
		bFiber ? FVector(9, 9, 9) : bBox ? FVector(5, 33, 9) : bBig ? FVector(9, 26, 9) : FVector(5, Ports <= 4 ? Ports * 3.8f + 2.f : 18.f, 9), bFiber ? FVector(0, 0, 3) : FVector(bBig ? 7.f : 4.f, 0, 0));
	P->Sockets = Ports; P->Facing = Facing.GetSafeNormal();
	P->PortKind = (uint8)(bFiber ? EPort::Fiber : EPort::Ethernet);
	P->RoomIndex = (int32)(&R - &Rooms[0]);
	P->OutletId = R.Net.Num() + 1;
	P->SetActorRotation(FRotationMatrix::MakeFromX(P->Facing).Rotator());
	if (bFiber)
	{
		// a drop from the overhead runner: yellow conduit and a small termination box with a green port
		const FLinearColor Yellow(0.88f, 0.9f, 0.86f); // white, like the rest of the hall
		P->Vis.Box(FVector(0, 0, 6.f), FVector(14, 11, 16), Yellow, 0.f, 0.5f);
		P->Vis.Box(FVector(0, 0, 41.f), FVector(4.5f, 4.5f, 56), Yellow, 0.f, 0.5f);
		P->Vis.Box(FVector(0, 0, -2.6f), FVector(3.6f, 2.4f, 1.6f), FLinearColor(0.03f, 0.55f, 0.2f), 0.f, 0.4f);
	}
	else if (Ports <= 4)
	{
		// a few sockets in a wall plate, one hole for each cable it takes
		P->Vis.Box(FVector(0.8f, 0, 0), FVector(1.6f, Ports * 7.6f, 11.5f), FLinearColor(0.9f, 0.9f, 0.88f), 0.f, 0.4f);
		for (int32 i = 0; i < Ports; i++)
		{
			const float Y = (i - (Ports - 1) * 0.5f) * 7.6f;
			P->Vis.Box(FVector(1.8f, Y, -0.6f), FVector(0.8f, 4.2f, 3.8f), FLinearColor(0.95f, 0.62f, 0.05f), 0.f, 0.4f);
			P->Vis.Box(FVector(2.3f, Y, -0.6f), FVector(0.5f, 2.8f, 2.4f), FLinearColor(0.015f, 0.015f, 0.02f), 0.f, 0.6f);
			P->Vis.Box(FVector(1.9f, Y, 3.6f), FVector(0.5f, 2.2f, 0.7f), FLinearColor(0.1f, 1.f, 0.25f), 0.f, 0.3f, 5.f);
		}
	}
	else Prop(P->Vis, bBox ? TEXT("NetBox") : bBig ? TEXT("NetSwitch") : TEXT("Router"), FVector::ZeroVector);
	R.Net.Add(P);
	return P;
}

ATycoonProp* ATycoonGameMode::AddOutlet(FRoom& R, FVector Loc, FVector Facing, float Cap, int32 Sockets, bool bPedestal)
{
	ATycoonProp* P = ATycoonProp::Spawn(GetWorld(), EPropType::Outlet, Loc,
		bPedestal ? FVector(15, 15, 45) : FVector(8, Sockets * 3.8f + 2.f, 9), bPedestal ? FVector(0, 0, 45) : FVector(4, 0, 0));
	P->Cap = Cap; P->Sockets = Sockets; P->bPedestal = bPedestal; P->Facing = Facing.GetSafeNormal();
	P->RoomIndex = (int32)(&R - &Rooms[0]);
	P->OutletId = R.Outlets.Num() + 1;
	R.Outlets.Add(P);
	RefreshOutlet(P);
	return P;
}

void ATycoonGameMode::RefreshOutlet(ATycoonProp* P)
{
	P->Vis.Clear();
	P->SetActorRotation(FRotationMatrix::MakeFromX(P->Facing).Rotator());
	const FLinearColor Led = P->bTripped ? FLinearColor(1.f, 0.1f, 0.05f) : FLinearColor(0.1f, 1.f, 0.25f);
	if (!P->bPedestal)
	{
		for (int32 i = 0; i < P->Sockets; i++)
			Prop(P->Vis, TEXT("Outlet"), FVector(0, (i - (P->Sockets - 1) * 0.5f) * 7.6f, 0));
		P->Vis.Box(FVector(2.0f, 0, 5.4f), FVector(0.5f, P->Sockets * 5.f, 0.7f), Led, 0.f, 0.3f, 6.f);
	}
	else if (P->bRackFeed)
	{
		// a marked rack space on the floor, with a power tap hanging from the busway behind it
		const FLinearColor Line(0.78f, 0.82f, 0.77f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			P->Vis.Box(FVector(0, s * 33.f, 0.6f), FVector(90.f, 2.5f, 1.2f), Line, 0.1f, 0.5f);
			P->Vis.Box(FVector(s * 43.75f, 0, 0.6f), FVector(2.5f, 63.5f, 1.2f), Line, 0.1f, 0.5f);
		}
		P->Vis.Box(FVector(52.f, 0, 0.6f), FVector(5.f, 40.f, 1.2f), Led, 0.f, 0.3f, 5.f);
		TMap<FName, FLinearColor> Plain;
		Plain.Add(TEXT("orange"), FLinearColor(0.86f, 0.89f, 0.84f));
		Prop(P->Vis, TEXT("Busway"), FVector(-58.f, 0, 252.f), 90.f, Plain);
	}
	else
	{
		Prop(P->Vis, TEXT("Pedestal"), FVector::ZeroVector);
		P->Vis.Box(FVector(12.9f, 0, 76.f), FVector(0.6f, 16.f, 2.f), Led, 0.f, 0.3f, 5.f);
	}
}

void ATycoonGameMode::MakeFurniture(FRoom& R, FPrimBatch& B, FVector Bench, FVector Laptop, FVector Deliv, FVector Breaker, FLinearColor Wood, bool bBenchAlongY)
{
	auto Turn = [bBenchAlongY](float X, float Y, float Z) { return bBenchAlongY ? FVector(Y, X, Z) : FVector(X, Y, Z); };
	TMap<FName, FLinearColor> Tops;
	Tops.Add(TEXT("wood"), Wood);
	Tops.Add(TEXT("woodL"), Wood * 1.25f);
	// Workbench
	if (&R != &Rooms[2])
	{
	Prop(B, TEXT("Bench"), Bench, bBenchAlongY ? 90.f : 0.f, Tops);
	B.Solid(Bench + FVector(0, 0, -2.f), Turn(220, 70, 5));
	for (int32 sx = -1; sx <= 1; sx += 2)
		for (int32 sy = -1; sy <= 1; sy += 2)
			B.Solid(Bench + Turn(sx * 104.f, sy * 30.f, -46.f), FVector(7, 7, 88));
	B.Solid(Bench + FVector(0, 0, -62.f), Turn(204, 60, 3));
	TyLayout::AddLevel(R, ELevel::Bench, Bench + Turn(-105, 0, 0.6f), Turn(1, 0, 0), bBenchAlongY ? FVector(1, 0, 0) : FVector(0, Bench.Y > R.Origin.Y ? -1 : 1, 0), 210.f, 66.f, 110.f);
	}
	// Laptop desk
	Prop(B, &R == &Rooms[2] ? TEXT("DeskDC") : TEXT("Desk"), Laptop, 0.f, Tops);
	B.Solid(Laptop + FVector(0, 0, -2.f), FVector(140, 60, 4));
	for (int32 sx = -1; sx <= 1; sx += 2)
		for (int32 sy = -1; sy <= 1; sy += 2)
			B.Solid(Laptop + FVector(sx * 65.f, sy * 25.f, -39.f), FVector(5, 5, 70));
	B.AddMesh(TEXT("/Game/Parts/SM_LAPTOP.SM_LAPTOP"), FTransform(Laptop + FVector(0, 2.f, 0)), TMap<FName, FLinearColor>());
	R.Laptop = ATycoonProp::Spawn(GetWorld(), EPropType::Laptop, Laptop + FVector(0, 0, 0.f), FVector(26, 20, 14), FVector(0, 0, 12));
	// Breaker panel
	Prop(B, TEXT("Breaker"), Breaker);
	B.Solid(Breaker, FVector(46, 12, 72));
	R.Breaker = ATycoonProp::Spawn(GetWorld(), EPropType::Breaker, Breaker + FVector(0, -8.f, 0), FVector(25, 12, 38), FVector::ZeroVector);
}

void ATycoonGameMode::BuildRoom(int32 S)
{
	if (Rooms[S].bBuilt) return;
	Rooms[S].bBuilt = true;
	if (S == 0) BuildGarage(); else if (S == 1) BuildWarehouse(); else BuildDatacenter();
}

void ATycoonGameMode::BuildGarage()
{
	FRoom& R = Rooms[0];
	R.Name = TEXT("Garage");
	R.Origin = FVector::ZeroVector; R.HX = 350; R.HY = 300; R.H = 280; R.Exposure = 11.5f;
	const FVector O = R.Origin; const float HX = R.HX, HY = R.HY, H = R.H;
	ARoomActor* A = GetWorld()->SpawnActor<ARoomActor>();
	FPrimBatch& B = A->Vis; B.Init(A, A->Pivot, false);
	Shell(B, O, HX, HY, H, FLinearColor(0.13f, 0.13f, 0.14f), 0.85f, FLinearColor(0.58f, 0.56f, 0.5f), FLinearColor(0.7f, 0.7f, 0.7f), true);
	// roller door
	Prop(B, TEXT("RollerSmall"), O + FVector(-HX, 0, 0), -90.f);
	Prop(B, TEXT("RollerSmall"), O + FVector(-HX - 20, 0, 0), 90.f); // the same door from the outside
	// fluorescent tubes and lights
	for (int32 x : {-170, 20, 210})
	{
		B.Box(O + FVector(x, 0, H - 3), FVector(14, 170, 4), FLinearColor(1.f, 0.96f, 0.88f), 0.f, 0.3f, 7.f);
		AddRect(O + FVector(x, 0, H - 8), 170, 14, 1100.f, FLinearColor(1.f, 0.94f, 0.85f), 900.f);
	}
	AddPoint(O + FVector(0, 0, 220), 90.f, FLinearColor(1.f, 0.9f, 0.8f), 900.f);
	// furniture
	MakeFurniture(R, B, O + FVector(-182, HY - 45, 88), O + FVector(-100, -HY + 40, 74), O + FVector(HX - 45, 0, 74), O + FVector(HX - 60, HY - 6, 150), FLinearColor(0.38f, 0.22f, 0.1f));
	// the chrome wire rack for machines along the -Y wall, a hand's width off it so the cables can hang behind
	const FVector Rack = O + FVector(190, -HY + 36, 0);
	const float Decks[] = {10.f, 66.f, 122.f, 178.f};
	Prop(B, TEXT("ShelfWire"), Rack);
	for (int32 sx = -1; sx <= 1; sx += 2) for (int32 sy = -1; sy <= 1; sy += 2)
		B.Solid(Rack + FVector(sx * 53.5f, sy * 20.5f, 95), FVector(4, 4, 190));
	for (float Z : Decks)
	{
		B.Solid(Rack + FVector(0, 2, Z - 2.f), FVector(110, 40, 4));
		B.Solids.Last()->ComponentTags.Add(FName("Wire")); // you can see and reach through it
	}
	R.DeliveryName = TEXT("garage door");
	R.Reach = 330.f;
	// Two outlets on each level of the rack, one for each of its two machines. One at the bench for testing, one by the
	// window for the fan or AC, and one low on the wall beside the rack for an extension cord.
	// TySave::OldGarageOutlet knows the order these are in.
	auto RackOutlet = [&](int32 Level, int32 Side) { AddOutlet(R, FVector(Rack.X + Side * 8.5f, O.Y - HY + 1, Decks[Level] + 30.f), FVector(0, 1, 0), 1000.f, 1, false); };
	AddOutlet(R, O + FVector(-266, HY - 1, 112), FVector(0, -1, 0), 1000.f, 1, false);
	AddOutlet(R, O + FVector(30, -HY + 1, 40), FVector(0, 1, 0), 1000.f, 1, false);
	RackOutlet(0, -1);
	AddOutlet(R, O + FVector(HX - 1, 40, 40), FVector(-1, 0, 0), 1000.f, 1, false);
	RackOutlet(0, 1);
	for (int32 Level = 1; Level <= 2; Level++) { RackOutlet(Level, -1); RackOutlet(Level, 1); }
	AddNet(R, FVector(Rack.X, O.Y - HY + 1, 204), FVector(0, 1, 0), 12);
	AddNet(R, O + FVector(-250, HY - 1, 112), FVector(0, -1, 0), 1);
	for (int32 Level = 0; Level < 3; Level++)
	{
		TyLayout::AddLevel(R, ELevel::Machine, Rack + FVector(-52, 1.5f, Decks[Level] + 0.3f), FVector(1, 0, 0), FVector(0, 1, 0), 104.f, 44.f, 51.f);
		R.Levels.Last().Slots = 2;
	}
	TyLayout::Storage(R, B, A, O + FVector(83, HY - 28, 0), FVector(0, -1, 0));
	TyLayout::CoolingSpot(R, B, O + FVector(285, 110, 0), FVector(-1, 0, 0));
	// delivery zone just inside the roller door
	B.Box(O + FVector(-HX + 100, 0, 0.3f), FVector(200, 270, 0.6f), FLinearColor(0.75f, 0.58f, 0.04f), 0.f, 0.7f);
	B.Box(O + FVector(-HX + 100, 0, 0.35f), FVector(188, 258, 0.6f), FLinearColor(0.13f, 0.13f, 0.14f), 0.f, 0.85f);
	for (int32 col = 0; col < 3; col++) for (int32 row = -2; row <= 2; row++) R.Delivery.Add(O + FVector(-HX + 50 + col * 60, row * 55, 0.5f));
	R.Start = O + FVector(-HX + 250, 0, 92);
	// clutter
	Prop(B, TEXT("FloorMat"), O + FVector(-20, 20, 0));
	{
		auto At = [&O](float X, float Y, float Z) { return O + FVector(X, Y, Z); };
		const FLinearColor Trim(0.78f, 0.77f, 0.73f);
		// ceiling joists, baseboards, slab joints
		for (int32 x : {-300, -75, 115, 305}) Prop(B, TEXT("Joist"), At(x, 0, H - 9));
		for (int32 sy = -1; sy <= 1; sy += 2) B.Box(At(0, sy * (HY - 1), 5), FVector(2 * HX, 2, 10), Trim);
		B.Box(At(HX - 1, 0, 5), FVector(2, 2 * HY, 10), Trim);
		for (int32 x : {-115, 115}) B.Box(At(x, 0, 0.15f), FVector(1.2f, 2 * HY, 0.3f), FLinearColor(0.05f, 0.05f, 0.055f), 0.f, 0.95f);
		B.Box(At(0, 0, 0.15f), FVector(2 * HX, 1.2f, 0.3f), FLinearColor(0.05f, 0.05f, 0.055f), 0.f, 0.95f);
		// window with daylight
		AddRect(At(HX - 25, 135, 180), 140, 90, 260.f, FLinearColor(0.85f, 0.92f, 1.f), 600.f);
		Prop(B, TEXT("Door"), At(HX, -215, 0), 90.f);
		GetWorld()->SpawnActor<AThermometerActor>(AThermometerActor::StaticClass(), FTransform(FRotator(0, 180, 0), At(HX - 0.5f, -40, 168)));
		Prop(B, TEXT("WaterHeater"), At(315, 262, 0));
		B.Solid(At(315, 262, 80), FVector(56, 56, 160));
		// rug, lamp and mug at the laptop desk
		Prop(B, TEXT("Rug"), At(-100, -236, 0));
		Prop(B, TEXT("Lamp"), At(-160, -277, 74));
		AddPoint(At(-145, -258, 110), 14.f, FLinearColor(1.f, 0.78f, 0.5f), 220.f);
		Prop(B, TEXT("Mug"), At(-55, -250, 74), -35.f);
		// painting over the desk, and a clock
		Prop(B, TEXT("Painting"), At(-100, -HY + 0.2f, 176));
		Prop(B, TEXT("Clock"), At(215, HY - 0.2f, 225), 180.f);
	}
	R.bBuilt = true;
}

void ATycoonGameMode::BuildWarehouse()
{
	FRoom& R = Rooms[1];
	R.Name = TEXT("Small Warehouse");
	R.Origin = FVector(6000, 0, 0); R.HX = 1000; R.HY = 700; R.H = 600; R.Exposure = 11.f;
	const FVector O = R.Origin; const float HX = R.HX, HY = R.HY, H = R.H;
	ARoomActor* A = GetWorld()->SpawnActor<ARoomActor>();
	FPrimBatch& B = A->Vis; B.Init(A, A->Pivot, false);
	Shell(B, O, HX, HY, H, FLinearColor(0.17f, 0.17f, 0.18f), 0.55f, FLinearColor(0.5f, 0.52f, 0.55f), FLinearColor(0.35f, 0.36f, 0.38f));
	for (int32 i = -2; i <= 2; i++)
	{
		B.Box(O + FVector(i * 400, 0, H - 28), FVector(16, 2 * HY, 30), FLinearColor(0.2f, 0.2f, 0.22f), 0.8f, 0.5f);
		B.Box(O + FVector(i * 400, -HY + 25, H * 0.5f), FVector(32, 32, H), FLinearColor(0.35f, 0.36f, 0.38f), 0.5f, 0.6f, 0.f, true);
		B.Box(O + FVector(i * 400, HY - 25, H * 0.5f), FVector(32, 32, H), FLinearColor(0.35f, 0.36f, 0.38f), 0.5f, 0.6f, 0.f, true);
	}
	for (int32 ix = 0; ix < 6; ix++)
		for (int32 iy = 0; iy < 3; iy++)
			B.Add(EShape::Cylinder, O + FVector(-800 + ix * 320, -380 + iy * 380, H - 105), FVector(60, 60, 16), FRotator::ZeroRotator, FLinearColor(1.f, 0.96f, 0.88f), 0.f, 0.3f, 6.f);
	for (int32 ix = 0; ix < 4; ix++)
		for (int32 iy = 0; iy < 2; iy++)
			AddRect(O + FVector(-650 + ix * 450, -330 + iy * 560, H - 115), 260, 260, 2600.f, FLinearColor(1.f, 0.95f, 0.88f), 1800.f);
	MakeFurniture(R, B, O + FVector(-HX + 260, HY - 75, 88), O + FVector(-HX + 330, -HY + 40, 74), O + FVector(-HX + 45, 0, 74), O + FVector(-HX + 60, HY - 6, 150), FLinearColor(0.38f, 0.22f, 0.1f));
	{
		// a second workbench
		const FVector Bench = O + FVector(-HX + 500, HY - 75, 88);
		TMap<FName, FLinearColor> Tops;
		Tops.Add(TEXT("wood"), FLinearColor(0.38f, 0.22f, 0.1f));
		Prop(B, TEXT("Bench"), Bench, 0.f, Tops);
		B.Solid(Bench + FVector(0, 0, -2.f), FVector(220, 70, 5));
		for (int32 sx = -1; sx <= 1; sx += 2)
			for (int32 sy = -1; sy <= 1; sy += 2)
				B.Solid(Bench + FVector(sx * 104.f, sy * 30.f, -46.f), FVector(7, 7, 88));
		TyLayout::AddLevel(R, ELevel::Bench, Bench + FVector(-105, 0, 0.6f), FVector(1, 0, 0), FVector(0, -1, 0), 210.f, 66.f, 110.f);
	}
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, -500, 0), FVector(1, 0, 0));
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, 460, 0), FVector(1, 0, 0));
	// machine shelf rows
	for (int32 row = 0; row < 3; row++)
	{
		const float Y = -460.f + row * 230.f;
		Prop(B, TEXT("ShelfRow"), O + FVector(158, Y, 0));
		for (int32 k = 0; k <= 3; k++) for (int32 sy = -1; sy <= 1; sy += 2)
			B.Solid(O + FVector(158 + FMath::Clamp(-415.f + k * 276.667f, -412.5f, 412.5f), Y + sy * 23.5f, 107), FVector(5, 5, 214));
		B.Solid(O + FVector(158, Y, 103), FVector(830, 52, 4));
		B.Solid(O + FVector(158, Y, 201), FVector(830, 52, 4));
		for (float Z : {0.5f, 105.2f})
			for (int32 bay = 0; bay < 3; bay++)
				TyLayout::AddLevel(R, ELevel::Machine, O + FVector(158 - 415 + bay * 276.667f + 7.f, Y, Z), FVector(1, 0, 0), FVector(0, 1, 0), 262.f, 50.f, 92.f);
		// a back panel for the outlets to hang on
		B.Box(O + FVector(158, Y - 29.5f, 82), FVector(830, 2, 30), FLinearColor(0.2f, 0.21f, 0.23f), 0.5f, 0.6f);
	}
	// a cooling bay at the end of each row: a framed floor plate, and a panel behind it with its own outlet
	for (int32 row = 0; row < 3; row++)
	{
		const FVector Bay = O + FVector(632.f, -460.f + row * 230.f, 0);
		const FLinearColor Plate(0.3f, 0.32f, 0.35f), Frame(0.03f, 0.3f, 0.75f), Panel(0.2f, 0.21f, 0.23f);
		TyLayout::AddLevel(R, ELevel::Cooling, Bay + FVector(-56.f, 0, 1.2f), FVector(1, 0, 0), FVector(0, 1, 0), 112.f, 86.f, 190.f);
		B.Box(Bay + FVector(0, 0, 0.6f), FVector(112, 84, 1.2f), Plate, 0.7f, 0.5f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			B.Box(Bay + FVector(s * 55.f, 0, 0.8f), FVector(3, 87, 1.6f), Frame, 0.1f, 0.5f);
			B.Box(Bay + FVector(0, s * 42.f, 0.8f), FVector(112, 3, 1.6f), Frame, 0.1f, 0.5f);
			B.Box(Bay + FVector(s * 54.f, -47.f, 112.f), FVector(4, 5, 224), Panel, 0.6f, 0.5f, 0.f, true);
		}
		B.Box(Bay + FVector(0, -47.f, 130.f), FVector(106, 2, 34), Panel, 0.5f, 0.6f);
		B.Box(Bay + FVector(0, -46.f, 212.f), FVector(112, 3, 24), Frame, 0.1f, 0.5f);
		UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(A);
		Sign->SetupAttachment(A->GetRootComponent());
		Sign->SetMobility(EComponentMobility::Movable);
		Sign->SetText(FText::FromString(FString::Printf(TEXT("COOLING %d"), row + 1)));
		Sign->SetHorizontalAlignment(EHTA_Center);
		Sign->SetVerticalAlignment(EVRTA_TextCenter);
		Sign->SetWorldSize(17.f);
		Sign->SetTextRenderColor(FColor::White);
		Sign->RegisterComponent();
		Sign->SetWorldLocationAndRotation(Bay + FVector(0, -44.f, 212.f), FRotator(0, 90, 0));
	}
	R.DeliveryName = TEXT("loading dock");
	R.Reach = 330.f;
	// power and network are on the backs of the shelf rows; the benches have their own for testing; one post by the fans
	for (int32 xi : {-120, 158, 435}) for (int32 row = 0; row < 3; row++) AddOutlet(R, O + FVector(xi, -488.f + row * 230.f, 82), FVector(0, 1, 0), 6000.f, 4, false);
	AddOutlet(R, O + FVector(-HX + 380, HY - 1, 112), FVector(0, -1, 0), 6000.f, 2, false);
	AddOutlet(R, O + FVector(700, 250, 0), FVector(-1, 0, 0), 6000.f, 4, true);
	for (int32 row = 0; row < 3; row++)
	{
		B.Box(O + FVector(158, -460.f + row * 230.f - 29.5f, 165), FVector(830, 2, 30), FLinearColor(0.2f, 0.21f, 0.23f), 0.5f, 0.6f);
		for (int32 xi : {-160, 150, 470}) AddOutlet(R, O + FVector(xi, -488.f + row * 230.f, 165), FVector(0, 1, 0), 6000.f, 4, false);
	}
	for (int32 row = 0; row < 3; row++)
		for (int32 xi : {20, 300})
			if (row < 2 || xi == 20) AddNet(R, O + FVector(xi, -488.f + row * 230.f, 180), FVector(0, 1, 0), 16);
	AddNet(R, O + FVector(-HX + 430, HY - 1, 118), FVector(0, -1, 0), 2);
	// last in the list, so cables in older saves still find theirs
	for (int32 row = 0; row < 3; row++) AddOutlet(R, O + FVector(632.f, -505.5f + row * 230.f, 130), FVector(0, 1, 0), 6000.f, 2, false);
	// receiving dock: big roller door and hatched floor
	Prop(B, TEXT("RollerLarge"), O + FVector(-HX, 0, 0), -90.f);
	B.Box(O + FVector(-HX + 170, 0, 0.3f), FVector(340, 560, 0.6f), FLinearColor(0.85f, 0.65f, 0.04f), 0.f, 0.7f);
	B.Box(O + FVector(-HX + 170, 0, 0.35f), FVector(326, 546, 0.6f), FLinearColor(0.2f, 0.21f, 0.23f), 0.f, 0.6f);
	for (int32 col = 0; col < 4; col++) for (int32 row = -4; row <= 4; row++) R.Delivery.Add(O + FVector(-HX + 60 + col * 70, row * 60, 0.5f));
	// decor racks and pallets
	for (int32 k = 0; k < 7; k++)
	{
		Prop(B, TEXT("PalletRack"), O + FVector(345 + k * 90, HY - 40, 0));
		B.Solid(O + FVector(345 + k * 90, HY - 40, 150), FVector(90, 60, 300));
	}
	{
		auto At = [&O](float X, float Y, float Z) { return O + FVector(X, Y, Z); };
		const FLinearColor Dado(0.09f, 0.14f, 0.22f), Yellow(0.9f, 0.6f, 0.02f), Duct(0.6f, 0.63f, 0.66f), Black(0.02f, 0.02f, 0.025f), Pale(0.72f, 0.72f, 0.68f);
		for (int32 sy = -1; sy <= 1; sy += 2)
		{
			B.Box(At(0, sy * (HY - 2), 65), FVector(2 * HX, 4, 130), Dado, 0.f, 0.75f);
			B.Box(At(0, sy * (HY - 3), 135), FVector(2 * HX, 4, 10), Yellow, 0.f, 0.6f);
			for (int32 i = -2; i <= 1; i++)
			{
				B.Box(At(i * 400 + 200, sy * (HY - 3), 470), FVector(310, 6, 120), FLinearColor(0.2f, 0.21f, 0.23f), 0.6f, 0.5f);
				for (int32 k = -1; k <= 1; k++) B.Box(At(i * 400 + 200 + k * 100, sy * (HY - 6.5f), 470), FVector(92, 2, 104), FLinearColor(0.55f, 0.75f, 1.f), 0.f, 0.1f, 3.5f);
			}
		}
		B.Box(At(HX - 2, 0, 65), FVector(4, 2 * HY, 130), Dado, 0.f, 0.75f);
		// ducts
		for (int32 sy = -1; sy <= 1; sy += 2)
		{
			B.Add(EShape::Cylinder, At(0, sy * 560, H - 75), FVector(75, 75, 2 * HX), FRotator(90, 0, 0), Duct, 0.9f, 0.35f);
			for (int32 k = -4; k <= 4; k++) B.Add(EShape::Cylinder, At(k * 220, sy * 560, H - 75), FVector(83, 83, 8), FRotator(90, 0, 0), Duct * 0.7f, 0.9f, 0.45f);
		}
		// walkway lines around the racking
		B.Box(At(187.5f, 185, 0.3f), FVector(1045, 10, 0.6f), Yellow, 0.f, 0.7f);
		B.Box(At(-330, -215, 0.3f), FVector(10, 810, 0.6f), Yellow, 0.f, 0.7f);
		B.Box(At(705, -92, 0.3f), FVector(10, 564, 0.6f), Yellow, 0.f, 0.7f);
		// pallets of stock
		const FVector2D Pal[] = {FVector2D(810, 20), FVector2D(810, 185), FVector2D(910, 100), FVector2D(-120, 590)};
		for (int32 n = 0; n < 4; n++)
		{
			const float X = Pal[n].X, Y = Pal[n].Y;
			Prop(B, TEXT("Pallet"), At(X, Y, 0));
			B.Solid(At(X, Y, 53), FVector(120, 117, 106));
		}
		// forklift
		const float FX = 800, FY = 430;
		Prop(B, TEXT("Forklift"), At(FX, FY, 0));
		B.Solid(At(FX + 10, FY, 115), FVector(250, 140, 230));
		// site office
		B.Box(At(845, -545, 135), FVector(310, 310, 270), Pale, 0.1f, 0.6f, 0.f, true);
		B.Box(At(845, -545, 277), FVector(326, 326, 14), Dado, 0.3f, 0.6f);
		B.Box(At(805, -388, 175), FVector(160, 4, 95), FLinearColor(1.f, 0.85f, 0.55f), 0.f, 0.2f, 1.6f);
		for (int32 k = 0; k < 6; k++) B.Box(At(805, -385.5f, 135 + k * 16), FVector(160, 1.5f, 4), Pale);
		Prop(B, TEXT("OfficeDoor"), At(690, -590, 0), 90.f);
		// extinguishers and exit sign
		for (int32 k : {-400, 400})
		{
			Prop(B, TEXT("Extinguisher"), At(k, -HY + 14, 70), 180.f);
		}
		B.Box(At(-HX + 8, 0, 440), FVector(5, 90, 34), FLinearColor(0.02f, 0.9f, 0.2f), 0.f, 0.3f, 5.f);
		GetWorld()->SpawnActor<AThermometerActor>(AThermometerActor::StaticClass(), FTransform(FRotator::ZeroRotator, At(-HX + 0.5f, 430, 175)));
	}
	R.Start = O + FVector(-HX + 450, 0, 92);
}

void ATycoonGameMode::BuildDatacenter()
{
	FRoom& R = Rooms[2];
	R.Name = TEXT("Datacenter");
	R.Origin = FVector(20000, 0, 0); R.HX = 1250; R.HY = 1500; R.North = 500; R.H = 530; R.Exposure = 10.4f;
	const FVector O = R.Origin; const float HX = R.HX, HY = R.HY, H = R.H, Far = R.Far(), CY = R.North * 0.5f, LY = HY + R.Far(); // CY and LY: middle and length of the hall
	ARoomActor* A = GetWorld()->SpawnActor<ARoomActor>();
	FPrimBatch& B = A->Vis; B.Init(A, A->Pivot, false);
	// White, light metal and light strips, like the inside of a ship. No other colours.
	const FLinearColor White(0.93f, 0.94f, 0.95f), Metal(0.5f, 0.52f, 0.55f), Seam(0.72f, 0.74f, 0.77f), Frame(0.88f, 0.89f, 0.91f);
	const FLinearColor Tube(0.97f, 0.99f, 1.f);
	const FLinearColor Ground(0.66f, 0.68f, 0.71f);
	B.Box(O + FVector(0, CY, -10), FVector(2 * HX + 40, LY + 40, 20), Ground, 0.f, 0.3f, 0.f, true);
	for (int32 sx = -1; sx <= 1; sx += 2) B.Box(O + FVector(sx * (HX + 10), CY, H * 0.5f), FVector(20, LY + 40, H), White, 0.f, 0.9f, 0.f, true);
	B.Box(O + FVector(0, -HY - 10, H * 0.5f), FVector(2 * HX + 40, 20, H), White, 0.f, 0.9f, 0.f, true);
	B.Box(O + FVector(0, CY, H + 10), FVector(2 * HX + 40, LY + 40, 20), White, 0.f, 0.9f);
	{
		// the far wall, with a hole for each of the three loading docks
		const float DW = ADockDoor::Wide, DH = ADockDoor::High;
		float X = -HX - 20;
		for (int32 k = 0; k < 3; k++)
		{
			const float L = TyDC::DockX(k) - DW * 0.5f;
			B.Box(O + FVector((X + L) * 0.5f, Far + 10, H * 0.5f), FVector(L - X, 20, H), White, 0.f, 0.9f, 0.f, true);
			B.Box(O + FVector(TyDC::DockX(k), Far + 10, (H + DH) * 0.5f), FVector(DW, 20, H - DH), White, 0.f, 0.9f, 0.f, true);
			X = L + DW;
			Docks.Add(ADockDoor::Spawn(GetWorld(), O + FVector(TyDC::DockX(k), Far, 0), k));
			// where the boxes go, marked out on the floor
			const float Y0 = TyDC::KitY(0) + 52.f, Y1 = TyDC::KitY(TyDC::KitRows - 1) - 52.f, HalfW = TyDC::KitCols * TyDC::KitDX * 0.5f + 8.f;
			for (int32 s = -1; s <= 1; s += 2) B.Box(O + FVector(TyDC::DockX(k) + s * HalfW, Far + (Y0 + Y1) * 0.5f, 0.6f), FVector(6, Y0 - Y1, 1.f), Metal, 0.9f, 0.3f);
			B.Box(O + FVector(TyDC::DockX(k), Far + Y1, 0.6f), FVector(2 * HalfW + 6, 6, 1.f), Metal, 0.9f, 0.3f);
		}
		B.Box(O + FVector((X + HX + 20) * 0.5f, Far + 10, H * 0.5f), FVector(HX + 20 - X, 20, H), White, 0.f, 0.9f, 0.f, true);
	}
	// floor plates
	for (int32 ix = 1; ix < 10; ix++) B.Box(O + FVector(-HX + ix * 250, CY, 0.2f), FVector(1.5f, LY, 0.4f), Metal, 0.8f, 0.35f);
	for (int32 iy = 1; iy < 14; iy++) B.Box(O + FVector(0, -HY + iy * 250, 0.2f), FVector(2 * HX, 1.5f, 0.4f), Metal, 0.8f, 0.35f);
	// ceiling grid
	for (int32 ix = 0; ix <= 10; ix++) B.Box(O + FVector(-HX + ix * 250, CY, H - 1.5f), FVector(5, LY, 3), Seam);
	for (int32 iy = 0; iy <= 14; iy++) B.Box(O + FVector(0, -HY + iy * 250, H - 1.5f), FVector(2 * HX, 5, 3), Seam);
	for (int32 ix = 0; ix < 10; ix++)
		for (int32 iy = 0; iy < 14; iy++)
			B.Box(O + FVector(-HX + 125 + ix * 250, -HY + 125 + iy * 250, H - 2), FVector(180, 180, 4), Tube, 0.f, 0.3f, 4.5f);
	for (int32 ix = 0; ix < 3; ix++)
		for (int32 iy = 0; iy < 2; iy++)
			AddRect(O + FVector(-800 + ix * 800, -750 + iy * 1500, H - 8), 600, 700, 2300.f, Tube, 3000.f);
	for (int32 ix = -1; ix <= 1; ix += 2) AddRect(O + FVector(ix * 600, Far - 330, H - 8), 600, 400, 1500.f, Tube, 2200.f);
	MakeFurniture(R, B, O + FVector(-HX + 38, 215, 88), O + FVector(-HX + 330, -HY + 40, 74), O + FVector(-HX + 45, 0, 74), O + FVector(-HX + 60, Far - 6, 150), FLinearColor(0.88f, 0.9f, 0.86f), true);
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, 830, 0), FVector(1, 0, 0), true);
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, -350, 0), FVector(1, 0, 0), true);
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, 1120, 0), FVector(1, 0, 0), true);
	TyLayout::Storage(R, B, A, O + FVector(-HX + 30, -640, 0), FVector(1, 0, 0), true);
	B.Box(O + FVector(0, -HY + 2, 8), FVector(2 * HX, 4, 10), Tube, 0.f, 0.3f, 3.f);
	for (int32 sx = -1; sx <= 1; sx += 2) B.Box(O + FVector(sx * (HX - 2), CY, 8), FVector(4, LY, 10), Tube, 0.f, 0.3f, 3.f);
	const float X0 = TyDC::FirstX - TyDC::Pitch * 0.5f, X1 = X0 + TyDC::Spaces * TyDC::Pitch;
	const float Mid = (X0 + X1) * 0.5f, Len = X1 - X0;
	for (int32 p = 0; p < TyDC::Pods; p++)
	{
		const float Y = TyDC::PodY(p);
		// hot aisle: closed ceiling, a door at each end
		B.Box(O + FVector(Mid, Y, 0.5f), FVector(Len, 2 * TyDC::AisleHalf - 6, 0.8f), Seam, 0.6f, 0.35f);
		B.Box(O + FVector(Mid, Y, 242), FVector(Len + 20, 2 * TyDC::AisleHalf + 10, 10), Frame, 0.f, 0.8f);
		B.Box(O + FVector(Mid, Y, 236.5f), FVector(Len - 40, 8, 1.5f), Tube, 0.f, 0.3f, 4.f);
		// two ladder trays under the aisle's ceiling. They are empty until racks are cabled up, see SyncAisles
		for (int32 s = -1; s <= 1; s += 2)
		{
			const float Ty = Y + s * TyDC::TrayY;
			for (int32 e = -1; e <= 1; e += 2) B.Box(O + FVector(Mid, Ty + e * (TyDC::TrayW * 0.5f + 1.f), TyDC::TrayZ + 1.5f), FVector(Len - 10, 1.6f, 6.f), Metal, 0.9f, 0.3f);
			for (float X = X0 + 20; X < X1 - 10; X += 30.f) B.Box(O + FVector(X, Ty, TyDC::TrayZ - 1.f), FVector(2.4f, TyDC::TrayW, 1.2f), Metal, 0.9f, 0.3f);
			for (int32 k = 0; k < 7; k++) B.Box(O + FVector(X0 + 60 + k * (Len - 120) / 6, Ty, TyDC::TrayZ + 12.f), FVector(1.6f, 1.6f, 22.f), Metal, 0.9f, 0.3f);
			// and the sleeve they leave through
			B.Box(O + FVector(X0 + 14, Ty, 229), FVector(22, TyDC::TrayW + 6, 20), Frame, 0.f, 0.7f);
		}
		for (int32 s = -1; s <= 1; s += 2)
		{
			B.Box(O + FVector(Mid, Y + s * TyDC::AisleHalf, 220), FVector(Len + 20, 6, 36), Frame, 0.f, 0.8f);
			// vents along the cold side
			const float Front = TyDC::AisleHalf + 2 * TyDC::RackHalfDepth;
			for (int32 i = 0; i < TyDC::Spaces; i++)
				for (int32 q = -2; q <= 2; q++)
					B.Box(O + FVector(TyDC::FirstX + i * TyDC::Pitch, Y + s * (Front + 46 + q * 9), 0.55f), FVector(52, 2.6f, 0.5f), Metal, 0.8f, 0.35f);
			// cable tray over the fronts of the racks
			B.Box(O + FVector(Mid, Y + s * (Front - 20), 330), FVector(Len, 36, 5), Frame, 0.f, 0.7f);
			for (int32 k = 0; k < 5; k++) B.Box(O + FVector(X0 + k * Len / 4, Y + s * (Front - 20), 390), FVector(4, 4, 120), Frame, 0.f, 0.7f);
		}
		for (int32 e = -1; e <= 1; e += 2)
		{
			const FVector At = O + FVector(e < 0 ? X0 - 7 : X1 + 7, Y, 0);
			ASlidingDoor::Spawn(GetWorld(), At, e < 0 ? 90.f : -90.f);
		}
	}
	// cooling units along the far wall
	for (int32 k = 0; k < 8; k++)
	{
		const float Y = -1050.f + k * 300.f;
		Prop(B, TEXT("CRAH"), O + FVector(HX, Y, 0), 90.f);
		B.Solid(O + FVector(HX - 45, Y, 115), FVector(90, 240, 230));
		ATycoonProp* Unit = ATycoonProp::Spawn(GetWorld(), EPropType::Crah, O + FVector(HX - 50, Y, 115), FVector(52, 122, 118), FVector::ZeroVector);
		Unit->OutletId = k;
	}
	GetWorld()->SpawnActor<AThermometerActor>(AThermometerActor::StaticClass(), FTransform(FRotator(0, 0, 0), O + FVector(-HX + 0.5f, 370, 225)));
	R.DeliveryName = TEXT("loading docks");
	R.Reach = 360.f;
	// a few wall outlets by the entrance, only for machines brought along from the warehouse
	for (int32 yi : {-1340, -1420, 1310, 1390}) AddOutlet(R, O + FVector(-HX + 1, yi, 40), FVector(1, 0, 0), 3000.f, 6, false);
	// every rack space has its own heavy power tap
	for (int32 p = 0; p < TyDC::Pods; p++)
		for (int32 s = -1; s <= 1; s += 2)
			for (int32 i = 0; i < TyDC::Spaces; i++)
			{
				ATycoonProp* Feed = AddOutlet(R, O + FVector(TyDC::FirstX + i * TyDC::Pitch, TyDC::PodY(p) + s * (TyDC::AisleHalf + TyDC::RackHalfDepth), 0), FVector(0, s, 0), 30000.f, 1, true);
				Feed->bRackFeed = true;
				Feed->PortKind = (uint8)EPort::RackPower;
				AddNet(R, Feed->GetActorLocation() + Feed->Facing * -12.f + FVector(0, 0, 246), Feed->Facing, 1, true);
				Feed->Box->SetBoxExtent(FVector(13, 11, 17));
				Feed->Box->SetRelativeLocation(FVector(-58, 0, 269));
				RefreshOutlet(Feed);
			}
	for (int32 yi : {-875, 875}) AddNet(R, O + FVector(-HX + 1, yi, 270), FVector(1, 0, 0), 16);
	// a test hookup between the two workbenches
	AddOutlet(R, O + FVector(-HX + 1, 370, 118), FVector(1, 0, 0), 3000.f, 4, false);
	AddNet(R, O + FVector(-HX + 1, 370, 162), FVector(1, 0, 0), 4);
	{
		// overhead fiber: a yellow runner above every row of racks, a spine joining them, down to the meet-me cabinet
		const FLinearColor Duct = Frame, Bundle = Seam;
		const float Z = 318.f, SpineX = X0 - 70.f;
		auto Runner = [&](FVector A, FVector C)
		{
			const FVector M = (A + C) * 0.5f;
			const bool bX = FMath::Abs(C.X - A.X) > FMath::Abs(C.Y - A.Y);
			const float L = FVector::Dist(A, C);
			auto S = [bX](float Along, float Across, float Up) { return bX ? FVector(Along, Across, Up) : FVector(Across, Along, Up); };
			B.Box(M, S(L, 28, 2.5f), Duct, 0.f, 0.7f);
			for (int32 s = -1; s <= 1; s += 2) B.Box(M + S(0, s * 14.f, 7), S(L, 2.5f, 16), Duct, 0.f, 0.7f);
			for (int32 k = -1; k <= 1; k++) B.Box(M + S(0, k * 7.f, 3.5f), S(L - 4, 5, 4.5f), k ? Duct * 0.9f : Bundle, 0.f, 0.6f);
			for (float d = -L * 0.5f + 40.f; d < L * 0.5f; d += 260.f)
				B.Box(M + S(d, 0, (H - Z) * 0.5f), FVector(2, 2, H - Z), Seam, 0.7f, 0.4f);
		};
		for (int32 p = 0; p < TyDC::Pods; p++)
			for (int32 s = -1; s <= 1; s += 2)
			{
				const float Y = TyDC::PodY(p) + s * (TyDC::AisleHalf + TyDC::RackHalfDepth - 12.f);
				Runner(O + FVector(SpineX, Y, Z), O + FVector(X1, Y, Z));
			}
		Runner(O + FVector(SpineX, TyDC::PodY(0) - 120.f, Z + 24), O + FVector(SpineX, TyDC::PodY(TyDC::Pods - 1) + 120.f, Z + 24));
		const FVector Cab = O + FVector(SpineX, -HY + 45.f, 0);
		Runner(FVector(Cab.X, Cab.Y, O.Z + Z + 24), O + FVector(SpineX, TyDC::PodY(0) - 120.f, Z + 24));
		// where the internet comes into the building: a cabinet full of patch panels with every fiber in the hall plugged into it
		Prop(B, TEXT("FiberCab"), Cab, 0.f);
		B.Solid(Cab + FVector(0, 0, 108), FVector(92, 66, 216));
		B.Box(Cab + FVector(0, -8, 279), FVector(26, 18, 126), Duct, 0.f, 0.7f);
	}
	// ordinary orders are set down between the docks, server kits in the marked bays in front of them
	for (int32 row = 0; row < 4; row++)
		for (int32 k = 0; k < 3; k++) R.Delivery.Add(O + FVector(TyDC::DockX(k) + (k == 2 ? 290.f : 375.f), Far - 130.f - row * 140.f, 0.5f));
	R.Start = O + FVector(-HX + 330, 0, 92);
}
