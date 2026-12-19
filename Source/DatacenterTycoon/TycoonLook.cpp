// Benchmark and comparison screenshots for lighting and materials: run with -DtLook=<label>
#include "TycoonGame.h"
#include "TycoonPlayer.h"
#include "Misc/App.h"
#include "HAL/IConsoleManager.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

static bool GTyTextures = true;
bool TyLookTextures() { return GTyTextures; }

static void TyLookPushTextures(UWorld* W)
{
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Look.MPC_Look"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		W->GetParameterCollectionInstance(C)->SetScalarParameterValue(TEXT("Textured"), GTyTextures ? 1.f : 0.f);
}

void TyLookToggleTextures(UWorld* W)
{
	GTyTextures = !GTyTextures;
	TyLookPushTextures(W);
}

namespace TyLook
{
	static void Set(const TCHAR* Name, float V)
	{
		if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(Name)) C->Set(V, ECVF_SetByConsole);
	}

	struct FStats
	{
		double Sum = 0;
		int32 N = 0;
		bool bOn = false;
	};
	static FStats Stats;
}

void ATycoonGameMode::ApplyLook()
{
	UWorld* W = GetWorld();
	if (!LookVolume)
	{
		LookVolume = W->SpawnActor<APostProcessVolume>();
		LookVolume->bUnbound = true;
		LookVolume->Priority = 10.f;
	}
	const bool b = bCheapLight;
	TyLook::Set(TEXT("r.DynamicGlobalIlluminationMethod"), b ? 0 : 1);
	TyLook::Set(TEXT("r.ReflectionMethod"), b ? 2 : 1);
	TyLook::Set(TEXT("r.Shadow.Virtual.Enable"), b ? 0 : 1);
	TyLook::Set(TEXT("r.Shadow.MaxResolution"), b ? 1024 : 2048);
	FPostProcessSettings& P = LookVolume->Settings;
	P.bOverride_DynamicGlobalIlluminationMethod = true;
	P.DynamicGlobalIlluminationMethod = b ? EDynamicGlobalIlluminationMethod::None : EDynamicGlobalIlluminationMethod::Lumen;
	P.bOverride_ReflectionMethod = true;
	P.ReflectionMethod = b ? EReflectionMethod::ScreenSpace : EReflectionMethod::Lumen;
	P.bOverride_BloomIntensity = true;
	P.BloomIntensity = b ? 0.12f : 0.35f;
	// without bounced light, a flat fill stands in for it and ambient occlusion puts the corners back
	static const float Fill[3] = {0.55f, 0.6f, 0.75f};
	float FillMul = 1.f;
	FParse::Value(FCommandLine::Get(), TEXT("DtFill="), FillMul);
	P.bOverride_AmbientCubemapIntensity = true;
	P.AmbientCubemapIntensity = b ? Fill[FMath::Clamp(Stage, 0, 2)] * FillMul : 0.f;
	P.AmbientCubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube"));
	P.bOverride_AmbientCubemapTint = true;
	P.AmbientCubemapTint = Stage == 0 ? FLinearColor(1.f, 0.95f, 0.88f) : FLinearColor::White;
	P.bOverride_AmbientOcclusionIntensity = true;
	P.AmbientOcclusionIntensity = b ? 0.75f : 0.5f;
	P.bOverride_AmbientOcclusionRadius = true;
	P.AmbientOcclusionRadius = 90.f;
	TyLookPushTextures(W);
}

void ATycoonGameMode::TickLookTest(float DT)
{
	if (TyLook::Stats.bOn) { TyLook::Stats.Sum += FApp::GetDeltaTime(); TyLook::Stats.N++; }
}

