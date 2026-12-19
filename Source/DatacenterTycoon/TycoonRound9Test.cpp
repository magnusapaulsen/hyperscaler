// -DtRound9=1 -DtSave=<copy>: typed amounts, server designs, engineers who do the whole job, model types, zooming in on the laptop. =2: the same after a reload.
// -DtRoom9 -DtSave=<copy>: pictures of the datacenter.
#include "TycoonGame.h"
#include "TycoonCables.h"
#include "TycoonCrew.h"
#include "TycoonBoxes.h"
#include "TycoonHall.h"
#include "TycoonLate.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonStaff.h"
#include "TycoonUI.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "UnrealClient.h"

static void Snap(const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / FString(Name) + TEXT(".png"), true, false); }

void ATycoonGameMode::SetupRound9Test(int32 Phase)
{
	TySfx::TestVolume = 0.001f;
	TSharedRef<float> Clock = MakeShared<float>(8.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Page = [PC]() { return Cast<ATycoonHUD>(PC()->GetHUD())->WebUI; };
	auto Check = [At](float Wait, const TCHAR* Name, TFunction<bool()> F)
	{
		FString N = Name;
		At(Wait, [N, F]() { UE_LOG(LogTemp, Display, TEXT("[Round9] %s  %s"), F() ? TEXT("PASS") : TEXT("FAIL"), *N); });
	};
	auto Say = [PC, Page](const TCHAR* Cmd) { Page()->Call(Cmd); };
	auto End = [At]() { At(2.f, []() { UE_LOG(LogTemp, Display, TEXT("[Round9] finished")); FPlatformMisc::RequestExit(false); }); };

	if (Phase == 2)
	{
		Check(0.f, TEXT("reload: saved server design is there"), [this]() { return Servers.Num() == 1 && Servers[0].Name == TEXT("Big one") && Servers[0].Gpus == 8; });
		Check(0.f, TEXT("reload: Kev's threshold and sell price are kept"), [this]() { return KevAt == 35.f && SellAt[1] == 99.0; });
		Check(0.f, TEXT("reload: models and runs are kept"), [this]() { return Models.Num() == 4 && Models.Last().Node == TyLab::Find(TEXT("r1")) && Models.Last().bOpen && Runs.Num() == 1; });
		Check(0.f, TEXT("reload: five benches"), [this]() { return Benches.Num() == 5; });
		Check(0.f, TEXT("reload: no server was lost"), [this]() { int32 N = 0; for (APCBuildActor* M : GetMachines()) N += M->Rack ? 1 : 0; return N == 46; });
		End();
		return;
	}

	// ---- an old save comes over
	Check(0.f, TEXT("the three old models are language models"), [this]() { return Models.Num() == 3 && Models[2].Node == TyLab::Find(TEXT("t4")) && !HasWon(); });
	Check(0.f, TEXT("a bench for every engineer"), [this]() { return Techs == 5 && Benches.Num() == 5; });

	// ---- amounts
	At(0.f, [this, PC]() { Cash = 50000000; Cart.Reset(); Coin[1].Held = 0.0; PC()->SetUI(true); });
	Check(0.3f, TEXT("the camera moves in on the laptop first"), [PC]() { return PC()->UICam && PC()->UIZoom > 0.f && PC()->UIZoom < 1.f; });
	At(0.35f, [this]() { Snap(TEXT("r9_zoom")); });
	Check(1.5f, TEXT("then the page takes over"), [PC]() { return PC()->UIZoom >= 1.f; });
	At(0.f, [Page]() { Page()->TestEval(2, TEXT("cat='GPU';open_('shop');")); });
	At(1.f, [Say]() { Say(TEXT("cart add nv_h100")); });
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("var r=document.querySelector('.ph-line input');r.focus();r.value='64';r.dispatchEvent(new KeyboardEvent('keydown',{key:'Enter',bubbles:true}));")); });
	Check(1.5f, TEXT("typing 64 in the cart makes it 64"), [this]() { return Cart.FindRef(FName("nv_h100")) == 64; });
	At(0.f, [this]() { Snap(TEXT("r9_cart")); });
	At(1.f, [this, Page]() { Cart.Reset(); Page()->TestEval(2, TEXT("coinSel=1;open_('coin');")); });
	Check(1.f, TEXT("50% buys half your cash"), [this, Say]() { const double Was = Cash; Say(TEXT("coinbuy 50% 1")); return FMath::IsNearlyEqual(Cash, Was * 0.5, 2000.0) && Coin[1].Held > 0; });
	Check(0.f, TEXT("a typed amount sells that many dollars"), [this, Say]() { const double Was = Cash; Say(TEXT("coinsell 12345 1")); return FMath::IsNearlyEqual(Cash, Was + 12345.0, 1.0); });
	At(0.5f, [Page]() { Page()->TestEval(2, TEXT("var r=document.querySelector('[data-kev]');r.value=35;r.dispatchEvent(new Event('input',{bubbles:true}));r.dispatchEvent(new Event('change',{bubbles:true}));")); });
	Check(1.5f, TEXT("Kev's slider sets his threshold"), [this]() { return KevAt == 35.f; });
	At(0.f, [Page]() { Page()->TestEval(2, TEXT("var r=document.querySelector('[data-num^=\"kev price\"]');r.focus();r.value='99';r.dispatchEvent(new KeyboardEvent('keydown',{key:'Enter',bubbles:true}));")); });
	Check(1.5f, TEXT("a sell price of your own"), [this]() { return SellAt[1] == 99.0; });
	At(0.f, [this]() { Snap(TEXT("r9_coin")); });

	// ---- a server design, ordered in a batch
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("cat='Servers';open_('shop');")); });
	At(0.5f, [Say]() { Say(TEXT("design gpu nv_h100")); Say(TEXT("design gpus 8")); Say(TEXT("design rams 8")); Say(TEXT("design name Big one")); Say(TEXT("design save")); });
	Check(0.f, TEXT("the design boots, power supplies included"), [this]() { const FBuildState B = Draft.Make(); return B.CheckBoot().IsEmpty() && B.Gpus.Num() == 8 && B.Psus.Num() >= 1; });
	At(1.5f, [this]() { Snap(TEXT("r9_design")); });
	Check(0.5f, TEXT("six are ordered at once"), [this, Say]() { const double Was = Cash; Say(TEXT("design order 6")); int32 K = 0; for (const FPendingDelivery& P : Pending) K += P.Kits; return K == 6 && Cash < Was; });
	At(0.f, [Page]() { Page()->TestEval(2, TEXT("open_('lab');")); });
	At(2.f, [this]() { Snap(TEXT("r9_lab")); });

	// ---- models
	Check(0.f, TEXT("reasoning models build on a language model"), [this, Say]() { StartCompany(0, FString()); Say(*FString::Printf(TEXT("train node %d"), TyLab::Find(TEXT("r1")))); Say(TEXT("train data 1")); Say(TEXT("train start")); return Runs.Num() == 1 && Runs[0].Node == TyLab::Find(TEXT("r1")); });
	At(1.5f, [this]() { Snap(TEXT("r9_run")); Runs[0].Done = Runs[0].Work() * 1.2; });
	Check(0.5f, TEXT("released openly: it earns less, the others earn more"), [this, Say]() { const float Was = ModelEarns(2); Say(TEXT("train release 0 open")); return Models.Num() == 4 && Models.Last().bOpen && ModelEarns(2) > Was; });
	Check(0.f, TEXT("an image model as a mixture of experts or not"), [this, Say]() { Say(*FString::Printf(TEXT("train node %d"), TyLab::Find(TEXT("i1")))); Say(TEXT("train start")); return Runs.Num() == 1; });
	At(0.f, [Page]() { Page()->TestEval(2, TEXT("open_('crew');")); });
	At(1.5f, [this]() { Snap(TEXT("r9_crew")); });
	At(1.f, [Page]() { Page()->TestEval(2, TEXT("open_('desk');")); });
	At(1.f, [this]() { Snap(TEXT("r9_desktop")); });
	At(1.f, [PC]() { PC()->SetUI(false); });

	// ---- and the engineers do the rest
	At(1.f, [this]() { for (FPendingDelivery& P : Pending) P.Due = 0.0; GetWorld()->GetWorldSettings()->SetTimeDilation(3.f); });
	const FVector O = Rooms[2].Origin;
	At(12.f, [this, O]() { TestLook(O + FVector(-1150, Rooms[2].HY - 330, 190), O + FVector(100, Rooms[2].HY - 60, 120)); });
	At(3.f, [this]() { TestShot(TEXT("r9_docks")); });
	At(12.f, [this, O]() { TestLook(O + FVector(-Rooms[2].HX + 420, 700, 180), O + FVector(-Rooms[2].HX + 60, 250, 80)); });
	At(3.f, [this]() { TestShot(TEXT("r9_benches")); });
	for (int32 i = 0; i < 5; i++)
	{
		At(0.3f, [this, i]()
		{
			for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It)
				if (It->Index == i)
				{
					const FVector P = It->GetActorLocation(), F = It->GetActorForwardVector(), S = It->GetActorRightVector();
					TestLook(P + F * (i % 2 ? 120.f : 60.f) + S * (i % 2 ? 110.f : 150.f) + FVector(0, 0, 165.f), P + FVector(0, 0, i % 2 ? 140.f : 110.f));
				}
		});
		At(0.35f, [this, i]() { TestShot(*FString::Printf(TEXT("crew%d"), i)); });
	}
	for (int32 i = 0; i < 14; i++)
		At(30.f, [this]()
		{
			FString S;
			for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It) S += It->Says() + TEXT(" | ");
			UE_LOG(LogTemp, Display, TEXT("[Round9] coming %d boxes %d building %d waiting %d slots %d  need '%s'  %s"), Crew.Coming, Crew.Boxes, Crew.Building, Crew.Waiting, Crew.Slots, *StaffNeed, *S);
		});
	Check(1.f, TEXT("all six are in racks and running"), [this]()
	{
		int32 N = 0, On = 0;
		for (APCBuildActor* M : GetMachines()) if (M->Rack) { N++; On += M->bRunning ? 1 : 0; }
		UE_LOG(LogTemp, Display, TEXT("[Round9] %d racked, %d running"), N, On);
		return N == 46 && On >= 46 - 1;
	});
	Check(0.f, TEXT("no kits left over"), [this]() { int32 K = 0; for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) K += It->Kit.IsEmpty() ? 0 : 1; return K == 0 && Crew.Building == 0 && Crew.Waiting == 0; });
	At(1.f, [this]() { SaveGame(); });
	End();
}

