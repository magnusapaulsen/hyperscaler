// -DtRound6: extension cords, the electrician limit, racks installing themselves and cabling a server by hand, with screenshots.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void ATycoonGameMode::SetupRound6Test()
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[Round6] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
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
	auto Cord = MakeShared<ACoolerActor*>(nullptr);
	auto M = MakeShared<APCBuildActor*>(nullptr);
	auto Rk = MakeShared<ARackActor*>(nullptr);
	auto N = MakeShared<APCBuildActor*>(nullptr);
	auto Aim = [this, PC, Rk](FVector Local)
	{
		APawn* P = PC()->GetPawn();
		PC()->SetViewTarget(P); TestCamActor = nullptr;
		const FTransform X = (*Rk)->GetActorTransform();
		FVector Feet = X.TransformPosition(FVector(0, 165, 0));
		Feet.Z = Rooms[2].Origin.Z + 92.f;
		P->SetActorLocation(Feet);
		FVector Eye = Feet + FVector(0, 0, 70);
		if (ATycoonCharacter* C = Cast<ATycoonCharacter>(P)) Eye = C->Camera->GetComponentLocation();
		PC()->SetControlRotation((X.TransformPosition(Local) - Eye).Rotation());
	};

	At(0.f, [this, Cord, M]()
	{
		Cash = 100000000;
		bBooted = true;
		*Cord = ACoolerActor::Spawn(GetWorld(), FName("power_strip"), FVector(10, -150, 0.5f), FRotator(0, 90, 0));
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(70, -110, 0.5f), FRotator(0, 90, 0));
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")}) B->TryInstall(FName(Id));
		B->TryBoot();
		EnsureName(B);
		B->Rebuild();
		B->bOn = true;
		B->WorkloadIdx = 0;
		*M = B;
		TyCable::Auto(this, *Cord, EPort::Power);
		TyCable::Auto(this, B, EPort::Power, (*Cord)->Strip);
		TyCable::Auto(this, B, EPort::Ethernet);
		SyncCables();
	});
	At(3.f, [this, Ok, Cord, M]()
	{
		ACoolerActor* C = *Cord;
		Ok(C && C->Strip && C->Outlet && !C->Outlet->bStrip, TEXT("an extension cord plugs into a wall outlet"));
		Ok((*M)->Outlet == C->Strip && (*M)->bRunning, TEXT("a PC plugged into it runs"));
		Ok(C->Outlet->Load > 10.f, TEXT("what it draws lands on the wall outlet"));
		TestLook(FVector(-70, -20, 120), FVector(30, -170, 20));
	});
	At(4.f, [this]() { TestShot(TEXT("T01_extension_cord")); });
	At(1.f, [this, Ok, Cord]()
	{
		(*Cord)->Outlet->bTripped = true;
	});
	At(2.5f, [Ok, Cord, M]()
	{
		Ok(!(*M)->bRunning, TEXT("when the wall outlet trips, the PC on the cord stops"));
		(*Cord)->Outlet->bTripped = false;
		(*Cord)->DropStrip();
	});
	At(2.f, [this, Ok, M]()
	{
		Ok(!(*M)->Outlet && !(*M)->bRunning, TEXT("picking the cord up unplugs what was in it"));
		ElecJobs[0] = 0;
		const bool A1 = BuyBreaker(), A2 = BuyBreaker(), A3 = BuyBreaker();
		Ok(A1 && A2 && !A3, TEXT("the electrician comes out twice and no more"));
		Upgrade();
	});
	At(2.f, [this]() { Upgrade(); });
	At(3.f, [this]() { SpawnDelivery({FName("rack_42"), FName("rack_42")}); });
	At(2.f, [this, Ok, Rk, N]()
	{
		TArray<ARackActor*> Rs;
		for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) Rs.Add(*It);
		Ok(Rs.Num() == 2 && Rs[0]->Space && Rs[1]->Space, TEXT("bought racks install themselves in rack spaces"));
		if (Rs.Num() < 2) return;
		Ok(FVector::Dist2D(Rs[0]->GetActorLocation(), Rs[1]->GetActorLocation()) < 150.f, TEXT("side by side"));
		ARackActor* R = Rs[0];
		*Rk = R;
		Ok(!R->Outlet && !R->Net, TEXT("with no cables in them yet"));
		R->bSwitch = true;
		TyCable::AutoAll(this, R);
		for (int32 i = 0; i < 6; i++)
		{
			APCBuildActor* S = APCBuildActor::Spawn(GetWorld(), FName("case_node"), R->GetActorLocation() + FVector(0, 0, 500));
			for (const TCHAR* Id : {TEXT("mb_server"), TEXT("cpu_epyc"), TEXT("cool_sp5"), TEXT("ram_ddr5_64"), TEXT("sto_6"), TEXT("nv_h100"), TEXT("psu_srv")}) S->TryInstall(FName(Id));
			S->TryBoot();
			EnsureName(S);
			S->Rebuild();
			AutoWorkload(S);
			S->Patch = i < 5 ? 3 : 0;
			S->bOn = i < 4;
			R->Mount(S, i);
			if (i == 5) *N = S;
		}
		R->Rebuild();
	});
	At(3.f, [Ok, N, Aim]()
	{
		Ok(*N && !(*N)->Outlet && !(*N)->Net && !(*N)->bRunning, TEXT("a server that hasn't been cabled gets nothing"));
		Aim(FVector(0, 48, ARackActor::SlotZ(5) + 9));
	});
	Press(2.f, EKeys::E);
	At(1.f, [Ok, PC, Aim]()
	{
		Ok(PC()->PatchKind == 2, TEXT("E on the server puts its network cable in your hand"));
		Aim(FVector(-8, 44, ARackActor::SwitchZ + 2));
	});
	At(2.5f, [this]() { TestShot(TEXT("T02_cable_in_hand")); });
	Press(1.f, EKeys::E);
	At(1.f, [Ok, N, Aim]()
	{
		Ok((*N)->Patch == 2, TEXT("E at the switch plugs the network in"));
		Aim(FVector(0, 48, ARackActor::SlotZ(5) + 9));
	});
	Press(2.f, EKeys::E);
	At(1.f, [Ok, PC, Aim]()
	{
		Ok(PC()->PatchKind == 1, TEXT("then the power cable"));
		Aim(FVector(27, 46, ARackActor::SlotZ(5) + 12));
	});
	Press(2.f, EKeys::E);
	At(1.5f, [Ok, N, Aim]()
	{
		Ok((*N)->Patch == 3 && (*N)->Outlet && (*N)->Net && !(*N)->bRunning, TEXT("cabled up, and still off"));
		Aim(FVector(0, 48, ARackActor::SlotZ(5) + 9));
	});
	Press(2.f, EKeys::F);
	At(2.5f, [Ok, N]() { Ok((*N)->bOn && (*N)->bRunning, TEXT("its power switch turns it on")); });
	At(0.5f, [this, Rk]()
	{
		const FTransform X = (*Rk)->GetActorTransform();
		TestLook(X.TransformPosition(FVector(-75, 175, 135)), X.TransformPosition(FVector(0, 40, 105)));
	});
	At(4.f, [this]() { TestShot(TEXT("T03_rack_front")); });
	At(2.f, []() { FPlatformMisc::RequestExit(false); });
}
