// -DtLayoutTest: deliveries into storage, snapping onto shelves, the window fan and selling computers, with screenshots of each room.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonBoxes.h"
#include "TycoonHeat.h"
#include "Components/BoxComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void ATycoonGameMode::SetupLayoutTest()
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[LayoutTest] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Look = [this](FVector Eye, FVector To) { TestLook(Rooms[Stage].Origin + Eye, Rooms[Stage].Origin + To); };
	auto Shot = [this](const TCHAR* Name) { TestShot(Name); };
	auto Stand = [this, PC](FVector Feet, FVector To)
	{
		APawn* P = PC()->GetPawn();
		PC()->SetViewTarget(P); TestCamActor = nullptr;
		P->SetActorLocation(Feet);
		FVector Eye; FRotator R;
		P->GetActorEyesViewPoint(Eye, R);
		if (ATycoonCharacter* C = Cast<ATycoonCharacter>(P)) Eye = C->Camera->GetComponentLocation();
		PC()->SetControlRotation((To - Eye).Rotation());
	};
	auto Rig = MakeShared<TWeakObjectPtr<APCBuildActor>>();

	At(0.f, [this]()
	{
		Cash = 100000;
		Order({FName("case_mid"), FName("psu_750"), FName("nv_rtx3060"), FName("nv_rtx3060"), FName("sto_2"), FName("fan_window")}, 0);
		for (FPendingDelivery& D : Pending) D.Due = 0;
	});
	At(3.f, [this, Ok, PC]()
	{
		int32 Packages = 0;
		ACardboardActor* K = nullptr;
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) if (It->Kind == ECardboard::Package) { Packages++; K = *It; }
		Ok(Packages == 1, TEXT("an order arrives as one package"));
		if (K) TyLayout::Unpack(this, K);
	});
	At(2.5f, [this, Ok, Look]()
	{
		int32 Boxes = 0, Stored = 0, Storable = 0;
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) Boxes++;
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
		{
			if (!TyLayout::Storable(It->PartId)) continue;
			Storable++;
			for (const FLevel& L : Rooms[0].Levels)
			{
				const FVector P = It->GetActorLocation() - L.A;
				const float Along = FVector::DotProduct(P, L.Dir);
				if (L.Kind == ELevel::Store && Along > 0 && Along < L.Len && FMath::Abs(FVector::DotProduct(P, L.Out)) < 30.f && P.Z > -2 && P.Z < L.Clear) { Stored++; break; }
			}
		}
		Ok(Boxes == 0, TEXT("unpacking leaves no cardboard behind"));
		Ok(Storable > 0 && Stored == Storable, FString::Printf(TEXT("every part is on the storage shelves (%d of %d)"), Stored, Storable));
		Look(FVector(95, -10, 165), FVector(75, 290, 100));
	});
	At(4.f, [Shot]() { Shot(TEXT("L01_storage")); });

	// carry a finished PC to the shelf and press E
	At(1.f, [this, PC, Rig, Stand]()
	{
		APCBuildActor* M = BuildTestPC(false, true, FVector(0, 0, 1), FRotator::ZeroRotator);
		*Rig = M;
		PC()->HoldActor(M);
		Stand(FVector(164, -120, 92), FVector(164, -255, 122));
	});
	At(2.f, [this, Ok, PC, Shot]()
	{
		Ok(PC()->SpotCount > 3 && PC()->SpotMark && !PC()->SpotMark->IsHidden(), FString::Printf(TEXT("carrying a PC shows outlines of the free spots (%d)"), PC()->SpotCount));
		Shot(TEXT("L02a_outlines"));
	});
	At(2.f, [this, Ok, PC]()
	{
		Ok(PC()->bGhostOk && FMath::Abs(PC()->GhostLoc.Y + 262.5f) < 2.f && PC()->GhostLoc.Z > 100.f, FString::Printf(TEXT("aiming at the shelf snaps the preview onto it (%s)"), *PC()->GhostLoc.ToString()));
		PC()->SetDownHeld();
	});
	At(1.5f, [this, Ok, Rig, PC]()
	{
		Ok(!PC()->SpotMark || PC()->SpotMark->IsHidden(), TEXT("the outlines are gone once it is put down"));
		APCBuildActor* M = Rig->Get();
		Ok(M && FMath::Abs(M->GetActorLocation().Y + 262.5f) < 2.f && FMath::Abs(M->GetActorRotation().Yaw - 90.f) < 1.f, TEXT("the PC stands on the shelf, facing out"));
		int32 Placed = 1;
		for (int32 i = 0; i < 9; i++)
		{
			APCBuildActor* N = BuildTestPC(false, true, FVector(0, 0, 900 + i * 80), FRotator::ZeroRotator);
			FVector L; FRotator R;
			if (TyLayout::FreeMachineSpot(GetWorld(), Rooms[0], N, L, R)) { N->SetActorLocationAndRotation(L, R); Placed++; }
			else N->Destroy();
		}
		Ok(Placed == 6, FString::Printf(TEXT("six PCs fit on the wire rack (%d)"), Placed));
	});
	// and one onto the workbench
	At(1.f, [this, PC, Stand]()
	{
		PC()->HoldActor(BuildTestPC(false, false, FVector(0, 0, 1), FRotator::ZeroRotator));
		Stand(FVector(-180, 130, 92), FVector(-180, 250, 89));
	});
	At(2.f, [Ok, PC]()
	{
		Ok(PC()->bGhostOk && FMath::Abs(PC()->GhostLoc.Y - 255.f) < 3.f && PC()->GhostLoc.Z > 85.f, FString::Printf(TEXT("aiming at the workbench snaps the case onto it (%s)"), *PC()->GhostLoc.ToString()));
		PC()->SetDownHeld();
	});
	At(1.5f, [Look]() { Look(FVector(-20, 40, 190), FVector(190, -290, 90)); });
	At(4.f, [Shot]() { Shot(TEXT("L02_machine_shelves")); });
	At(1.f, [Look]() { Look(FVector(-60, -20, 185), FVector(-200, 290, 95)); });
	At(4.f, [Shot]() { Shot(TEXT("L03_workbench")); });

	// the window fan
	At(1.f, [this, PC, Stand]()
	{
		APartActor* Fan = nullptr;
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It) if (It->PartId == FName("fan_window")) Fan = *It;
		if (!Fan) Fan = APartActor::Spawn(GetWorld(), FName("fan_window"), FVector(0, 0, 100));
		PC()->HoldActor(Fan);
		Stand(FVector(210, 135, 92), FVector(352, 135, 150));
	});
	At(2.f, [this, PC]() { PC()->Interact(this); });
	At(1.f, [this, Ok, PC]()
	{
		ACoolerActor* Fan = TyHeat::WindowAC(GetWorld());
		Ok(Fan && Fan->IsWinFan() && !PC()->Held, TEXT("the window fan goes into the window"));
	});
	At(0.5f, [Look]() { Look(FVector(80, 60, 175), FVector(360, 140, 165)); });
	At(4.f, [Shot]() { Shot(TEXT("L04_window_fan")); });

	At(1.f, [Look]() { Look(FVector(120, 40, 215), FVector(-110, -270, 40)); });
	At(4.f, [Shot]() { Shot(TEXT("L04b_desk")); });

	// selling
	At(1.f, [this, Ok, Rig]()
	{
		APCBuildActor* M = Rig->Get();
		const double Was = Cash;
		const int32 Price = M ? MachinePrice(M) : 0;
		Ok(M && Price > 0 && SellMachine(M->GetUniqueID()) && Cash == Was + Price, FString::Printf(TEXT("a whole computer sells for $%d"), Price));
		APCBuildActor* Empty = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(0, 0, 1));
		const FPartDef* D = FCatalog::Find(FName("case_mid"));
		const double Then = Cash;
		Ok(D && SellMachine(Empty->GetUniqueID()) && Cash == Then + SellPrice(*D), TEXT("an empty case that was set down can be sold"));
	});

	// the other two buildings
	At(1.f, [this, Look]()
	{
		BuildRoom(1);
		Stage = 1;
		for (int32 i = 0; i < 40; i++)
		{
			APCBuildActor* N = BuildTestPC(false, true, Rooms[1].Origin + FVector(0, 0, 1500 + i * 80), FRotator::ZeroRotator);
			FVector L; FRotator R;
			if (TyLayout::FreeMachineSpot(GetWorld(), Rooms[1], N, L, R)) N->SetActorLocationAndRotation(L, R);
			else N->Destroy();
		}
		Look(FVector(-520, 420, 330), FVector(330, -330, 60));
	});
	At(7.f, [Shot]() { Shot(TEXT("L05_warehouse")); });
	At(1.f, [Look]() { Look(FVector(-330, 0, 250), FVector(-1000, 520, 90)); });
	At(4.f, [Shot]() { Shot(TEXT("L06_warehouse_bench")); });
	At(1.f, [this, Look]()
	{
		BuildRoom(2);
		Stage = 2;
		Look(FVector(-520, 60, 300), FVector(-1250, 250, 60));
	});
	At(8.f, [Shot]() { Shot(TEXT("L07_datacenter")); });
	At(3.f, []() { FPlatformMisc::RequestExit(false); });
}
