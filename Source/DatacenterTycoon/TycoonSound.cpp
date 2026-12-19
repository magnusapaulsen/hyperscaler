#include "TycoonSound.h"
#include "TycoonGame.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace TySfx
{
	float TestVolume = 1.f;
	float Volume = 1.f;
	static bool bMuted = false;
	static TMap<FString, int32> Counts;
	static TMap<FString, uint64> Wanted;
	static TMap<FString, TWeakObjectPtr<UAudioComponent>> Loops;
	static TMap<TWeakObjectPtr<APCBuildActor>, TWeakObjectPtr<UAudioComponent>> Fans;

	static USoundWave* Load(const TCHAR* Name)
	{
		USoundWave* S = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
		if (!S) UE_LOG(LogTemp, Warning, TEXT("[Sfx] missing %s"), Name);
		return S;
	}

	static float Master() { return bMuted ? 0.f : TestVolume * TySfx::Volume; }

	void Play(const UWorld* W, const TCHAR* Name, float Vol, float PitchJitter)
	{
		USoundWave* S = W ? Load(Name) : nullptr;
		if (!S) return;
		Counts.FindOrAdd(Name)++;
		if (Master() <= 0.f) return;
		UGameplayStatics::PlaySound2D(W, S, Vol * Master(), 1.f + FMath::FRandRange(-PitchJitter, PitchJitter));
	}

	void Sustain(const TCHAR* Name) { Wanted.Add(Name, GFrameCounter); }

	void Tick(ATycoonGameMode* GM)
	{
		UWorld* W = GM->GetWorld();
		for (const auto& It : Wanted)
		{
			TWeakObjectPtr<UAudioComponent>& C = Loops.FindOrAdd(It.Key);
			const bool bOn = GFrameCounter - It.Value < 3 && Master() > 0.f;
			if (bOn && !C.IsValid())
			{
				if (USoundWave* S = Load(*It.Key)) { C = UGameplayStatics::SpawnSound2D(W, S, 0.7f * Master()); Counts.FindOrAdd(It.Key)++; }
			}
			else if (!bOn && C.IsValid()) { C->FadeOut(0.12f, 0.f); C.Reset(); }
		}

		// every running machine hums, louder as you walk up to it
		for (auto It = Fans.CreateIterator(); It; ++It)
		{
			APCBuildActor* M = It.Key().Get();
			const bool bKeep = M && M->IsLive() && !M->GetAttachParentActor() && Master() > 0.f;
			if (bKeep && It.Value().IsValid()) continue;
			if (It.Value().IsValid()) It.Value()->FadeOut(0.6f, 0.f);
			It.RemoveCurrent();
		}
		static TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<UAudioComponent>> Coolers;
		for (auto It = Coolers.CreateIterator(); It; ++It)
		{
			const ATycoonProp* U = Cast<ATycoonProp>(It.Key().Get());
			if (U && U->OutletId < GM->CrahOn && GM->Stage == 2 && Master() > 0.f && It.Value().IsValid()) continue;
			if (It.Value().IsValid()) It.Value()->FadeOut(0.6f, 0.f);
			It.RemoveCurrent();
		}
		if (GM->Stage == 2 && Master() > 0.f)
			for (TActorIterator<ATycoonProp> It(W); It; ++It)
			{
				if (It->Type != EPropType::Crah || It->OutletId >= GM->CrahOn || Coolers.Contains(*It)) continue;
				USoundWave* S = Load(TEXT("fan"));
				if (!S) break;
				UAudioComponent* C = UGameplayStatics::SpawnSoundAttached(S, It->GetRootComponent(), NAME_None, FVector::ZeroVector,
					EAttachLocation::KeepRelativeOffset, true, 0.8f * Master(), 0.72f);
				if (!C) continue;
				C->bOverrideAttenuation = true;
				C->AttenuationOverrides.bAttenuate = true;
				C->AttenuationOverrides.bSpatialize = true;
				C->AttenuationOverrides.AttenuationShapeExtents = FVector(140.f);
				C->AttenuationOverrides.FalloffDistance = 1500.f;
				C->Stop();
				C->Play();
				Coolers.Add(*It, C);
			}
		if (Master() <= 0.f) return;
		for (APCBuildActor* M : GM->GetMachines())
		{
			if (!M->IsLive() || Fans.Contains(M) || Fans.Num() >= 12) continue;
			USoundWave* S = Load(TEXT("fan"));
			if (!S) return;
			UAudioComponent* C = UGameplayStatics::SpawnSoundAttached(S, M->GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, true, 0.5f * Master(), FMath::FRandRange(0.92f, 1.08f));
			if (!C) continue;
			C->bOverrideAttenuation = true;
			C->AttenuationOverrides.bAttenuate = true;
			C->AttenuationOverrides.bSpatialize = true;
			C->AttenuationOverrides.AttenuationShapeExtents = FVector(60.f);
			C->AttenuationOverrides.FalloffDistance = 650.f;
			C->Stop();
			C->Play();
			Fans.Add(M, C);
		}
	}

	void ToggleMute() { bMuted = !bMuted; }
	bool IsMuted() { return bMuted; }
	int32 Played(const TCHAR* Name) { return Counts.FindRef(Name); }
	int32 FanCount() { return Fans.Num(); }
}
