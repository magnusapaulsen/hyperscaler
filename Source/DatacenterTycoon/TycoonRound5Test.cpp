// -DtRound5: names, switching off on pickup, the cable box, prebuilt tiers and the power button, with screenshots.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonCables.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void ATycoonGameMode::SetupRound5Test()
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[Round5] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Make = [this](FVector Where)
	{
		APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), Where, FRotator(0, 180, 0));
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")}) M->TryInstall(FName(Id));
		M->TryBoot();
		EnsureName(M);
		M->Rebuild();
		return M;
	};
	auto A = MakeShared<APCBuildActor*>(nullptr);
	auto B = MakeShared<APCBuildActor*>(nullptr);
	auto C = MakeShared<APCBuildActor*>(nullptr);

	At(0.f, [this, Ok, Make, A, B, C]()
	{
		bBooted = true;
		*A = Make(FVector(40, 40, 0.5f));
		*B = Make(FVector(40, 140, 0.5f));
		Ok((*A)->Handle() == TEXT("pc1") && (*B)->Handle() == TEXT("pc2"), TEXT("the first two PCs are pc1 and pc2"));
		(*A)->OpenCase();
		(*A)->TryBoot();
		EnsureName(*A);
		Ok((*A)->Handle() == TEXT("pc1"), TEXT("opening pc1 and finishing it again leaves it pc1"));
		(*A)->OpenCase();
		*C = Make(FVector(-60, 140, 0.5f));
		Ok((*C)->Handle() == TEXT("pc1"), TEXT("a new PC takes the lowest free name"));
		(*A)->TryBoot();
		EnsureName(*A);
		Ok((*A)->Handle() == TEXT("pc3"), TEXT("a PC whose name was taken meanwhile gets the next free one"));
		(*B)->Destroy();
		(*C)->Destroy();
		Ok(!(*A)->FindComponentByClass<UPointLightComponent>(), TEXT("no light inside a finished PC"));

		const auto& Tiers = PrebuiltTiers();
		bool bAll = Tiers.Num() == 3;
		for (const auto& Tier : Tiers) bAll &= Tier.State.CheckBoot().IsEmpty() && Tier.Price > DesignPrice(Tier.State);
		Ok(bAll, TEXT("three prebuilts, all of them work and cost more than their parts"));
		for (const auto& Tier : Tiers) UE_LOG(LogTemp, Display, TEXT("[Round5] %s: %s  parts %d  price %d  %.0fW"), Tier.Name, *Tier.State.Summary(), DesignPrice(Tier.State), Tier.Price, Tier.State.Stats().Watts);
		Ok(Tiers[2].State.Gpus.Num() == 2 && Tiers[0].State.Cpu == FName("cpu_ath3000") && Tiers[1].State.Gpus.Contains(FName("amd_rx580")), TEXT("3000G, RX 580 and twin 5090"));
		bBooted = false;
		Ok(!BuyPrebuilt(0), TEXT("no prebuilts before you have built a PC"));
		bBooted = true;
		Ok(2 * FCatalog::Find(FName("ram_ddr4_8"))->Price < FCatalog::Find(FName("ram_ddr4_16"))->Price, TEXT("two 8GB sticks cost less than one 16GB"));
		TyCable::Auto(this, *A, EPort::Power);
		TyCable::Auto(this, *A, EPort::Ethernet);
		SyncCables();
		(*A)->bOn = true;
		(*A)->WorkloadIdx = 0;
	});
	At(2.5f, [this, Ok, PC, A]()
	{
		Ok((*A)->bRunning, TEXT("plugged in and switched on, it runs"));
		Unplug(*A);
		PC()->HoldActor(*A);
		Ok(!(*A)->bOn, TEXT("picking it up switches it off"));
		int32 Boxed = 0, All = 0;
		for (TActorIterator<APartActor> It(GetWorld()); It; ++It)
			if (const FPartDef* D = FCatalog::Find(It->PartId))
				if (D->Cat == EPartCat::Cable && !It->IsActorBeingDestroyed()) { All++; if (It->GetActorLocation().Z > 140.f && It->GetActorLocation().Y > 240.f) Boxed++; }
		Ok(All == 2 && Boxed == 2, FString::Printf(TEXT("both its cables went into the cable box (%d of %d)"), Boxed, All));
	});
	At(1.f, [this, PC, A]()
	{
		PC()->ReleaseHeld();
		PlaceMachineAt(*A, FVector(40, 40, 0.5f), FRotator(0, 180, 0));
		TyCable::Auto(this, *A, EPort::Power);
		TyCable::Auto(this, *A, EPort::Ethernet);
		SyncCables();
	});
	At(2.5f, [this, Ok, A]()
	{
		Ok((*A)->Outlet && (*A)->Net && !(*A)->bRunning, TEXT("plugged back in, it stays off until you press its button"));
		const FVector P = (*A)->PowerButton();
		TestLook(P + FVector(-32, 17, 14), P + FVector(0, 0, -5));
	});
	At(4.f, [this]() { TestShot(TEXT("S01_button_off")); });
	At(1.f, [A]() { (*A)->bOn = true; });
	At(3.f, [this]() { TestShot(TEXT("S02_button_on")); });
	At(1.f, [this]()
	{
		for (int32 i = 0; i < 9; i++)
		{
			static const TCHAR* Ids[] = {TEXT("cable_power_3"), TEXT("cable_power_5"), TEXT("cable_net_5"), TEXT("cable_power_3"), TEXT("cable_net_10"), TEXT("cable_power_10"), TEXT("cable_net_3"), TEXT("cable_power_30"), TEXT("cable_net_30")};
			APartActor* P = APartActor::Spawn(GetWorld(), FName(Ids[i]), FVector(0, 0, 900));
			AActor* Holder = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(0, 0, 5000));
			ACableActor::Spawn(GetWorld(), P->PartId, Holder);
			P->Destroy();
			TyCable::Disconnect(GetWorld(), Holder, true);
			Holder->Destroy();
		}
		TestLook(FVector(150, 120, 195), FVector(150, 275, 150));
	});
	At(4.f, [this]() { TestShot(TEXT("S03_cable_box")); });
	At(2.f, []() { FPlatformMisc::RequestExit(false); });
}
