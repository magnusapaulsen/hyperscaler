// -DtRound8: the wire rack, extension cords, cables that start at the outlet and what CoinBay says about your miners, with real key presses.
// With -DtSave=<copy of a save> it only loads that and takes pictures, to check that older garages are converted properly.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "TycoonLayout.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TycoonUI.h"
#include "UnrealClient.h"

void ATycoonGameMode::SetupRound8Test(bool bSaved)
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[Round8] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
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
	// stand here and look there
	auto Aim = [this, PC](FVector Feet, FVector To)
	{
		APawn* P = PC()->GetPawn();
		PC()->SetViewTarget(P); TestCamActor = nullptr;
		Feet.Z = 92.f;
		P->SetActorLocation(Feet);
		FVector Eye = Feet + FVector(0, 0, 70);
		if (ATycoonCharacter* C = Cast<ATycoonCharacter>(P)) Eye = C->Camera->GetComponentLocation();
		PC()->SetControlRotation((To - Eye).Rotation());
	};
	auto Report = [this](const TCHAR* When)
	{
		for (APCBuildActor* M : GetMachines())
			UE_LOG(LogTemp, Display, TEXT("[Round8] %s %s at %s  outlet %d (%s)  net %d  running %d  %.0fW  coin %d"), When, *M->MachineName, *M->GetActorLocation().ToCompactString(),
				M->Outlet ? M->Outlet->OutletId : -1, M->Outlet && M->Outlet->bStrip ? TEXT("cord") : TEXT("wall"), M->Net ? M->Net->OutletId : -1, M->bRunning, M->Watts, CoinFor(M));
		for (const ATycoonProp* O : Rooms[0].Outlets) UE_LOG(LogTemp, Display, TEXT("[Round8] outlet %d: %.0f of %.0fW%s%s"), O->OutletId, O->Load, Capacity(), O->bStrip ? TEXT(" (cord)") : TEXT(""), O->bTripped ? TEXT(" NO POWER") : TEXT(""));
	};
	if (bSaved)
	{
		At(3.f, [this, Ok, Report]()
		{
			Report(TEXT("loaded"));
			int32 Bad = 0, Over = 0;
			for (APCBuildActor* M : GetMachines()) { Bad += M->bRunning || !M->bOn ? 0 : 1; Bad += M->Outlet && M->Net ? 0 : 1; }
			for (const ATycoonProp* O : Rooms[0].Outlets) Over += !O->bStrip && O->bTripped ? 1 : 0;
			Ok(Bad == 0, FString::Printf(TEXT("every PC in the save is cabled up, and runs if it was on (%d problems)"), Bad));
			Ok(Over == 0, TEXT("no outlet tripped"));
			TestLook(FVector(40, 20, 165), FVector(165, -290, 95));
		});
		At(4.f, [this]() { TestShot(TEXT("W10_save_rack")); });
		At(1.f, [this]() { TestLook(FVector(-40, -120, 175), FVector(150, -270, 70)); });
		At(4.f, [this]() { TestShot(TEXT("W11_save_floor")); });
		At(2.f, [this]() { SaveGame(); });
		At(2.f, []() { FPlatformMisc::RequestExit(false); });
		return;
	}

	auto Ms = MakeShared<TArray<APCBuildActor*>>();
	const FVector Rack(190, -264, 0);
	At(0.f, [this, Ok, Ms]()
	{
		Cash = 100000;
		bBooted = true;
		Ok(Rooms[0].Net[0]->Sockets == 12, TEXT("the network box has 12 slots"));
		for (int32 i = 0; i < 7; i++)
		{
			APCBuildActor* M = BuildTestPC(false, true, FVector(0, 0, 900 + i * 80), FRotator::ZeroRotator);
			FVector L; FRotator R;
			const bool bFits = TyLayout::FreeMachineSpot(GetWorld(), Rooms[0], M, L, R);
			if (i == 6) { Ok(!bFits, TEXT("six PCs fill the rack")); M->SetActorLocationAndRotation(FVector(60, -200, 0.8f), FRotator(0, 90, 0)); }
			else { if (!bFits) Ok(false, TEXT("a PC didn't fit on the rack")); M->SetActorLocationAndRotation(L, R); }
			EnsureName(M);
			M->bOn = true;
			M->WorkloadIdx = 2;
			Ms->Add(M);
		}
		TestLook(FVector(130, 10, 160), FVector(190, -290, 95));
	});
	At(4.f, [this]() { TestShot(TEXT("W01_rack")); });

	// every outlet on the rack and the network box can be reached standing up
	for (int32 k = 0; k < 7; k++)
	{
		auto Want = [this, k]() { static const int32 Idx[] = {2, 4, 5, 6, 7, 8}; return k < 6 ? Rooms[0].Outlets[Idx[k]] : Rooms[0].Net[0]; };
		At(0.4f, [Aim, Want]() { Aim(FVector(190, -110, 0), TyCable::PropPort(Want(), 0).GetLocation()); });
		At(0.5f, [Ok, PC, Want, k]() { Ok(PC()->Focus == Want(), FString::Printf(TEXT("%s can be aimed at from in front of the rack (saw %s)"), k < 6 ? *FString::Printf(TEXT("rack outlet %d"), k + 1) : TEXT("the network box"), *GetNameSafe(PC()->Focus))); });
	}

	// names only show over the PC you look at
	At(0.4f, [Aim, Ms]() { Aim(FVector(190, -60, 0), (*Ms)[2]->GetActorLocation() + FVector(0, 20, 25)); });
	At(1.f, [Ok, PC, Ms]() { const ATycoonHUD* H = Cast<ATycoonHUD>(PC()->GetHUD()); Ok(H && H->Named == (*Ms)[2], TEXT("the PC you look at has its name over it")); });
	At(0.2f, []() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/G15_name.png"), true, false); });
	At(1.f, [Aim]() { Aim(FVector(190, -60, 0), FVector(-100, -300, 176)); });
	At(0.6f, [Ok, PC]() { const ATycoonHUD* H = Cast<ATycoonHUD>(PC()->GetHUD()); Ok(H && !H->Named.IsValid(), TEXT("look away and the name is gone")); });

	// a cable that starts at the outlet
	At(0.5f, [this, PC, Aim]()
	{
		PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("cable_power_3"), FVector(190, -120, 100)));
		Aim(FVector(190, -110, 0), TyCable::PropPort(Rooms[0].Outlets[5], 0).GetLocation());
	});
	Press(0.8f, EKeys::E);
	At(1.5f, [this, Ok, PC, Aim, Ms]()
	{
		Ok(PC()->Route.IsValid() && PC()->Route->Start == Rooms[0].Outlets[5] && !PC()->Held, TEXT("E on an outlet plugs the cable in there, and it stays in"));
		Aim(FVector(190, -110, 0), (*Ms)[2]->GetActorLocation() + FVector(0, 20, 25));
	});
	At(1.f, [this]() { TestShot(TEXT("W02_outlet_first")); });
	Press(1.f, EKeys::E);
	At(1.f, [this, Ok, PC, Ms]()
	{
		Ok((*Ms)[2]->Outlet == Rooms[0].Outlets[5] && !PC()->Route.IsValid(), TEXT("E on the PC then plugs the other end in"));
		PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("cable_net_3"), FVector(190, -120, 100)));
	});
	At(0.3f, [this, Aim]() { Aim(FVector(190, -110, 0), TyCable::PropPort(Rooms[0].Net[0], 5).GetLocation()); });
	Press(0.8f, EKeys::E);
	At(0.8f, [Aim, Ms]() { Aim(FVector(190, -110, 0), (*Ms)[2]->GetActorLocation() + FVector(0, 20, 25)); });
	Press(1.f, EKeys::E);
	At(1.f, [this, Ok, Ms]()
	{
		Ok((*Ms)[2]->Net == Rooms[0].Net[0], TEXT("the same works from the network box"));
		// the rest of the rack
		for (int32 i = 0; i < 6; i++) TyCable::AutoAll(this, (*Ms)[i]);
		TyCable::Auto(this, (*Ms)[6], EPort::Ethernet);
	});
	At(2.f, [this, Ok, Ms]()
	{
		TSet<ATycoonProp*> Used;
		int32 Run = 0;
		for (int32 i = 0; i < 6; i++) { Used.Add((*Ms)[i]->Outlet); Run += (*Ms)[i]->bRunning ? 1 : 0; }
		Ok(Used.Num() == 6 && Run == 6 && !Used.Contains(Rooms[0].Outlets[1]) && !Used.Contains(Rooms[0].Outlets[3]), FString::Printf(TEXT("all six run off the rack's own outlets (%d running, %d outlets)"), Run, Used.Num()));
	});

	// the extension cord
	At(0.2f, [this, PC, Aim]()
	{
		PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("power_strip"), FVector(20, -60, 100)));
		Aim(FVector(20, -10, 0), FVector(0, -130, 0));
	});
	At(1.f, [this, Ok, PC]()
	{
		const APartActor* G = Cast<APartActor>(PC()->Ghost);
		Ok(G && G->Box->GetUnscaledBoxExtent().Z < 4.f && G->Vis.Meshes.Num() == 1, TEXT("the preview is a cord, not a fan"));
		TestShot(TEXT("W03_cord_preview"));
	});
	Press(1.f, EKeys::E);
	auto Cord = [this]() -> ACoolerActor* { for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) if (It->IsStrip() && !It->IsActorBeingDestroyed()) return *It; return nullptr; };
	At(1.5f, [this, Ok, Cord, Aim]()
	{
		Ok(Cord() != nullptr, TEXT("it is down"));
		if (Cord()) Aim(FVector(20, -40, 0), Cord()->GetActorLocation() + FVector(0, 0, 4));
	});
	Press(0.8f, EKeys::E);
	At(0.8f, [this, Ok, PC, Aim]()
	{
		Ok(PC()->Route.IsValid(), TEXT("E on the cord takes its plug, wherever on it you aim"));
		Aim(FVector(20, -90, 0), TyCable::PropPort(Rooms[0].Outlets[1], 0).GetLocation());
	});
	Press(0.8f, EKeys::E);
	At(0.8f, [this, Ok, Cord, PC, Aim]()
	{
		Ok(Cord() && Cord()->Outlet == Rooms[0].Outlets[1], TEXT("and it goes into a wall outlet"));
		PC()->HoldActor(APartActor::Spawn(GetWorld(), FName("cable_power_3"), FVector(20, -60, 100)));
		if (Cord()) Aim(FVector(20, -40, 0), Cord()->GetActorTransform().TransformPosition(FVector(3.5f, 2, 1)));
	});
	At(0.6f, [Ok, PC, Cord]() { Ok(Cord() && PC()->Focus == Cord()->Strip, TEXT("with a cable in hand, aiming anywhere on the cord means its sockets")); });
	Press(0.6f, EKeys::E);
	At(0.8f, [Ok, PC, Cord, Aim, Ms]()
	{
		Ok(PC()->Route.IsValid() && Cord() && PC()->Route->Start == Cord()->Strip, TEXT("a cable plugs into the cord like into an outlet"));
		Aim(FVector(40, -90, 0), (*Ms)[6]->GetActorLocation() + FVector(0, 10, 25));
	});
	Press(0.8f, EKeys::E);
	At(2.f, [this, Ok, Cord, Ms]()
	{
		Ok(Cord() && (*Ms)[6]->Outlet == Cord()->Strip && (*Ms)[6]->bRunning, TEXT("the seventh PC runs off the cord"));
		if (Cord()) TestLook(Cord()->GetActorLocation() + FVector(60, 80, 70), Cord()->GetActorLocation());
	});
	At(4.f, [this]() { TestShot(TEXT("W04_cord_plugged")); });
	At(0.f, [this]() { RoomTemp = 44.f; });
	At(0.5f, [this]() { TestLook(FVector(60, 30, 165), FVector(160, -290, 95)); });
	At(4.f, [this]() { TestShot(TEXT("W05_rack_cabled")); });
	At(0.5f, [this]() { TestLook(FVector(190, -190, 190), FVector(190, -300, 203)); });
	At(4.f, [this]() { TestShot(TEXT("W06_network_box")); });

	auto Look = [this, At](FVector Eye, FVector To, const TCHAR* Name) { const FString N(Name); At(0.3f, [this, Eye, To]() { RoomTemp = 22.f; TestLook(Eye, To); }); At(3.f, [this, N]() { TestShot(N); }); };
	Look(FVector(-60, -60, 165), FVector(-105, -290, 110), TEXT("G01_desk"));
	Look(FVector(-100, -190, 165), FVector(-100, -300, 176), TEXT("G02_painting"));
	Look(FVector(-10, -150, 130), FVector(-90, -240, 0), TEXT("G03_rug"));
	Look(FVector(-120, 90, 170), FVector(-190, 280, 85), TEXT("G04_bench"));
	Look(FVector(120, 130, 165), FVector(345, 150, 165), TEXT("G05_window"));
	Look(FVector(-420, 60, 200), FVector(-1800, -200, 150), TEXT("G06_outside_front"));
	Look(FVector(-900, -900, 260), FVector(0, 0, 150), TEXT("G07_outside_house"));
	Look(FVector(130, 60, 160), FVector(120, 290, 140), TEXT("G08_storage"));
	At(0.f, [this]()
	{
		APartActor::Spawn(GetWorld(), FName("cable_power_3"), FVector(120, -110, 1));
		APartActor::Spawn(GetWorld(), FName("cable_net_3"), FVector(150, -110, 1));
	});
	Look(FVector(50, -272, 52), FVector(30, -297, 39), TEXT("G09_plug_wall"));
	Look(FVector(28, -108, 22), FVector(0, -128, 4), TEXT("G11_plug_cord"));
	Look(FVector(170, -262, 222), FVector(184, -294, 201), TEXT("G12_plug_net"));
	Look(FVector(135, -75, 45), FVector(135, -110, 2), TEXT("G13_loose_cables"));
	Look(FVector(35, -275, 60), FVector(60, -230, 25), TEXT("G14_plug_pc"));
	Look(FVector(-300, 40, 175), FVector(250, -120, 90), TEXT("G10_room"));
	// what CoinBay says
	At(0.5f, [this, Ok, PC]()
	{
		PC()->SetUI(true);
		MineAll(0);
		Ok(MinersOn(0) == 7 && MinersOn(2) == 0, TEXT("seven miners on GarageCoin"));
		PC()->TermExec(TEXT("set all mine moonrock"));
		Ok(MinersOn(2) == 7 && MinersOn(0) == 0, TEXT("the terminal moves them all to MoonRock, and that is what CoinBay now counts"));
	});
	auto Page = [this, At, PC](const TCHAR* Click1, const TCHAR* Click2, const TCHAR* Name)
	{
		for (const TCHAR* C : {Click1, Click2})
		{
			const FString Js = FString::Printf(TEXT("document.querySelector('%s').click();"), C);
			At(1.5f, [PC, Js]() { if (ATycoonHUD* H = Cast<ATycoonHUD>(PC()->GetHUD())) if (H->WebUI) H->WebUI->TestEval(2, Js); });
		}
		const FString File = FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(Name) + TEXT(".png"));
		At(2.f, [File]() { FScreenshotRequest::RequestScreenshot(File, true, false); });
	};
	At(1.f, []() {});
	Page(TEXT("[data-app=coin]"), TEXT("[data-coin=\"2\"]"), TEXT("W07_coinbay"));
	At(0.5f, [PC]() { PC()->TermExec(TEXT("set pc1 mine garagecoin")); });
	Page(TEXT("[data-coin=\"0\"]"), TEXT("[data-coin=\"2\"]"), TEXT("W08_coinbay_mixed"));
	Page(TEXT("[data-app=shop]"), TEXT("[data-cat=Cable]"), TEXT("W09_shop_cables"));
	Page(TEXT("[data-cat=Cable]"), TEXT("[data-cat=Sell]"), TEXT("W09_shop_sell"));
	At(0.5f, [this, Ok, PC, Cord]()
	{
		MineAll(1);
		Ok(MinersOn(1) == 7, TEXT("the button on CoinBay moves every miner, whatever it was set to"));
		PC()->SetUI(false);
		const double Was = Cash;
		Ok(Standing(FName("power_strip")).Num() == 1 && SellPart(FName("power_strip")) && Cash > Was, TEXT("a cord that is set up can be sold"));
	});
	At(1.5f, [this, Ok, Cord, Ms]()
	{
		Ok(!Cord() && !(*Ms)[6]->Outlet && Rooms[0].Outlets.Num() == 9, TEXT("it is gone, and what was plugged into it is unplugged"));
	});
	// and picked up again by hand
	At(0.2f, [this, Aim]()
	{
		ACoolerActor::Spawn(GetWorld(), FName("power_strip"), FVector(0, -130, 0.3f), FRotator::ZeroRotator);
		Aim(FVector(20, -40, 0), FVector(0, -130, 4));
	});
	Press(0.8f, EKeys::R);
	At(0.8f, [Ok, PC, Cord]() { const APartActor* P = Cast<APartActor>(PC()->Held); Ok(P && P->PartId == FName("power_strip") && !Cord(), TEXT("R picks the cord up, aiming at its sockets")); });
	At(2.f, []() { FPlatformMisc::RequestExit(false); });
}

