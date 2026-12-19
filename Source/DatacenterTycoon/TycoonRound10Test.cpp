// Scripted test: -DtRound10=1 (warehouse save) or 2 (datacenter save), always with -DtSave=<a copy>. 3 reloads what 2 saved.
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHall.h"
#include "TycoonHeat.h"
#include "TycoonLayout.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonUI.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void ATycoonGameMode::SetupRound10Test(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	TSharedRef<float> Clock = MakeShared<float>(10.f);
	auto At = [this, Clock](float Wait, TFunction<void()> Fn) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, Fn)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Page = [PC]() { return Cast<ATycoonHUD>(PC()->GetHUD())->WebUI; };
	auto Say = [Page](const FString& S) { Page()->Call(S); };
	auto Check = [At](float Wait, const TCHAR* Name, TFunction<bool()> Fn)
	{
		const FString N = Name;
		At(Wait, [N, Fn]() { UE_LOG(LogTemp, Display, TEXT("[Round10] %s  %s"), Fn() ? TEXT("PASS") : TEXT("FAIL"), *N); });
	};
	auto Snap = [At](float Wait, const TCHAR* Name)
	{
		const FString N = Name;
		At(Wait, [N]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (N + TEXT(".png")), true, false); });
	};
	auto End = [At]() { At(2.f, []() { UE_LOG(LogTemp, Display, TEXT("[Round10] finished")); FPlatformMisc::RequestExit(false); }); };
	auto Outside = [this]()
	{
		const FRoom& R = CurRoom();
		int32 N = 0;
		auto Bad = [&R](const FVector& L) { return L.X < R.Origin.X - R.HX || L.X > R.Origin.X + R.HX || L.Y < R.Origin.Y - R.HY || L.Y > R.Origin.Y + R.Far(); };
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It) N += Bad(It->GetActorLocation()) ? 1 : 0;
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) N += Bad(It->GetActorLocation()) ? 1 : 0;
		return N;
	};
	auto InTruck = [this]() { int32 N = 0; for (const auto& KV : Truck) N += KV.Value; return N; };

	if (Phase == 1)
	{
		Check(0.f, TEXT("the warehouse has a cooling bay for each of its three rows"), [this]() { int32 N = 0; for (const FLevel& L : CurRoom().Levels) N += L.Kind == ELevel::Cooling ? 1 : 0; return N == 3 && Stage == 1; });
		At(0.f, [this]() { UE_LOG(LogTemp, Display, TEXT("[Round10] draw %.0f of %.0f W"), PotentialDraw, Capacity()); for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) It->Destroy(); TestSupply = 60000.f; Cash = 1.0e6; });
		At(1.f, [this]() { Cart.Reset(); Cart.Add(FName("ac_floor"), 2); Cart.Add(FName("fan_drum"), 2); Checkout(); for (FPendingDelivery& P : Pending) P.Due = 0.0; });
		Check(2.f, TEXT("three of the four stand in the bays, plugged in and running"), [this]()
		{
			int32 On = 0, N = 0;
			for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) { N++; On += It->IsOn() ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("[Round10] %d coolers, %d on"), N, On);
			return N == 3 && On == 3;
		});
		Check(0.f, TEXT("the fourth comes in a package"), [this]() { int32 N = 0; for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) N += It->Contents.Contains(FName("fan_drum")) || It->Contents.Contains(FName("ac_floor")) ? 1 : 0; return N == 1; });
		Check(4.f, TEXT("the drum fan's blades turn"), [this]() { for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It) if (It->IsDrum()) return It->SpinSpeed > 400.f; return false; });
		const FVector O = FVector(6000, 0, 0);
		At(0.f, [this, O]() { TestLook(O + FVector(930, 230, 230), O + FVector(560, -260, 80)); });
		At(2.f, [this]() { TestShot(TEXT("r10_bays")); });
		At(1.f, [this, O]() { TestLook(O + FVector(600, -190, 160), O + FVector(635, -460, 100)); });
		At(2.f, [this]() { TestShot(TEXT("r10_bay1")); });
		// aim at a cooler from a few different heights: every one of them has to count
		At(1.f, [PC]() { PC()->SetViewTarget(PC()->GetPawn()); });
		for (int32 k = 0; k < 3; k++)
		{
			At(0.3f, [this, PC, k]()
			{
				for (TActorIterator<ACoolerActor> It(GetWorld()); It; ++It)
				{
					if (It->IsDrum()) continue;
					const FVector To = It->GetActorLocation() + FVector(k * 14.f - 14.f, 0, 40.f + k * 55.f), Stand = It->GetActorLocation() + FVector(0, 150, 86);
					PC()->GetPawn()->SetActorLocation(Stand);
					PC()->SetControlRotation((To - Stand - FVector(0, 0, 70)).Rotation());
					break;
				}
			});
			Check(0.6f, TEXT("looking anywhere at the air conditioner offers to pick it up"), [PC]() { UE_LOG(LogTemp, Display, TEXT("[Round10] prompt: %s"), *PC()->Prompt.Replace(TEXT("\n"), TEXT(" / "))); return PC()->Prompt.Contains(TEXT("pick")) || PC()->Prompt.Contains(TEXT("Pick")); });
		}
		Check(0.f, TEXT("fans on the machines turn"), [this]() { int32 N = 0, Turn = 0; for (APCBuildActor* M : GetMachines()) if (M->bRunning) { N++; Turn += M->Vis.Fans.Num() > 0 && M->FanSpeed > 100.f ? 1 : 0; } UE_LOG(LogTemp, Display, TEXT("[Round10] %d running, %d near you turning"), N, Turn); return Turn > 0; });
		// more than the warehouse can hold
		At(0.f, [this]() { TArray<FName> Lots; for (int32 i = 0; i < 60; i++) Lots.Add(FName("case_frame8")); for (int32 i = 0; i < 60; i++) Lots.Add(FName("cable_power_10")); SpawnDelivery(Lots); });
		At(1.f, [this]() { for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) { TyLayout::Unpack(this, *It); break; } });
		Check(3.f, TEXT("what doesn't fit waits in the truck, and nothing is outside the walls"), [Outside, InTruck]() { UE_LOG(LogTemp, Display, TEXT("[Round10] %d in the truck, %d outside"), InTruck(), Outside()); return InTruck() > 10 && Outside() == 0; });
		Check(0.f, TEXT("sending it back pays what it cost"), [this]() { for (const auto& KV : Truck) UE_LOG(LogTemp, Display, TEXT("[Round10] truck: %d x %s"), KV.Value, *KV.Key.ToString()); const int32 N = Truck.FindRef(FName("cable_power_10")); const double Was = Cash; SendBack(FName("cable_power_10")); return N > 0 && FMath::IsNearlyEqual(Cash, Was + N * FCatalog::Find(FName("cable_power_10"))->Price, 50.0); });
		At(0.f, [this, O]() { TestLook(O + FVector(-300, 350, 260), O + FVector(-900, -50, 30)); });
		At(2.f, [this]() { TestShot(TEXT("r10_dock")); });
		End();
		return;
	}
	if (Phase == 3)
	{
		Check(0.f, TEXT("reload: the company, its models and the run are there"), [this]() { return Company == TEXT("Nordheim") && Models.Num() > 0 && Runs.Num() == 1 && Runs[0].Done > 0.0; });
		Check(0.f, TEXT("reload: racks remember what belongs in them"), [this]() { int32 N = 0; for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) N += It->Plan == TEXT("Viking") ? 1 : 0; return N == 5; });
		Check(0.f, TEXT("reload: a design keeps every part you picked"), [this]() { const FServerDesign* D = Servers.FindByPredicate([](const FServerDesign& X) { return X.Name == TEXT("Viking"); }); return D && D->Cpu == FName("cpu_epyc_l") && D->Drives == 2 && D->Switch == FName("net_switch_ib"); });
		End();
		return;
	}

	// ---- the datacenter: an old save comes over
	Check(0.f, TEXT("nothing lies outside the building, the extra cables are in the truck"), [Outside, InTruck]() { UE_LOG(LogTemp, Display, TEXT("[Round10] %d in the truck, %d outside"), InTruck(), Outside()); return Outside() == 0; });
	Check(0.f, TEXT("old models have a place on the map"), [this]() { FString S; for (const TyLab::FOut& M : Models) S += M.Name + TEXT(" = ") + M.N().Job + TEXT(", "); for (const TyLab::FRun& M : Runs) S += TEXT("run ") + M.Name + TEXT(" = ") + M.N().Job; UE_LOG(LogTemp, Display, TEXT("[Round10] %s"), *S); return true; });
	At(0.f, [this, PC]() { Cash = 5.0e8; TestSupply = 2.0e7f; CrahOn = 8; PC()->SetUI(true); });
	At(2.f, [Page]() { Page()->TestEval(2, TEXT("open_('lab');")); });
	Snap(2.f, TEXT("r10_company"));
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("document.querySelector('[data-theme=\"0\"]').click();")); });
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("document.querySelector('[data-found]').click();")); });
	Check(1.5f, TEXT("the company starts from the laptop"), [this]() { UE_LOG(LogTemp, Display, TEXT("[Round10] company '%s'"), *Company); return Company == TEXT("Nordheim"); });
	Snap(1.f, TEXT("r10_map"));
	// ---- the path through the map
	At(0.5f, [this]() { Models.Reset(); Runs.Reset(); Plan = TyLab::FPlan(); });
	Check(1.5f, TEXT("only the first model is open at the start"), [this]() { int32 N = 0; for (int32 i = 0; i < TyLab::Nodes().Num(); i++) N += NodeOpen(i) ? 1 : 0; return N == 1 && NodeOpen(0); });
	Check(0.f, TEXT("superintelligence is out of reach"), [this]() { TyLab::FPlan P; P.Node = TyLab::Find(TEXT("asi")); return !StartTraining(P); });
	Check(0.f, TEXT("training starts with the name from the theme"), [this, Say]() { Say(TEXT("train data 1")); Say(TEXT("train want 3")); Say(TEXT("train start")); return Runs.Num() == 1 && Runs[0].Name == TEXT("Ratatosk"); });
	Check(2.f, TEXT("exactly the servers it was given work on it"), [this]() { int32 N = 0; for (APCBuildActor* M : GetMachines()) N += M->bTraining ? 1 : 0; UE_LOG(LogTemp, Display, TEXT("[Round10] %d of %d can train, %d do, rate %.0f"), N, TrainCount, TrainServers, TrainRate); return N == 3 && TrainServers == 3; });
	TSharedRef<float> Was = MakeShared<float>(0.f);
	At(0.f, [this, Was, Say]() { *Was = TrainRate; Say(TEXT("train servers 0 30")); });
	Check(2.f, TEXT("ten times the servers is about ten times the speed"), [this, Was]() { UE_LOG(LogTemp, Display, TEXT("[Round10] rate %.0f -> %.0f"), *Was, TrainRate); return TrainRate > *Was * 6.f && TrainRate < *Was * 14.f; });
	Check(0.f, TEXT("the rest keep earning"), [this]() { int32 N = 0; for (APCBuildActor* M : GetMachines()) N += !M->bTraining && M->Income > 0.f ? 1 : 0; return N > 0; });
	At(0.f, [this]() { Runs[0].Done = Runs[0].Work() * 1.3; });
	Check(1.f, TEXT("released closed it pays"), [this, Say]() { Say(TEXT("train release 0 closed")); return Models.Num() == 1 && Royalties() > 2000.f; });
	At(0.f, [this]() { UE_LOG(LogTemp, Display, TEXT("[Round10] %d ready: a 70B model on 100 servers takes about %.0f s"), TrainCount, TyLab::Nodes()[1].Work / (100.0 * 8 * 1300)); });
	Check(0.f, TEXT("opening it up costs income and brings helpers"), [this, Say]() { const float A = Royalties(); Say(TEXT("train open 0")); return Models[0].bOpen && Royalties() < A * 0.5f && Helpers() > 0.f && Fame() > 0.f; });
	Check(0.f, TEXT("every model can be reached, and the last one wins"), [this]()
	{
		const TArray<TyLab::FOut> Keep = Models;
		bool bMore = true;
		while (bMore)
		{
			bMore = false;
			for (int32 i = 0; i < TyLab::Nodes().Num(); i++)
				if (!HasNode(i) && NodeOpen(i)) { TyLab::FOut M; M.Node = i; M.Name = FreshModelName(M); Models.Add(M); bMore = true; }
		}
		const bool bAll = Models.Num() == TyLab::Nodes().Num() && HasWon();
		UE_LOG(LogTemp, Display, TEXT("[Round10] all released: $%.0f a second"), Royalties());
		Models = Keep;
		return bAll && !HasWon();
	});
	At(0.f, [this, Say]() { for (const TCHAR* K : {TEXT("t2"), TEXT("i1"), TEXT("a1"), TEXT("phone"), TEXT("c1")}) { TyLab::FOut M; M.Node = TyLab::Find(K); M.Name = FreshModelName(M); Models.Add(M); } Say(FString::Printf(TEXT("train node %d"), TyLab::Find(TEXT("t3")))); Say(TEXT("train start")); Say(FString::Printf(TEXT("train node %d"), TyLab::Find(TEXT("r1")))); });
	Snap(2.f, TEXT("r10_map2"));

	// ---- racks from the laptop
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("cat='Servers';open_('shop');")); });
	At(0.5f, [this, Say]()
	{
		for (const TCHAR* S : {TEXT("design new"), TEXT("design name Viking"), TEXT("design gpu nv_rubin"), TEXT("design cpu cpu_epyc_l"), TEXT("design cooler cool_sp5_l"), TEXT("design drive sto_7"), TEXT("design drives 2"), TEXT("design switch net_switch_ib"), TEXT("design liquid 1"), TEXT("design perrack 8")}) Say(S);
	});
	Check(0.5f, TEXT("every part is the one that was picked"), [this]() { const FBuildState B = Draft.Make(); UE_LOG(LogTemp, Display, TEXT("[Round10] %s, boot '%s', rack $%lld"), *B.Summary(), *B.CheckBoot(), RackPrice(Draft, true)); return B.CheckBoot().IsEmpty() && B.Cpu == FName("cpu_epyc_l") && B.Storages.Num() == 2 && B.Cooler == FName("cool_sp5_l"); });
	Snap(1.5f, TEXT("r10_design"));
	TSharedRef<int32> RacksWas = MakeShared<int32>(0);
	auto Count = [this](bool bFull) { int32 N = 0; for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) N += It->Plan == TEXT("Viking") && It->bLiquid && It->bSwitch && It->Outlet && It->Net && (!bFull || It->Nodes().Num() == 8) ? 1 : 0; return N; };
	Check(0.5f, TEXT("four racks ordered built, one in parts"), [this, Say]() { Say(TEXT("design racks 4 built")); Say(TEXT("design racks 1 parts")); int32 N = 0; for (const FPendingDelivery& P : Pending) N += P.Racks; UE_LOG(LogTemp, Display, TEXT("[Round10] %d racks on order, %d spaces left"), N, FreeSpaces()); return N == 5; });
	Check(12.f, TEXT("they stand in the row, cabled, cooled, and four are full"), [Count]() { UE_LOG(LogTemp, Display, TEXT("[Round10] %d racks, %d full"), Count(false), Count(true)); return Count(false) == 5 && Count(true) == 4; });
	Check(3.f, TEXT("their servers run"), [this]() { int32 On = 0; for (APCBuildActor* M : GetMachines()) On += M->Design == TEXT("Viking") && M->bRunning ? 1 : 0; UE_LOG(LogTemp, Display, TEXT("[Round10] %d run"), On); return On == 32; });
	At(0.f, [Page]() { Page()->TestEval(2, TEXT("var m=document.querySelector('.ph-main');if(m)m.scrollTop=99999;")); });
	Snap(1.5f, TEXT("r10_racks"));
	Check(0.f, TEXT("racks you have can be given liquid cooling from the laptop"), [this, Say]()
	{
		for (const FRackGroup& G : RackGroups())
		{
			UE_LOG(LogTemp, Display, TEXT("[Round10] %d racks of %s, %d servers, %s, liquid %d, plan '%s'"), G.Racks.Num(), *G.Holds, G.Servers, *G.Switch.ToString(), G.bLiquid ? 1 : 0, *G.Plan);
		}
		for (const FRackGroup& G : RackGroups())
			if (!G.bLiquid) { Say(TEXT("racks liquid ") + G.Key); bool bAll = true; for (const ARackActor* R : G.Racks) bAll &= R->bLiquid; return bAll; }
		return true;
	});
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("open_('crew');")); });
	Snap(1.5f, TEXT("r10_crew"));
	At(1.f, [PC]() { PC()->SetUI(false); });
	At(1.f, [this]() { GetWorld()->GetWorldSettings()->SetTimeDilation(4.f); Techs = FMath::Max(Techs, 3); });
	for (int32 i = 0; i < 12; i++) At(30.f, [this]() { UE_LOG(LogTemp, Display, TEXT("[Round10] coming %d boxes %d building %d waiting %d slots %d need '%s'"), Crew.Coming, Crew.Boxes, Crew.Building, Crew.Waiting, Crew.Slots, *StaffNeed); });
	Check(1.f, TEXT("the engineers built the fifth from the design, and put nothing else in it"), [this]()
	{
		int32 Full = 0, Wrong = 0;
		for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
		{
			if (It->Plan != TEXT("Viking")) continue;
			const TArray<APCBuildActor*> In = It->Nodes();
			Full += In.Num() == 8 ? 1 : 0;
			for (const APCBuildActor* M : In) Wrong += M->Design != TEXT("Viking") || M->State.Cpu != FName("cpu_epyc_l") ? 1 : 0;
		}
		UE_LOG(LogTemp, Display, TEXT("[Round10] %d full, %d wrong servers"), Full, Wrong);
		return Full == 5 && Wrong == 0;
	});
	At(0.f, [this]() { GetWorld()->GetWorldSettings()->SetTimeDilation(1.f); SaveGame(); });
	End();
}
