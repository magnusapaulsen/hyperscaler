// HTML user interface (Data/UI), rendered with the engine's embedded Chromium.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TycoonUI.generated.h"

class SWebBrowser;
class SWidget;
class SBox;
class ATycoonPlayerController;
class ATycoonGameMode;

UCLASS()
class UTycoonUI : public UObject
{
	GENERATED_BODY()
public:
	void Init(ATycoonPlayerController* InPC);
	void Update();
	void Shutdown();
	bool IsReady() const { return bHudLoaded && bTrayLoaded && bLaptopLoaded && bMenuLoaded; }

	// Scripted tests: run JS in a page (0 hud, 1 tray, 2 laptop, 3 menu)
	void TestEval(int32 Which, const FString& JS);

	// Called from the pages as window.ue.game.call(cmd)
	UFUNCTION()
	void Call(const FString& Cmd);

private:
	TWeakObjectPtr<ATycoonPlayerController> PC;
	TSharedPtr<SWidget> Root;
	TSharedPtr<SBox> TrayBox;
	TSharedPtr<SWebBrowser> Hud, Tray, Laptop, MenuPage;
	bool bHudLoaded = false, bTrayLoaded = false, bLaptopLoaded = false, bMenuLoaded = false;
	bool bLaptopShown = false, bTrayShown = false;
	int32 MenuShown = 0;
	double NextPush = 0.0;
	float UiFade = 0.f;
	int32 Opens = 0; // how many times the laptop has been opened

	FString HudState(ATycoonGameMode* GM) const;
	FString TrayState() const;
	FString LaptopState(ATycoonGameMode* GM) const;
};