void ATycoonGameMode::SetupLookTest(const FString& Label)
{
	float T = 2.f;
	auto At = [this, &T](float Wait, TFunction<void()> F) { T += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(T, F)); };
	struct FView { int32 Room; const TCHAR* Name; FVector Eye; FVector At; };
	static const FView Views[] = {
		{0, TEXT("garage"), FVector(-40, -130, 175), FVector(120, 300, 120)},
		{0, TEXT("garage2"), FVector(-40, -40, 165), FVector(350, -120, 110)},
		{1, TEXT("warehouse"), FVector(120, 320, 260), FVector(-1000, -120, 180)},
		{2, TEXT("datacenter"), FVector(-900, 0, 170), FVector(700, 0, 120)},
		{0, TEXT("parts"), FVector(15, -15, 105), FVector(15, 95, 5)},
		{0, TEXT("case"), FVector(-150, -38, 62), FVector(-150, 50, 22)},
		{0, TEXT("casefull"), FVector(-214, -38, 62), FVector(-214, 50, 22)},
		{0, TEXT("tires"), FVector(-160, 95, 135), FVector(-300, 230, 30)},
		{0, TEXT("gpus"), FVector(30, -5, 125), FVector(30, 85, 0)},
		{2, TEXT("server"), FVector(-900, -75, 72), FVector(-900, 40, 8)},
	};
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("DtViews="), Only, false);
	int32 Cheap = 1;
	FParse::Value(FCommandLine::Get(), TEXT("DtCheap="), Cheap);
	bCheapLight = Cheap != 0;
	int32 Tex = 1;
	FParse::Value(FCommandLine::Get(), TEXT("DtTex="), Tex);
	GTyTextures = Tex != 0;
	At(0.f, []() { TyLook::Set(TEXT("r.VSync"), 0); TyLook::Set(TEXT("t.MaxFPS"), 0); });
	for (int32 v = 0; v < UE_ARRAY_COUNT(Views); v++)
	{
		if (!Only.IsEmpty() && !Only.Contains(Views[v].Name)) continue;
		At(1.f, [this, v]()
		{
			if (!Rooms[Views[v].Room].bBuilt) BuildRoom(Views[v].Room);
			if (FString(Views[v].Name) == TEXT("case"))
			{
				const FVector O = Rooms[0].Origin;
				APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O + FVector(-150, 50, 0.5f), FRotator(0, 180, 0));
				APCBuildActor* Full = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O + FVector(-214, 50, 0.5f), FRotator(0, 180, 0));
				for (const TCHAR* Id : {TEXT("mb_b450"), TEXT("cpu_r5_5600"), TEXT("cool_212"), TEXT("ram_ddr4_16"), TEXT("sto_1"), TEXT("nv_rtx3060"), TEXT("psu_750")})
					Full->TryInstall(FName(Id));
			}
			if (FString(Views[v].Name) == TEXT("gpus"))
			{
				const TCHAR* Ids[] = {TEXT("nv_gtx1660s"), TEXT("amd_rx580"), TEXT("nv_rtx3060"), TEXT("intel_b580"), TEXT("nv_rtx3070"), TEXT("amd_rx6800xt"),
					TEXT("nv_rtx3090"), TEXT("nv_rtx4090"), TEXT("nv_l40s"), TEXT("nv_h100"), TEXT("amd_mi300x"), TEXT("intel_gaudi3")};
				for (int32 i = 0; i < 12; i++)
					APartActor::Spawn(GetWorld(), FName(Ids[i]), Rooms[0].Origin + FVector(30 + (i % 4 - 1.5f) * 40, 120 - (i / 4) * 32, 0.5f));
			}
			if (FString(Views[v].Name) == TEXT("server"))
				APartActor::Spawn(GetWorld(), FName("case_node"), Rooms[2].Origin + FVector(-900, 40, 0.5f))->SetActorRotation(FRotator(0, 180, 0));
			if (FString(Views[v].Name) == TEXT("parts"))
			{
				const FVector O = Rooms[0].Origin;
				APCBuildActor::Spawn(GetWorld(), FName("case_mid"), O + FVector(95, 95, 0.5f), FRotator(0, 200, 0));
				float X = -55.f;
				for (const TCHAR* Id : {TEXT("nv_rtx3060"), TEXT("psu_750"), TEXT("mb_b450")})
				{
					APartActor::Spawn(GetWorld(), FName(Id), O + FVector(X, 90, 0.5f));
					X += 44.f;
				}
			}
			Stage = Views[v].Room;
			ApplyExposure();
			ApplyLook();
			TestLook(Rooms[Stage].Origin + Views[v].Eye, Rooms[Stage].Origin + Views[v].At);
		});
		At(12.f, []() { TyLook::Stats = TyLook::FStats(); TyLook::Stats.bOn = true; });
		At(8.f, [v, Label]()
		{
			TyLook::Stats.bOn = false;
			const double Ms = TyLook::Stats.Sum / FMath::Max(1, TyLook::Stats.N) * 1000.0;
			UE_LOG(LogTemp, Display, TEXT("[Look] %s  %-10s  %6.2f ms  %5.0f fps"), *Label, Views[v].Name, Ms, 1000.0 / Ms);
		});
		At(0.5f, [this, v, Label]() { TestShot(FString::Printf(TEXT("look_%s_%s"), *Label, Views[v].Name)); });
		At(2.f, []() {});
	}
	At(1.f, []() { FPlatformMisc::RequestExit(false); });
}
