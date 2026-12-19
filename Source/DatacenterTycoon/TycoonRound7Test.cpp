// -DtRound7: cable boxes, parts that matter, and close-ups of the inside of a PC and the shelf.
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "TycoonLayout.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void ATycoonGameMode::SetupRound7Test()
{
	auto T = MakeShared<float>(3.f);
	auto At = [this, T](float Wait, TFunction<void()> F) { *T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*T, F)); };
	auto Ok = [](bool b, const FString& What) { UE_LOG(LogTemp, Display, TEXT("[Round7] %s: %s"), b ? TEXT("PASS") : TEXT("FAIL"), *What); };
	auto M = MakeShared<APCBuildActor*>(nullptr);
	At(0.f, [this, Ok, M]()
	{
		auto Rate = [this](const TCHAR* Cpu, const TCHAR* Cool, const TCHAR* Ram, const TCHAR* Disk, int32 Job)
		{
			FBuildState B;
			B.Case = FName("case_mid");
			for (const TCHAR* Id : {TEXT("mb_b450"), Cpu, Cool, Ram, Disk, TEXT("nv_rtx3090"), TEXT("psu_750")}) B.Install(*FCatalog::Find(FName(Id)));
			const int32 Was = Stage; Stage = 2;
			float W = 0.f; const float R = EvalWorkload(B.Stats(), Job, W);
			Stage = Was;
			return R;
		};
		const float Base = Rate(TEXT("cpu_r5_5600"), TEXT("cool_stock"), TEXT("ram_ddr4_32"), TEXT("sto_4"), 1);
		Ok(Rate(TEXT("cpu_r5_5600"), TEXT("cool_aio360"), TEXT("ram_ddr4_32"), TEXT("sto_4"), 1) > Base * 1.03f, TEXT("an AIO renders faster than the stock cooler"));
		Ok(Rate(TEXT("cpu_r9_5950x"), TEXT("cool_aio360"), TEXT("ram_ddr4_32"), TEXT("sto_4"), 1) > Base * 1.2f, TEXT("a big processor renders a good deal faster"));
		Ok(Rate(TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_32"), TEXT("sto_1"), 3) < Rate(TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_32"), TEXT("sto_4"), 3) * 0.9f, TEXT("AI rental earns less off a hard drive"));
		Ok(Rate(TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_4"), 3) < Rate(TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_64"), TEXT("sto_4"), 3), TEXT("and more with more memory"));
		Ok(FMath::IsNearlyEqual(Rate(TEXT("cpu_r5_3600"), TEXT("cool_stock"), TEXT("ram_ddr4_8"), TEXT("sto_2"), 2), Rate(TEXT("cpu_r9_5950x"), TEXT("cool_aio360"), TEXT("ram_ddr4_64"), TEXT("sto_4"), 2)), TEXT("mining doesn't care about any of it"));
		Ok(FCatalog::Find(FName("cool_aio360"))->Stage == 0, TEXT("the AIO is sold in the garage"));
		for (const TCHAR* Id : {TEXT("cable_power_3"), TEXT("cable_power_3"), TEXT("cable_power_5"), TEXT("cable_power_10"), TEXT("cable_net_3"), TEXT("cable_net_5"), TEXT("cable_net_5"), TEXT("cable_net_30")})
		{
			APartActor* P = APartActor::Spawn(GetWorld(), FName(Id), FVector(0, 0, 900));
			FTransform Home;
			if (TyLayout::PutAway(GetWorld(), CurRoom(), P, Home)) P->SetActorTransform(Home);
		}
		for (const FLevel& L : CurRoom().Levels)
			if (L.Bins > 0)
			{
				const float BW = L.Len / L.Bins;
				APartActor* A = TyLayout::CableAt(GetWorld(), CurRoom(), L.A + L.Dir * (BW * 0.5f) + L.Out * (L.Depth * 0.5f - 1.f) + FVector(0, 0, 6));
				Ok(A && A->PartId == FName("cable_power_3"), TEXT("looking at the front of the first box gives a 3 m power cable"));
				A = TyLayout::CableAt(GetWorld(), CurRoom(), L.A + L.Dir * (BW * 5.5f) + L.Out * (L.Depth * 0.5f - 1.f) + FVector(0, 0, 6));
				Ok(A && A->PartId == FName("cable_net_5"), TEXT("and the sixth gives a 5 m internet cable"));
				A = TyLayout::CableAt(GetWorld(), CurRoom(), L.A + L.Dir * (BW * 6.5f) + L.Out * (L.Depth * 0.5f - 1.f) + FVector(0, 0, 6));
				Ok(!A, TEXT("an empty box gives nothing"));
				const FVector Mid = L.A + L.Dir * L.Len * 0.5f;
				TestLook(Mid + L.Out * 185.f + FVector(0, 0, 55), Mid + FVector(0, 0, 5));
				break;
			}
	});
	At(5.f, [this]() { TestShot(TEXT("U01_cable_boxes")); });
	At(1.5f, [this, M]()
	{
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(40, -60, 90.f), FRotator::ZeroRotator);
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_aio360"), TEXT("ram_ddr4_16"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx3060"), TEXT("psu_750")}) B->TryInstall(FName(Id));
		B->Rebuild();
		*M = B;
		const FTransform X = B->GetActorTransform();
		TestLook(X.TransformPosition(FVector(8, 68, 36)), X.TransformPosition(FVector(-3, 0, 24)));
	});
	At(4.f, [this]() { TestShot(TEXT("U02_inside_aio")); });
	At(1.5f, [this, M]()
	{
		(*M)->Destroy();
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), FVector(40, -60, 90.f), FRotator::ZeroRotator);
		for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_2"), TEXT("nv_rtx5090"), TEXT("psu_1600")}) B->TryInstall(FName(Id));
		B->Rebuild();
	});
	At(4.f, [this]() { TestShot(TEXT("U03_inside_air")); });
	At(2.f, []() { FPlatformMisc::RequestExit(false); });
}
