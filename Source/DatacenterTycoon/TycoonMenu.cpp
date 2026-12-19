// The live camera behind the main menu, and the scripts that render and check them.
// -DtMenuArt renders Data/UI/load0..2.png. -DtMenuShot -DtSave=<file> screenshots the menus and the loading screen.
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonLayout.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonUI.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

// ---------------------------------------------------------------- the camera behind the main menu

// Drifts through a few views of the building you are in, fading to black between them.
float ATycoonGameMode::MenuView(ACameraActor* Cam, double T) const
{
	struct FView { FVector Eye, At; };
	static const FView Views[3][3] = {
		{{{-40, -130, 175}, {120, 300, 120}}, {{10, 90, 165}, {-110, -300, 90}}, {{-40, -40, 165}, {350, -120, 110}}},
		{{{120, 320, 260}, {-1000, -120, 180}}, {{120, 200, 260}, {850, 600, 130}}, {{250, -640, 180}, {720, -560, 110}}},
		{{{-900, 0, 170}, {700, 0, 120}}, {{-1150, -1350, 400}, {500, 300, 60}}, {{-900, -120, 175}, {-500, -330, 120}}},
	};
	const double Shot = 12.0, Fade = 0.7;
	const int32 Room = FMath::Clamp(Stage, 0, 2);
	// the first view is of your own machines, wherever the most of them stand together
	FView Own;
	bool bOwn = false;
	{
		const FRoom& R = Rooms[Room];
		const TArray<APCBuildActor*> All = GetMachines();
		const APCBuildActor* Best = nullptr;
		int32 Most = 0;
		for (const APCBuildActor* M : All)
		{
			const FVector At = M->GetActorLocation() - R.Origin;
			if (M->Rack || !M->bOn || FMath::Abs(At.X) > R.HX || At.Y < -R.HY || At.Y > R.Far()) continue;
			int32 Near = 0;
			for (const APCBuildActor* O : All) Near += FVector::Dist(O->GetActorLocation(), M->GetActorLocation()) < 220.f ? 1 : 0;
			if (Near > Most) { Most = Near; Best = M; }
		}
		if (Best)
		{
			const FVector Target = Best->GetActorLocation() + FVector(0, 0, 20);
			FVector Eye = Target + Best->GetActorRightVector() * 150.f + Best->GetActorForwardVector() * 60.f + FVector(0, 0, 55);
			FHitResult Hit;
			FCollisionQueryParams Q;
			Q.AddIgnoredActor(Best);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Target, Eye, ECC_Visibility, Q)) Eye = Hit.Location + (Target - Eye).GetSafeNormal() * 25.f;
			bOwn = FVector::Dist(Eye, Target) > 110.f; // not if it faces a wall
			Own = {Eye - R.Origin, Target - R.Origin};
		}
	}
	const int32 Index = int32(T / Shot) % (bOwn ? 4 : 3);
	const FView& V = bOwn && Index == 0 ? Own : Views[Room][Index - (bOwn ? 1 : 0)];
	const float In = FMath::Fmod(T, Shot), A = In / Shot - 0.5f;
	const FVector Look = (V.At - V.Eye).GetSafeNormal2D();
	const FVector Eye = Rooms[Room].Origin + V.Eye + FVector(-Look.Y, Look.X, 0) * (A * 60.f) + Look * (A * 40.f);
	FRotator Rot = (Rooms[Room].Origin + V.At - Eye).Rotation();
	Rot.Yaw -= 11.f; // the menu is on the left, so what we look at sits to the right
	Cam->SetActorLocationAndRotation(Eye, Rot);
	FPostProcessSettings& P = Cam->GetCameraComponent()->PostProcessSettings;
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = Rooms[Room].Exposure;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;
	return 1.f - FMath::Clamp(FMath::Min(In, float(Shot) - In) / float(Fade), 0.f, 1.f);
}

// The game is paused under the menu, so this runs on the wall clock.
void ATycoonPlayerController::TickMenuView()
{
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (Menu != 1 || !GM)
	{
		if (!MenuCam.IsValid()) return;
		SetViewTarget(GetPawn());
		MenuCam->Destroy();
		MenuCam.Reset();
		return;
	}
	if (!MenuCam.IsValid())
	{
		MenuCam = GetWorld()->SpawnActor<ACameraActor>();
		MenuCam->GetCameraComponent()->bConstrainAspectRatio = false;
		MenuCam->GetCameraComponent()->PostProcessBlendWeight = 1.f;
	}
	MenuDip = GM->MenuView(MenuCam.Get(), FPlatformTime::Seconds() - MenuSince);
	if (GetViewTarget() != MenuCam.Get()) SetViewTarget(MenuCam.Get());
}

// ---------------------------------------------------------------- scripts

