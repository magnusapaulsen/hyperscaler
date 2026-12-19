// -DtRound4: workbench spot, finish build + power button, memory order, hiring rules and the datacenter doors, with screenshots.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonCables.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void ATycoonGameMode::SetupRound4Test()
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[Round4] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Look = [this](FVector Eye, FVector To) { TestLook(Rooms[Stage].Origin + Eye, Rooms[Stage].Origin + To); };
	auto Shot = [this](const TCHAR* Name) { TestShot(Name); };
	auto Stand = [this, PC](FVector Feet, FVector To)
	{
		APawn* P = PC()->GetPawn();
		PC()->SetViewTarget(P); TestCamActor = nullptr;
		P->SetActorLocation(Feet);
		FVector Eye = Feet + FVector(0, 0, 70);
		if (ATycoonCharacter* C = Cast<ATycoonCharacter>(P)) Eye = C->Camera->GetComponentLocation();
		PC()->SetControlRotation((To - Eye).Rotation());
	};
	auto Press = [At](float Wait, FKey K)
	{
		auto Send = [](const FKey& Key, EInputEvent E)
		{
			UGameViewportClient* V = GEngine->GameViewport;
			V->InputKey(FInputKeyEventArgs(V->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, E, FPlatformTime::Cycles64()));
		};
		At(Wait, [Send, K]() { Send(K, IE_Pressed); });
		At(0.15f, [Send, K]() { Send(K, IE_Released); });
	};
	auto Rig = MakeShared<TWeakObjectPtr<APCBuildActor>>();

	At(0.f, [this, PC, Stand, Ok]()
	{
		Ok(APCBuildActor::RamSlot(4, 0) == 1 && APCBuildActor::RamSlot(4, 1) == 3 && APCBuildActor::RamSlot(4, 2) == 0 && APCBuildActor::RamSlot(4, 3) == 2, TEXT("memory goes in slot 2, 4, 1, 3"));
		Stage = 0;
		Cash = 1000000;
		HireTech(1);
		ToggleTrader();
		Ok(Techs == 0 && !bTrader && Cash == 1000000, TEXT("nobody can be hired in the garage"));
		PC()->HoldActor(APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(0, 0, 900)));
		Stand(FVector(-180, 130, 92), FVector(-180, 250, 89));
	});
	At(2.5f, [Ok, PC]()
	{
		Ok(PC()->SpotCount > 0 && PC()->bGhostOk && FMath::Abs(PC()->GhostLoc.X + 182.f) < 3.f, FString::Printf(TEXT("a case snaps to the middle of the workbench (%s)"), *PC()->GhostLoc.ToString()));
		Ok(FMath::Abs(FMath::FindDeltaAngleDegrees(PC()->GhostRot.Yaw, 180.f)) < 2.f, FString::Printf(TEXT("with its open side towards the player (yaw %.0f)"), PC()->GhostRot.Yaw));
		PC()->SetDownHeld();
	});
	At(2.f, [this, PC]()
	{
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
			if (!It->bFinished)
			{
				for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")}) It->TryInstall(FName(Id));
				PC()->EnterBuild(*It, nullptr);
			}
	});
	At(4.f, [Shot]() { Shot(TEXT("R01_bench_build")); });
	At(1.5f, [this, PC, Rig, Ok]()
	{
		APCBuildActor* B = PC()->Build.PC.Get();
		*Rig = B;
		PC()->BuildPower();
		Ok(B && B->bFinished && !B->bOn, TEXT("finishing a build leaves it switched off"));
		if (B) { B->SetActorLocationAndRotation(FVector(40, 40, 0.5f), FRotator(0, 180, 0)); B->WorkloadIdx = 0; }
	});
	At(1.f, [this, Rig]()
	{
		if (APCBuildActor* B = Rig->Get()) { TyCable::Auto(this, B, EPort::Power); SyncCables(); }
	});
	At(1.5f, [Ok, Rig, Stand]()
	{
		APCBuildActor* B = Rig->Get();
		Ok(B && B->Outlet && !B->IsLive() && !B->bRunning, TEXT("plugged in, it waits for its power button"));
		if (B) Stand(FVector(-50, 46, 92), B->PowerButton());
	});
	At(2.f, [Shot]() { Shot(TEXT("R02_power_button")); });
	Press(1.5f, EKeys::LeftMouseButton);
	At(1.5f, [this, Ok, Rig]()
	{
		APCBuildActor* B = Rig->Get();
		Ok(B && B->bOn && B->IsLive() && !B->bRunning && !B->Net, TEXT("clicking the button turns it on without internet, and it earns nothing"));
		if (B) { TyCable::Auto(this, B, EPort::Ethernet); SyncCables(); }
	});
	At(2.5f, [Ok, Rig]() { Ok(Rig->Get() && Rig->Get()->bRunning, TEXT("with internet it starts working")); });
	Press(0.5f, EKeys::F);
	At(1.5f, [Ok, Rig, Look]()
	{
		Ok(Rig->Get() && !Rig->Get()->bOn && !Rig->Get()->bRunning, TEXT("F switches it off again"));
		Look(FVector(150, -20, 205), FVector(200, -290, 135));
	});
	At(4.f, [Shot]() { Shot(TEXT("R03_shelf_outlets")); });

	At(0.5f, [this, Ok, Look]()
	{
		int32 Shelf = 0;
		for (ATycoonProp* O : Rooms[0].Outlets) if (O->GetActorLocation().Y < -290.f) Shelf += O->Sockets;
		Ok(Shelf == 8, FString::Printf(TEXT("the garage shelves have 8 plugs (%d)"), Shelf));
		Ok(Rooms[0].Outlets[0]->Sockets == 1 && Rooms[0].Net[1]->Sockets == 1, TEXT("the garage workbench has one outlet and one network socket"));
		Look(FVector(-210, 100, 160), FVector(-230, 300, 110));
	});
	At(3.f, [Shot]() { Shot(TEXT("R08_bench_sockets")); });

	// a full rig
	At(1.f, [this, Look]()
	{
		APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), FName("case_frame8"), FVector(0, 0, 0.5f), FRotator(0, 180, 0));
		for (const TCHAR* Id : {TEXT("mb_mining"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("psu_1600"), TEXT("psu_1600"), TEXT("psu_1600")}) M->TryInstall(FName(Id));
		static const TCHAR* Cards[] = {TEXT("nv_rtx3060"), TEXT("nv_rtx4090"), TEXT("amd_rx580"), TEXT("nv_rtx3070"), TEXT("amd_rx9070xt"), TEXT("nv_rtx5090"), TEXT("intel_b580"), TEXT("nv_rtx3090")};
		for (const TCHAR* Id : Cards) { M->State.Gpus.Add(FName(Id)); }
		M->Rebuild();
		Look(FVector(-20, -125, 105), FVector(0, 0, 18));
	});
	At(4.f, [Shot]() { Shot(TEXT("R04_rig")); });

	// the datacenter
	At(1.f, [this, Look]()
	{
		if (!Rooms[2].bBuilt) BuildRoom(2);
		Stage = 2;
		ApplyExposure();
		TeleportPlayers();
		Look(FVector(-560, 330, 290), FVector(-1250, 330, 85));
	});
	At(8.f, [Shot]() { Shot(TEXT("R05_dc_entrance")); });
	At(1.f, [Look]() { Look(FVector(-1150, -1350, 390), FVector(500, 500, 80)); });
	At(5.f, [Shot]() { Shot(TEXT("R06_dc_hall")); });
	auto Door = MakeShared<TWeakObjectPtr<ASlidingDoor>>();
	At(1.f, [this, Door, Ok]()
	{
		int32 N = 0;
		for (TActorIterator<ASlidingDoor> It(GetWorld()); It; ++It) { N++; if (!Door->IsValid()) *Door = *It; }
		Ok(N > 1 && Door->Get()->Open < 0.01f, FString::Printf(TEXT("%d aisle doors, closed while nobody is near"), N));
	});
	At(0.5f, [Door, Stand]()
	{
		ASlidingDoor* D = Door->Get();
		if (D) Stand(D->GetActorLocation() + D->GetActorRightVector() * 190.f + FVector(0, 0, 95), D->GetActorLocation() + FVector(0, 0, 130));
	});
	At(2.5f, [Door, Ok, Shot]()
	{
		ASlidingDoor* D = Door->Get();
		Ok(D && D->Open > 0.99f && D->Block->GetCollisionEnabled() == ECollisionEnabled::NoCollision, TEXT("a door opens when you walk up to it"));
		Shot(TEXT("R07_dc_door_open"));
	});
	At(2.f, [this, PC]() { PC()->GetPawn()->SetActorLocation(Rooms[2].Start); });
	At(2.5f, [Door, Ok]() { Ok(Door->IsValid() && Door->Get()->Open < 0.01f, TEXT("and closes behind you")); });
	At(2.f, []() { FPlatformMisc::RequestExit(false); });
}