// -DtInner: only looks inside a few different machines, to check that every drive and cable ends where it should.
void ATycoonGameMode::SetupInnerShots()
{
	struct FSet { TArray<const TCHAR*> Ids; int32 Ssds, Hdds; FVector Eye, At; };
	static const TArray<FSet> Sets = {
		{{TEXT("case_mid"), TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_aio360"), TEXT("ram_ddr4_16")}, 2, 2, FVector(10, 46, 34), FVector(0, 0, 20)},
		{{TEXT("case_mid"), TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("nv_rtx3060"), TEXT("nv_rtx3060"), TEXT("psu_1600")}, 2, 2, FVector(16, 46, 38), FVector(-2, 0, 22)},
		{{TEXT("case_mini"), TEXT("mb_a320"), TEXT("cpu_ath3000"), TEXT("cool_stock"), TEXT("ram_ddr4_8"), TEXT("psu_450")}, 1, 2, FVector(10, 46, 34), FVector(0, 0, 20)},
		{{TEXT("case_frame8"), TEXT("mb_mining"), TEXT("cpu_r5_3600"), TEXT("cool_stock"), TEXT("ram_ddr4_8"), TEXT("psu_1600"), TEXT("psu_1600"), TEXT("psu_1600"), TEXT("amd_rx580")}, 1, 2, FVector(15, 75, 55), FVector(2, 0, 8)},
		{{TEXT("case_node"), TEXT("mb_server"), TEXT("cpu_epyc"), TEXT("cool_sp5"), TEXT("ram_ddr5_64"), TEXT("nv_h100"), TEXT("nv_h100"), TEXT("psu_srv")}, 4, 0, FVector(14, 2, 60), FVector(-6, 24, 8)},
	};
	auto Ok = [](bool b, const FString& T) { UE_LOG(LogTemp, Display, TEXT("[Round8] %s  %s"), b ? TEXT("PASS") : TEXT("FAIL"), *T); };
	float T = 3.f;
	for (int32 i = 0; i < Sets.Num(); i++)
	{
		AutoSteps.Add(TPair<float, TFunction<void()>>(T, [this, i, Ok]()
		{
			const FSet& Set = Sets[i];
			for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) It->Destroy();
			APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName(Set.Ids[0]), FVector(40, -60, 90.f), FRotator::ZeroRotator);
			const bool bServer = B->IsNode();
			for (int32 k = 1; k < Set.Ids.Num(); k++) { const FString E = B->TryInstall(FName(Set.Ids[k])); if (!E.IsEmpty()) Ok(false, FString(Set.Ids[k]) + TEXT(": ") + E); }
			int32 Ssds = 0, Hdds = 0;
			FString Why;
			while (Ssds < 9 && (Why = B->TryInstall(FName(bServer ? TEXT("sto_6") : TEXT("sto_2")))).IsEmpty()) Ssds++;
			const FString WhyHdd = [&]() { FString E; while (Hdds < 9 && (E = B->TryInstall(FName("sto_1"))).IsEmpty()) Hdds++; return E; }();
			Ok(Ssds == Set.Ssds && Hdds == Set.Hdds, FString::Printf(TEXT("%s takes %d SSDs and %d hard drives (%s / %s)"), Set.Ids[0], Ssds, Hdds, *Why, *WhyHdd));
			Ok(!B->State.CanInstall(*FCatalog::Find(FName(bServer ? TEXT("sto_2") : TEXT("sto_6")))).IsEmpty(), TEXT("and not the other kind of SSD"));
			const FTransform X = B->GetActorTransform();
			TestLook(X.TransformPosition(Set.Eye), X.TransformPosition(Set.At));
		}));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T + 2.5f, [this, i]() { TestShot(FString::Printf(TEXT("N0%d_inside"), i + 1)); }));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T + 3.f, [this, i]()
		{
			if (i > 2) return;
			for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (!It->IsActorBeingDestroyed()) TestLook(It->GetActorTransform().TransformPosition(FVector(16, 42, 20)), It->GetActorTransform().TransformPosition(FVector(12.6f, 0, 5)));
		}));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T + 4.5f, [this, i]() { if (i <= 2) TestShot(FString::Printf(TEXT("N0%d_bays"), i + 1)); }));
		T += 5.5f;
	}
	AutoSteps.Add(TPair<float, TFunction<void()>>(T, []() { FPlatformMisc::RequestExit(false); }));
}

