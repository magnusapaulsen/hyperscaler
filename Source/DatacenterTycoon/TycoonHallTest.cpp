// -DtHall=<servers> -DtSave=<copy>: fills the datacenter with that many Rubin servers, then measures how fast it runs and how warm it gets.
#include "TycoonGame.h"
#include "TycoonCables.h"
#include "TycoonCrew.h"
#include "TycoonHall.h"
#include "TycoonHeat.h"
#include "TycoonPlayer.h"
#include "TycoonSound.h"
#include "TycoonProf.h"
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/UObjectIterator.h"
#include "HAL/IConsoleManager.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "UnrealClient.h"

TMap<FString, double> TyProf::Sum;

void ATycoonGameMode::SetupHallTest(int32 Want)
{
	TySfx::TestVolume = 0.001f;
	TSharedRef<float> Clock = MakeShared<float>(6.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto Cvar = [](const TCHAR* N, int32 V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V); };
	At(0.f, [this, Want, Cvar]()
	{
		Cvar(TEXT("r.VSync"), 0); Cvar(TEXT("t.MaxFPS"), 0);
		Cash = 1.0e10;
		ElecJobs[2] = MaxElecJobs(2);
		Pending.Reset();
		TArray<APCBuildActor*> Loose;
		int32 Have = 0;
		for (TActorIterator<APCBuildActor> It(GetWorld()); It; ++It) if (It->Rack) Have++;
		for (int32 i = 0; i < 128; i++) if (!InstallRack()) break;
		FServerDesign D;
		D.Gpu = FName("nv_rubin");
		const FBuildState S = D.Make();
		for (TActorIterator<ARackActor> R(GetWorld()); R; ++R)
		{
			if (Want <= 300) break;
			R->bSwitch = true; R->SwitchId = FName("net_switch_ib"); R->bLiquid = true;
			for (int32 Slot = R->FreeSlot(); Slot >= 0 && Have < Want; Slot = R->FreeSlot())
			{
				APCBuildActor* M = APCBuildActor::Spawn(GetWorld(), S.Case, R->GetActorLocation());
				M->State = S;
				M->bFinished = true; M->bOn = true; M->Patch = 3;
				EnsureName(M);
				M->Rebuild();
				AutoWorkload(M);
				R->Mount(M, Slot);
				Have++;
			}
			if (!R->Outlet) TyCable::Auto(this, *R, EPort::RackPower, R->Space);
			if (!R->Net) TyCable::Auto(this, *R, EPort::Fiber);
			R->Rebuild();
		}
		SyncCables();
		UE_LOG(LogTemp, Display, TEXT("[Hall] PASS %d servers in the racks"), Have);
	});
	struct FView { const TCHAR* Name; FVector Eye, At; };
	static const FView Views[] = {
		{TEXT("entrance"), FVector(-900, 0, 170), FVector(700, 0, 120)},
		{TEXT("row"), FVector(-640, -300, 170), FVector(600, -260, 110)},
		{TEXT("aisle"), FVector(-480, -900, 170), FVector(600, -900, 120)},
		{TEXT("docks"), FVector(900, 1800, 200), FVector(-600, 900, 100)},
	};
	struct FSum { double Ms = 0, G = 0, R = 0, Gpu = 0; int32 N = 0, Draws = 0; };
	TSharedRef<FSum> Sum = MakeShared<FSum>();
	if (FParse::Param(FCommandLine::Get(), TEXT("DtExp")))
	{
		// what costs the time: switch one thing off at a time
		At(3.f, [this]()
		{
			TestLook(Rooms[2].Origin + Views[3].Eye, Rooms[2].Origin + Views[3].At);
			TMap<FString, int32> N;
			TMap<FString, int32> Mesh;
			for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
			{
				if (It->GetWorld() != GetWorld() || !It->IsRegistered()) continue;
				N.FindOrAdd((It->GetOwner() ? It->GetOwner()->GetClass()->GetName() : FString(TEXT("-"))) + TEXT(" ") + It->GetClass()->GetName() + (It->IsVisible() ? TEXT("") : TEXT(" hidden")))++;
				if (const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(*It)) if (C->GetStaticMesh() && C->IsVisible()) Mesh.FindOrAdd(C->GetStaticMesh()->GetName() + FString::Printf(TEXT(" x%d slots, nanite %d"), C->GetNumMaterials(), C->GetStaticMesh()->HasValidNaniteData() ? 1 : 0))++;
			}
			N.ValueSort([](int32 A, int32 B) { return A > B; });
			Mesh.ValueSort([](int32 A, int32 B) { return A > B; });
			int32 k = 0;
			for (const auto& KV : N) if (k++ < 14) UE_LOG(LogTemp, Display, TEXT("[Hall] PASS  %6d %s"), KV.Value, *KV.Key);
			for (TObjectIterator<ULightComponent> It; It; ++It)
				if (It->GetWorld() == GetWorld() && It->IsRegistered() && It->IsVisible() && It->CastShadows)
					UE_LOG(LogTemp, Display, TEXT("[Hall] PASS  light %s of %s at %s, %.0f"), *It->GetClass()->GetName(), It->GetOwner() ? *It->GetOwner()->GetName() : TEXT("-"), *(It->GetComponentLocation() - Rooms[2].Origin).ToCompactString(), It->Intensity);
			k = 0;
			for (const auto& KV : Mesh) if (k++ < 25) UE_LOG(LogTemp, Display, TEXT("[Hall] PASS  mesh %6d %s"), KV.Value, *KV.Key);
		});
		struct FExp { const TCHAR* Name; const TCHAR* Cmd; const TCHAR* Back; };
		static const FExp Exps[] = {
			{TEXT("as it is"), TEXT(""), TEXT("")},
			{TEXT("no shadows"), TEXT("r.ShadowQuality 0"), TEXT("r.ShadowQuality 5")},
			{TEXT("no lumen gi"), TEXT("r.Lumen.DiffuseIndirect.Allow 0"), TEXT("r.Lumen.DiffuseIndirect.Allow 1")},
			{TEXT("no lumen at all"), TEXT("r.DynamicGlobalIlluminationMethod 0|r.ReflectionMethod 0"), TEXT("r.DynamicGlobalIlluminationMethod 1|r.ReflectionMethod 1")},
			{TEXT("no instanced"), TEXT("showflag.InstancedStaticMeshes 0"), TEXT("showflag.InstancedStaticMeshes 2")},
			{TEXT("no meshes"), TEXT("showflag.StaticMeshes 0"), TEXT("showflag.StaticMeshes 2")},
			{TEXT("no sun"), TEXT("showflag.DirectionalLights 0"), TEXT("showflag.DirectionalLights 2")},
			{TEXT("no rect"), TEXT("showflag.RectLights 0"), TEXT("showflag.RectLights 2")},
			{TEXT("no point"), TEXT("showflag.PointLights 0"), TEXT("showflag.PointLights 2")},
			{TEXT("no spot"), TEXT("showflag.SpotLights 0"), TEXT("showflag.SpotLights 2")},
			{TEXT("as it is"), TEXT(""), TEXT("")},
		};
		for (const FExp& E : Exps)
		{
			auto Run = [this](const TCHAR* All) { TArray<FString> L; FString(All).ParseIntoArray(L, TEXT("|")); for (const FString& C : L) GEngine->Exec(GetWorld(), *C); };
			At(1.f, [Run, E]() { Run(E.Cmd); });
			At(2.5f, [Sum]() { *Sum = FSum(); });
			for (int32 i = 0; i < 40; i++) At(0.04f, [Sum]() { Sum->Ms += FApp::GetDeltaTime() * 1000.0; Sum->R += FPlatformTime::ToMilliseconds(GRenderThreadTime); Sum->Draws = GNumDrawCallsRHI[0]; Sum->N++; });
			At(0.05f, [Sum, E, Run]()
			{
				const double N = FMath::Max(1, Sum->N);
				UE_LOG(LogTemp, Display, TEXT("[Hall] PASS %-16s %5.1f fps  frame %.1f  render %.1f  %d draws"), E.Name, 1000.0 / (Sum->Ms / N), Sum->Ms / N, Sum->R / N, Sum->Draws);
				Run(E.Back);
			});
		}
		At(1.f, []() { FPlatformMisc::RequestExit(false); });
		return;
	}
	for (const FView& V : Views)
	{
		At(3.f, [this, V]() { TestLook(Rooms[2].Origin + V.Eye, Rooms[2].Origin + V.At); });
		At(4.f, [Sum]() { *Sum = FSum(); TyProf::Sum.Reset(); });
		for (int32 i = 0; i < 60; i++)
			At(0.05f, [Sum]()
			{
				Sum->Ms += FApp::GetDeltaTime() * 1000.0;
				Sum->G += FPlatformTime::ToMilliseconds(GGameThreadTime);
				Sum->R += FPlatformTime::ToMilliseconds(GRenderThreadTime);
				Sum->Gpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
				Sum->Draws = GNumDrawCallsRHI[0];
				Sum->N++;
			});
		At(0.05f, [this, Sum, V]()
		{
			const double N = FMath::Max(1, Sum->N);
			UE_LOG(LogTemp, Display, TEXT("[Hall] PASS %-9s %5.1f fps  frame %.1f  game %.1f  render %.1f  gpu %.1f ms  %d draws"), V.Name, 1000.0 / (Sum->Ms / N), Sum->Ms / N, Sum->G / N, Sum->R / N, Sum->Gpu / N, Sum->Draws);
			TyProf::Sum.ValueSort([](double A, double B) { return A > B; });
			for (const auto& KV : TyProf::Sum) UE_LOG(LogTemp, Display, TEXT("[Hall] PASS      %-22s %7.2f ms a frame"), *KV.Key, KV.Value * 1000.0 / N);
			TestShot(FString::Printf(TEXT("hall_%s"), V.Name));
		});
	}
	At(60.f, [this]()
	{
		int32 On = 0, All = 0;
		for (APCBuildActor* M : GetMachines()) { All++; On += M->bRunning ? 1 : 0; }
		UE_LOG(LogTemp, Display, TEXT("[Hall] %s the hall stays cool: %.1f C, %.0f kW into the air, room for %.0f kW, %d of %d servers running, %.2f of %.2f MW"), HeatEarn > 0.999f && On > All * 9 / 10 ? TEXT("PASS") : TEXT("FAIL"),
			RoomTemp, CoolLoad / 1000.f, CoolCap / 1000.f, On, All, TotalWatts / 1.0e6f, Capacity() / 1.0e6f);
	});
	At(1.f, []() { FPlatformMisc::RequestExit(false); });
}