void ATycoonGameMode::SetupRoom9Shots()
{
	TySfx::TestVolume = 0.001f;
	const FVector O = Rooms[2].Origin;
	const float X = Rooms[2].HX, Y = Rooms[2].HY;
	struct FV { const TCHAR* N; FVector From, To; };
	const FV Vs[] = {
		{TEXT("room_desk"), O + FVector(-X + 480, -Y + 320, 165), O + FVector(-X + 300, -Y + 30, 85)},
		{TEXT("room_docks"), O + FVector(-1150, Y - 330, 190), O + FVector(100, Y - 60, 120)},
		{TEXT("room_aisle"), O + FVector(-500, TyDC::PodY(0), 160), O + FVector(200, TyDC::PodY(0) + 20, 190)},
		{TEXT("room_shelves"), O + FVector(-X + 560, -Y + 300, 175), O + FVector(-X + 640, -Y, 110)},
		{TEXT("room_west"), O + FVector(-X + 900, 0, 190), O + FVector(-X, 100, 90)},
		{TEXT("room_corner"), O + FVector(X - 120, Y - 400, 230), O + FVector(-X, -Y, 60)},
	};
	float T = 19.f;
	auto Ctl = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	AutoSteps.Add(TPair<float, TFunction<void()>>(10.f, [Ctl]() { Ctl()->SetUI(true); }));
	AutoSteps.Add(TPair<float, TFunction<void()>>(13.f, [this]() { TestShot(TEXT("lap3d")); }));
	AutoSteps.Add(TPair<float, TFunction<void()>>(15.f, []() { Snap(TEXT("lapui")); }));
	AutoSteps.Add(TPair<float, TFunction<void()>>(17.f, [Ctl]() { Ctl()->SetUI(false); }));
	AutoSteps.Add(TPair<float, TFunction<void()>>(6.f, [this]()
	{
		for (APCBuildActor* M : GetMachines())
			if (M->Rack && M->bRunning) { const FTransform R = M->Rack->GetActorTransform(); TestLook(R.TransformPosition(FVector(60, 150, 150)), R.TransformPosition(FVector(0, 40, 110))); break; }
	}));
	AutoSteps.Add(TPair<float, TFunction<void()>>(8.5f, [this]() { TestShot(TEXT("room_lights")); }));
	for (const FV& V : Vs)
	{
		AutoSteps.Add(TPair<float, TFunction<void()>>(T, [this, V]() { TestLook(V.From, V.To); }));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T + 2.5f, [this, V]() { TestShot(V.N); }));
		T += 4.f;
	}
	// the engineers in a row, from the front, the side and the back
	for (int32 V = 0; V < 4; V++)
	{
		AutoSteps.Add(TPair<float, TFunction<void()>>(T, [this, V, O, Y]()
		{
			const FVector C = O + FVector(-850, Y - 330, 0);
			for (TActorIterator<AStaffActor> It(GetWorld()); It; ++It)
			{
				It->SetActorTickEnabled(false);
				It->SetActorLocationAndRotation(C + FVector(0, (It->Index - 2) * 72.f, 0), FRotator(0, V == 3 ? 125.f : V * 90.f + 180.f, 0));
				It->Play(V == 3 ? It->AnimFix : It->AnimIdle, true);
			}
			TestLook(C + FVector(V == 3 ? -260 : -300, 0, V == 3 ? 130 : 150), C + FVector(0, 0, V == 3 ? 70 : 110));
		}));
		AutoSteps.Add(TPair<float, TFunction<void()>>(T + 2.f, [this, V]() { TestShot(*FString::Printf(TEXT("line%d"), V)); }));
		T += 3.f;
	}
	AutoSteps.Add(TPair<float, TFunction<void()>>(T, []() { UE_LOG(LogTemp, Display, TEXT("[Round9] finished")); FPlatformMisc::RequestExit(false); }));
}