void ATycoonGameMode::SetupMenuArt()
{
	auto Add = [this](float T, TFunction<void()> F) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	auto Shoot = [this](int32 i)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / FString::Printf(TEXT("Data/UI/load%d.png"), i));
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1600x900 filename=\"%s\""), *Path));
	};

	// garage: two finished machines by the far wall
	Add(2.f, [this]()
	{
		const FVector O = Rooms[0].Origin;
		BuildTestPC(false, true, O + FVector(40, 150, 0.5f), FRotator(0, -200, 0));
		BuildTestPC(true, true, O + FVector(100, -40, 0.5f), FRotator(0, -150, 0));
		TestLook(O + FVector(-190, -60, 150), O + FVector(120, 70, 55));
	});
	Add(12.f, [Shoot]() { Shoot(0); });

	// warehouse: rigs on the shelves
	Add(14.f, [this]()
	{
		if (!Rooms[1].bBuilt) BuildRoom(1);
		Stage = 1;
		const FLevel* Front = nullptr; // the run of shelf nearest the middle of the floor, where we stand
		int32 N = 0;
		for (const FLevel& L : Rooms[1].Levels)
		{
			if (L.Kind != ELevel::Machine) continue;
			for (float D = 60.f; D < L.Len - 55.f; D += N % 3 == 2 ? 100.f : 125.f, N++)
				BuildTestPC(N % 3 != 2, true, L.A + L.Dir * D + FVector(0, 0, 0.5f), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-L.Out.X, L.Out.Y)), 0));
			if (!Front || FVector::Dist2D(L.A, Rooms[1].Origin) < FVector::Dist2D(Front->A, Rooms[1].Origin)) Front = &L;
		}
		if (!Front) return;
		const FVector Base(Front->A.X, Front->A.Y, Rooms[1].Origin.Z);
		TestLook(Base + Front->Out * 190.f - Front->Dir * 90.f + FVector(0, 0, 185), Base + Front->Dir * (Front->Len * 0.55f) + FVector(0, 0, 80));
	});
	Add(26.f, [Shoot]() { Shoot(1); });

	// datacenter: every rack space filled
	Add(28.f, [this]()
	{
		if (!Rooms[2].bBuilt) BuildRoom(2);
		Stage = 2;
		for (ATycoonProp* O : Rooms[2].Outlets)
		{
			if (!O->bRackFeed) continue;
			ARackActor* Rack = ARackActor::Spawn(GetWorld(), O->GetActorLocation(), O->GetActorRotation());
			ConnectRack(Rack);
			Rack->bSwitch = true;
			Rack->Rebuild();
			for (int32 i = 0; i < 8; i++)
			{
				APCBuildActor* N = APCBuildActor::Spawn(GetWorld(), FName("case_node"), Rack->GetActorLocation());
				for (const TCHAR* Id : {TEXT("mb_server"), TEXT("cpu_epyc"), TEXT("cool_sp5"), TEXT("ram_ddr5_64"), TEXT("sto_6"), TEXT("psu_srv"), TEXT("nv_h100")})
					N->State.Install(*FCatalog::Find(FName(Id)));
				N->bFinished = true;
				N->bOn = true;
				N->Rebuild();
				Rack->Mount(N, i);
			}
		}
		const FVector O = Rooms[2].Origin;
		TestLook(O + FVector(-900, 0, 170), O + FVector(700, 0, 120));
	});
	Add(48.f, [Shoot]() { Shoot(2); });
	Add(52.f, []() { FPlatformMisc::RequestExit(false); });
}

void ATycoonGameMode::SetupMenuShots()
{
	TySfx::TestVolume = 0.001f;
	SetTickableWhenPaused(true);
	TSharedRef<float> Clock = MakeShared<float>(8.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Page = [PC](const TCHAR* JS) { if (ATycoonHUD* H = Cast<ATycoonHUD>(PC()->GetHUD())) if (H->WebUI) H->WebUI->TestEval(3, JS); };
	auto Shot = [At](float Wait, const TCHAR* Name)
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(Name) + TEXT(".png"));
		At(Wait, [Path]() { FScreenshotRequest::RequestScreenshot(Path, true, false); });
	};

	At(0.f, [PC]() { PC()->MenuCommand(TEXT("main")); });
	Shot(4.f, TEXT("menu_main"));
	Shot(12.f, TEXT("menu_main_next_view"));
	At(1.f, [Page]() { Page(TEXT("view='settings';renderMenu(S);")); });
	Shot(1.f, TEXT("menu_settings"));
	At(1.f, [Page]() { Page(TEXT("view='new';renderMenu(S);")); });
	Shot(1.f, TEXT("menu_new"));
	At(1.f, [PC, Page]() { Page(TEXT("view='home';")); PC()->MenuCommand(TEXT("open")); });
	Shot(2.f, TEXT("menu_pause"));
	At(1.f, [PC]() { PC()->MenuCommand(TEXT("resume")); PC()->ShowCover(true); });
	Shot(1.6f, TEXT("menu_loading"));
	for (int32 i = 1; i < 5; i++) Shot(3.f, *FString::Printf(TEXT("menu_loading_%d"), i));
	Shot(5.f, TEXT("menu_after"));
	At(3.f, []() { FPlatformMisc::RequestExit(false); });
}

// -DtOpen -DtSave=<copy>: opens the game the way the player does, then goes into it. [Load] lines in the log say what was shown and for how long.
void ATycoonGameMode::SetupOpenTest()
{
	TySfx::TestVolume = 0.001f;
	SetTickableWhenPaused(true);
	auto Shot = [this](float T, const TCHAR* Name)
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(Name) + TEXT(".png"));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T, [Path]() { FScreenshotRequest::RequestScreenshot(Path, true, false); }));
	};
	auto Cmd = [this](float T, const TCHAR* C) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, [this, C]() { if (auto* P = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController())) P->MenuCommand(C); })); };
	Shot(1.f, TEXT("open_1"));
	Shot(14.f, TEXT("open_2"));
	Cmd(15.f, TEXT("resume"));
	Shot(16.5f, TEXT("open_3"));
	Shot(19.5f, TEXT("open_4"));
	Shot(22.5f, TEXT("open_5"));
	Shot(45.f, TEXT("open_6"));
	Cmd(46.f, TEXT("main"));
	Cmd(48.f, TEXT("resume"));
	Shot(49.5f, TEXT("open_7"));
	AutoSteps.Add(TPair<float, TFunction<void()>>(80.f, []() { FPlatformMisc::RequestExit(false); }));
}
