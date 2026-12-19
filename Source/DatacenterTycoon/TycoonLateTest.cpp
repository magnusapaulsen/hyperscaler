// -DtLateTest=1 -DtSave=<file>, then =2: the lab, heat beyond the garage, bandwidth, technicians and the menus.
#include "TycoonGame.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "TycoonLate.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonStaff.h"
#include "TycoonUI.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"

void ATycoonGameMode::SetupLateTest(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	SetTickableWhenPaused(true); // the script has to keep going while the menus are up
	TSharedRef<float> Clock = MakeShared<float>(8.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto UI = [PC]() { return Cast<ATycoonHUD>(PC()->GetHUD())->WebUI; };
	auto Check = [At](float Wait, const TCHAR* Name, TFunction<bool()> F)
	{
		FString N = Name;
		At(Wait, [N, F]() { UE_LOG(LogTemp, Display, TEXT("[LateTest] %s  %s"), F() ? TEXT("PASS") : TEXT("FAIL"), *N); });
	};
	auto End = [At]() { At(2.f, []() { UE_LOG(LogTemp, Display, TEXT("[LateTest] finished")); FPlatformMisc::RequestExit(false); }); };
	auto Racks = [this]() { TArray<ARackActor*> Out; for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) Out.Add(*It); return Out; };

	if (Phase == 2)
	{
		Check(0.f, TEXT("reload: the released model is still out"), [this]() { return Models.Num() == 1 && Royalties() > 2400.f; });
		Check(0.f, TEXT("reload: the second run is still going"), [this]() { return Runs.Num() == 1 && Runs[0].Done > 1000.0; });
		Check(0.f, TEXT("reload: cooling units are still on"), [this]() { return CrahOn == 2; });
		Check(0.f, TEXT("reload: the internet plan is kept"), [this]() { return NetPlan[2] == 1; });
		Check(1.f, TEXT("reload: the rack kept its fast switch and liquid cooling"), [Racks]() { return Racks().Num() > 0 && Racks()[0]->SwitchId == TEXT("net_switch_ib") && Racks()[0]->bLiquid; });
		End();
		return;
	}

	auto Server = [this](ARackActor* R, int32 Slot, int32 Job)
	{
		APCBuildActor* N = APCBuildActor::Spawn(GetWorld(), FName("case_node"), R->GetActorLocation());
		TArray<FName> Parts = {"mb_server", "cpu_epyc", "cool_sp5", "sto_6", "psu_srv", "psu_srv", "psu_srv"};
		for (int32 i = 0; i < 8; i++) { Parts.Add("ram_ddr5_64"); }
		for (FName Id : Parts) N->State.Install(*FCatalog::Find(Id));
		for (int32 i = 0; i < 8; i++) N->State.Install(*FCatalog::Find(FName("nv_h100")));
		N->State.Case = FName("case_node");
		N->bFinished = true;
		N->MachineName = FString::Printf(TEXT("Test %d"), Slot);
		N->WorkloadIdx = Job;
		N->Rebuild();
		R->Mount(N, Slot);
	};

	// ---- heat in the warehouse
	Check(0.f, TEXT("20 kW in a bare warehouse is far too hot"), []() { return TyHeat::SettlesWarehouse(20000.f, 0, 0, 0, 0) > TyHeat::Worst; });
	Check(0.f, TEXT("drum fans help"), []() { return TyHeat::SettlesWarehouse(20000.f, 0, 4, 0, 0) < TyHeat::SettlesWarehouse(20000.f, 0, 0, 0, 0) - 15.f; });
	Check(0.f, TEXT("two industrial ACs make it comfortable"), []() { return TyHeat::SettlesWarehouse(20000.f, 0, 1, 0, 2) < TyHeat::Comfort; });
	At(0.f, [this]() { Cash = 10000000; Upgrade(); });
	At(3.f, [this]()
	{
		APartActor::Spawn(GetWorld(), FName("fan_drum"), Rooms[1].Origin + FVector(-500, 100, 1));
		ACoolerActor* F = ACoolerActor::Spawn(GetWorld(), FName("fan_drum"), Rooms[1].Origin + FVector(-480, 300, 0), FRotator::ZeroRotator);
		ACoolerActor* A = ACoolerActor::Spawn(GetWorld(), FName("ac_floor"), Rooms[1].Origin + FVector(-480, 450, 0), FRotator::ZeroRotator);
		TyCable::Auto(this, F, EPort::Power);
		TyCable::Auto(this, A, EPort::Power);
		SyncCables();
	});
	Check(2.f, TEXT("the drum fan and the standing AC plug in and run"), [this]()
	{
		int32 On = 0;
		for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) On += It->IsOn() ? 1 : 0;
		return On == 2;
	});

	// ---- technicians, in the warehouse
	At(0.5f, [this]() { Techs = 1; });
	Check(2.f, TEXT("hiring a technician puts a person in the building"), [this]()
	{
		int32 N = 0;
		for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It) N++;
		return N == 1;
	});
	At(0.2f, [this]()
	{
		FBuildState B;
		B.Case = FName("case_mid");
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("psu_750"), TEXT("nv_rtx3060")}) B.Install(*FCatalog::Find(FName(Id)));
		SpawnPrebuilt(B);
	});
	Check(75.f, TEXT("the technician carries an ordered PC to an outlet and cables it in"), [this]()
	{
		for (APCBuildActor* M : GetMachines()) if (M->Outlet && M->Net && !M->bStaffJob) return true;
		return false;
	});
	Check(2.f, TEXT("and it starts earning"), [this]() { for (APCBuildActor* M : GetMachines()) if (M->Income > 0.f) return true; return false; });

	// ---- bandwidth on the office line
	Check(0.f, TEXT("one PC fits on the basic line"), [this]() { for (APCBuildActor* M : GetMachines()) if (M->Net && M->LinkFactor < 0.999f) return false; return true; });
	Check(0.f, TEXT("a full link earns everything, a link at half earns less"), []() { return TyNet::Factor(100, 400) == 1.f && FMath::IsNearlyEqual(TyNet::Factor(800, 400), 0.7f, 0.001f); });

	// ---- the datacenter
	At(0.5f, [this]() { Techs = 0; Cash = 1000000000.0; TestSupply = 1.0e6f; Upgrade(); });
	At(4.f, [this]()
	{
		FVector Where = Rooms[2].Origin;
		for (ATycoonProp* O : Rooms[2].Outlets) if (O->bRackFeed) { Where = O->GetActorLocation(); break; }
		ARackActor* R = ARackActor::Spawn(GetWorld(), Where, FRotator::ZeroRotator);
		ConnectRack(R);
		R->bSwitch = true;
		R->Rebuild();
		TyCable::AutoAll(this, R);
	});
	At(1.f, [this, Racks, Server]() { for (int32 i = 0; i < 8; i++) Server(Racks()[0], i, 5); for (APCBuildActor* M : Racks()[0]->Nodes()) M->Patch = 3; SyncCables(); });
	Check(3.f, TEXT("eight training servers overload the standard switch"), [Racks]() { return Racks()[0]->NetNeed > 1100.f && Racks()[0]->NetFactor < 0.75f; });
	TSharedRef<float> Slow = MakeShared<float>(0.f);
	At(0.1f, [this, Slow, Racks]() { *Slow = Racks()[0]->Nodes()[0]->Income / FMath::Max(0.01f, HeatEarn); });
	At(0.1f, [Racks]() { Racks()[0]->SwitchId = FName("net_switch_ib"); Racks()[0]->Rebuild(); });
	Check(2.f, TEXT("an InfiniBand switch fixes it"), [this, Racks, Slow]() { return Racks()[0]->NetFactor > 0.999f && Racks()[0]->Nodes()[0]->Income / FMath::Max(0.01f, HeatEarn) > *Slow * 1.2f; });
	Check(0.f, TEXT("the internet installer upgrades the line"), [this]() { const int32 Was = TyNet::PlanMbps(2, NetPlan[2]); return BuyNetPlan() && TyNet::PlanMbps(2, NetPlan[2]) > Was; });

	// ---- heat in the hall
	Check(0.f, TEXT("a rack of H100s is more than the hall can cool at first"), []() { return TyHeat::SettlesHall(55000.f, 0) > TyHeat::Comfort; });
	Check(25.f, TEXT("the hall warms up and the servers slow down"), [this]() { return RoomTemp > TyHeat::Comfort && HeatEarn < 1.f; });
	Check(0.f, TEXT("there are eight cooling units to switch on"), [this]() { int32 N = 0; for (TActorIterator<ATycoonProp> It(GetWorld()); It; ++It) N += It->Type == EPropType::Crah ? 1 : 0; return N == 8; });
	Check(0.f, TEXT("a cooling unit can be switched on"), [this]() { return BuyCrah() && BuyCrah() && CrahOn == 2; });
	Check(70.f, TEXT("and the hall comes back under 30"), [this]() { return RoomTemp < TyHeat::Comfort && HeatEarn > 0.999f; });
	TSharedRef<float> Air = MakeShared<float>(0.f);
	At(0.1f, [this, Air, Racks]() { *Air = CoolLoad; Racks()[0]->bLiquid = true; Racks()[0]->Rebuild(); });
	Check(1.5f, TEXT("liquid cooling takes the rack's heat out of the air"), [this, Air]() { return *Air > 30000.f && CoolLoad < *Air * 0.2f; });

	// ---- technicians rack servers
	At(0.5f, [this]() { Techs = 1; });
	At(2.f, [this, Racks]()
	{
		APCBuildActor* Top = Racks()[0]->Nodes().Last();
		Racks()[0]->Unmount(Top);
		Top->bStaffJob = true;
		Top->SetActorLocation(Rooms[2].Start + FVector(150, 100, -91));
	});
	Check(100.f, TEXT("the technician carries a loose server to the rack and racks it"), [Racks]() { return Racks()[0]->Nodes().Num() == 8; });
	TSharedRef<TArray<TWeakObjectPtr<AActor>>> Props = MakeShared<TArray<TWeakObjectPtr<AActor>>>();
	At(0.5f, [this, Racks, Props]()
	{
		ARackActor* R = Racks()[0];
		const FTransform X = R->GetActorTransform();
		const float Yaw = R->GetActorRotation().Yaw + 90.f;
		Props->Add(ACoolerActor::Spawn(GetWorld(), FName("ac_floor"), X.TransformPosition(FVector(-150, 120, 0)), FRotator(0, Yaw, 0)));
		Props->Add(ACoolerActor::Spawn(GetWorld(), FName("fan_drum"), X.TransformPosition(FVector(-285, 160, 0)), FRotator(0, Yaw - 20, 0)));
		for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It)
		{
			It->SetActorTickEnabled(false);
			It->SetActorLocationAndRotation(X.TransformPosition(FVector(85, 135, 0)), FRotator(0, Yaw - 15, 0));
		}
		TestLook(X.TransformPosition(FVector(-90, 450, 165)), X.TransformPosition(FVector(-80, 60, 100)));
	});
	At(4.f, []() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_hall.png"), false, false); });
	At(2.f, [this, PC, Props]()
	{
		for (auto& P : *Props) if (P.IsValid()) P->Destroy();
		PC()->SetViewTarget(PC()->GetPawn());
	});
	At(0.1f, [this]() { Techs = 0; });
	Check(2.f, TEXT("letting the engineer go removes them"), [this]() { int32 N = 0; for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It) N += It->IsActorBeingDestroyed() ? 0 : 1; return N == 0; });

	// ---- the lab
	Check(0.f, TEXT("a reasoning model needs a language model first"), [this]() { TyLab::FPlan P; P.Node = TyLab::Find(TEXT("r1")); StartCompany(0, FString()); return Models.Num() == 0 && Runs.Num() == 0 && !StartTraining(P) && !ReleaseModel(0, false); });
	Check(0.f, TEXT("the first training run starts"), [this]() { const double Was = Cash; return StartTraining(Plan) && Runs.Num() == 1 && Cash < Was - Plan.Cost() * 0.9; });
	Check(3.f, TEXT("servers on the run make progress"), [this]() { return TrainRate > 1000.f && Runs[0].Done > 0.0 && TrainServers == 8; });
	Check(0.f, TEXT("it can't be released before it works"), [this]() { return Runs[0].Done >= Runs[0].Work() || !ReleaseModel(0, false); });
	At(0.f, [this]() { Runs[0].Done = Runs[0].Work() * 1.5; });
	Check(1.f, TEXT("training past 100% gives a better model, and releasing pays"), [this]() { return ReleaseModel(0, false) && Models.Num() == 1 && Models[0].Quality > 1.1f && Royalties() > 2500.f; });
	Check(1.5f, TEXT("royalties show up in income"), [this]() { return TotalIncome > Royalties(); });
	Check(0.f, TEXT("the second run starts with a full rack"), [this]() { Plan.Node = 1; return StartTraining(Plan); });
	Check(0.f, TEXT("a mixture of experts needs twice the servers and less work"), [this]() { TyLab::FPlan P, Q; Q.bMoe = true; return Q.Servers() == 2 * P.Servers() && Q.Work() < P.Work(); });

	// ---- menus
	At(1.f, [PC]() { PC()->MenuCommand(TEXT("open")); });
	Check(2.f, TEXT("the pause menu opens and stops the game"), [this, PC]() { return PC()->Menu == 2 && GetWorld()->IsPaused(); });
	At(0.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_pause.png"), true, false); });
	At(2.f, [UI]() { UI()->TestEval(3, TEXT("document.querySelector('[data-view=settings]').click();")); });
	At(2.f, [UI]() { UI()->TestEval(3, TEXT("var r=document.querySelector('[data-set=volume]');r.value=40;r.dispatchEvent(new Event('input',{bubbles:true}));")); });
	Check(2.f, TEXT("the volume slider changes the volume"), []() { return FMath::IsNearlyEqual(TySfx::Volume, 0.4f); });
	At(0.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_settings.png"), true, false); });
	At(2.f, [UI]() { UI()->TestEval(3, TEXT("var r=document.querySelector('[data-set=sens]');r.value=60;r.dispatchEvent(new Event('input',{bubbles:true}));")); });
	Check(2.f, TEXT("the sensitivity slider changes the sensitivity"), [PC]() { return FMath::IsNearlyEqual(PC()->Sens, 0.6f); });
	Check(0.f, TEXT("settings are remembered"), [PC]() { TySfx::Volume = 1.f; PC()->Sens = 0.1f; PC()->LoadSettings(); return FMath::IsNearlyEqual(TySfx::Volume, 0.4f) && FMath::IsNearlyEqual(PC()->Sens, 0.6f); });
	At(1.f, [UI]() { UI()->TestEval(3, TEXT("view='home';renderMenu(S);")); });
	At(1.f, [PC]() { PC()->MenuCommand(TEXT("main")); });
	At(2.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_main.png"), true, false); });
	At(2.f, [UI]() { UI()->TestEval(3, TEXT("document.querySelector('.go').click();")); });
	Check(2.f, TEXT("the button on the main menu puts you back in the game"), [this, PC]() { return PC()->Menu == 0 && !GetWorld()->IsPaused(); });

	// ---- the laptop pages
	At(1.f, [PC]() { PC()->SetUI(true); });
	At(3.f, [UI]() { UI()->TestEval(2, TEXT("open_('lab');")); });
	At(2.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_lab.png"), true, false); });
	At(2.f, [UI]() { UI()->TestEval(2, TEXT("0;")); });
	At(1.f, [UI]() { UI()->TestEval(2, TEXT("open_('crew');")); });
	At(2.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_crew.png"), true, false); });
	At(2.f, [this, UI]() { Models.Add(TyLab::FOut()); Models.Last().Node = TyLab::Find(TEXT("asi")); UI()->TestEval(2, TEXT("open_('lab');")); });
	At(3.f, [this]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots/late_won.png"), true, false); });
	At(2.f, [this, PC]() { Models.SetNum(1); PC()->SetUI(false); });
	At(2.f, [this]() { SaveGame(); });
	End();
}