// -DtHud: pictures of the HUD itself, in a garage (use with -DtSave=<a copy of a save>).
void ATycoonGameMode::SetupHudShots()
{
	auto At = [this](float T, TFunction<void()> F) { AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (FString(Name) + TEXT(".png")), true, false); };
	At(5.f, [Shot]() { Shot(TEXT("H01_start")); });
	At(9.f, [this]()
	{
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
			if (It->bFinished)
			{
				const FVector P = It->Box->Bounds.Origin;
				const FVector In = (FVector(0, 0, P.Z) - P).GetSafeNormal2D();
				TestLook(P + In * 150.f + FVector(0, 0, 25), P);
				break;
			}
	});
	At(11.f, [this]() { Cash += 380; });
	At(11.7f, [Shot]() { Shot(TEXT("H02_pc")); });
	// the main breaker: the electrician adds to the total, too much trips everything, switching a PC off lets it come back
	At(12.5f, [this]()
	{
		UE_LOG(LogTemp, Display, TEXT("[Round8] %.0f W wanted, %.0f W used, %.0f W there is"), PotentialDraw, TotalWatts, Capacity());
		UE_LOG(LogTemp, Display, TEXT("[Round8] %s  this garage runs on what it has"), !bTripped && TotalWatts > 100.f ? TEXT("PASS") : TEXT("FAIL"));
		const float Was = Capacity();
		ElecJobs[Stage] = 1;
		const float One = Capacity();
		BuyBreaker();
		UE_LOG(LogTemp, Display, TEXT("[Round8] %s  the electrician adds power (%.0f to %.0f W)"), Capacity() > One && Capacity() == Was ? TEXT("PASS") : TEXT("FAIL"), One, Capacity());
		TestSupply = PotentialDraw - 300.f - Capacity();
	});
	At(13.5f, [this]() { UE_LOG(LogTemp, Display, TEXT("[Round8] %s  using too much trips the main breaker and everything goes off"), bTripped && TotalWatts < 1.f ? TEXT("PASS") : TEXT("FAIL")); });
	At(14.f, [Shot]() { Shot(TEXT("H03_spend")); });
	At(14.7f, [this]()
	{
		ResetBreaker();
		UE_LOG(LogTemp, Display, TEXT("[Round8] %s  it won't reset while you still want too much"), bTripped ? TEXT("PASS") : TEXT("FAIL"));
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It)
			if (It->bFinished && It->bOn && It->Outlet)
			{
				UE_LOG(LogTemp, Display, TEXT("[Round8] %s  a PC can be switched off while the breaker is out"), (It->LookNow() & 2) ? TEXT("PASS") : TEXT("FAIL"));
				It->bOn = false;
				break;
			}
	});
	At(15.5f, [this]() { ResetBreaker(); });
	At(16.2f, [this]() { UE_LOG(LogTemp, Display, TEXT("[Round8] %s  with one PC off it resets and the rest come back (%.0f W)"), !bTripped && TotalWatts > 100.f ? TEXT("PASS") : TEXT("FAIL"), TotalWatts); TestSupply = 0.f; });
	At(17.f, [this]()
	{
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(40, -60, 90.f), FRotator::ZeroRotator);
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600")}) B->TryInstall(FName(Id));
		if (ATycoonPlayerController* C = Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController())) C->EnterBuild(B, nullptr);
	});
	At(20.f, [Shot]() { Shot(TEXT("H04_build")); });
	At(22.f, []() { FPlatformMisc::RequestExit(false); });
}
