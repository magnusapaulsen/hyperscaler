#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Engine/EngineTypes.h"
#include "TycoonTypes.h"
#include "TycoonCables.h"
#include "TycoonPlayer.generated.h"

class UCameraComponent;
class ATycoonGameMode;
class ATycoonProp;
class APCBuildActor;
class APartActor;
class ARackActor;
class ACameraActor;
class ACableActor;

// Build mode: the camera flies to the case and each part you pick is fitted with a short animation.
// The same session slides a server or a switch into a rack, without moving the camera.
struct FBuildSession
{
	TWeakObjectPtr<APCBuildActor> PC;
	// racking: either Node slides into Rack, or (no Node) the switch in Src goes into Rack
	TWeakObjectPtr<ARackActor> Rack;
	TWeakObjectPtr<APCBuildActor> Node;
	int32 RackSlot = -1;
	TWeakObjectPtr<ACameraActor> Cam;
	TWeakObjectPtr<APartActor> Src;
	TWeakObjectPtr<APartActor> Anim;
	// what is being fitted right now; empty when nothing is
	FString Doing;
	float Dur = 1.f;
	FTransform Seat;
	FVector N = FVector::UpVector;
	float P = 0.f;
	float Out = 30.f; // how far from its seat the part starts
	FString Flash;
	float FlashT = 0.f;
	bool bActive() const { return PC.IsValid() || Rack.IsValid(); }
	bool bFitting() const { return !Doing.IsEmpty(); }
};

struct FTween
{
	TWeakObjectPtr<AActor> A;
	FTransform From, To;
	float T = 0.f;
	float Dur = 0.35f;
	TFunction<void()> Done;
};

UCLASS()
class ATycoonCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	ATycoonCharacter();
	UPROPERTY() UCameraComponent* Camera = nullptr;
	void SetExposure(float EV);
};

UCLASS()
class ATycoonPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ATycoonPlayerController();
	friend class ATycoonGameMode; // scripted tests drive the cable tools
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	void LookX(float V) { if (!bUIOpen) AddYawInput(V * Sens); }
	void LookY(float V) { if (!bUIOpen) AddPitchInput(-V * Sens); }
	virtual void PlayerTick(float DeltaTime) override;

	AActor* Held = nullptr;
	AActor* Focus = nullptr;
	FHitResult FocusHit;
	TWeakObjectPtr<APCBuildActor> LastBuild;
	FString Prompt;
	// 0 standing at the desk, 1 the laptop's screen fills the view
	float UIZoom = 0.f;
	UPROPERTY() class ACameraActor* UICam = nullptr;
	void TickZoom(float DT);
	static constexpr float ZoomIn = 0.6f, ZoomOut = 0.4f;
	bool bUIOpen = false;
	bool bHelp = false;
	int32 Tab = 0;
	int32 ShopCat = 0;
	int32 Scroll = 0;
	float Sens = 0.3f;
	int32 Menu = 0; // 0 playing, 1 main menu, 2 pause menu
	bool bMenuOffered = false;
	static bool bSkipMainMenu;
	// A full-screen cover: plain black for the moment before the start menu is drawn, and the loading screen on the way into the game.
	TSharedPtr<class SWidget> Cover;
	bool bCoverChecked = false, bLoading = false;
	double CoverMin = 2.5, CoverSince = 0, QuietSince = 0, MenuSince = 0;
	TWeakObjectPtr<class ACameraActor> MenuCam; // drifts round the room behind the main menu
	float MenuDip = 0.f; // how far it has faded out between two views
	void TickMenuView();
	void ShowCover(bool bGameLoading);
	void HideCover();
	bool TickCover();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void OpenMenu(int32 Which);
	void MenuCommand(const FString& Cmd);
	void LoadSettings();
	void SaveSettings() const;

	void SetUI(bool bOpen);
	void HoldActor(AActor* A);
	void ReleaseHeld();
	void DropHeld();
	APCBuildActor* BenchBuild() const;

	FBuildSession Build;
	void EnterBuild(APCBuildActor* B, APartActor* First);
	void ExitBuild();
	void BeginFit(APartActor* Part);
	bool BeginRack(ARackActor* R);
	void CancelFit();
	TArray<APartActor*> PartsNearby() const;
	void BuildPower();
	void BuildRemove();
	void BuildPickUp();
	void FinishStep();

	TArray<FTween> Tweens;
	UPROPERTY() AActor* Ghost = nullptr;
	AActor* GhostFor = nullptr;
	float GhostYaw = 0.f;
	bool bGhostOk = false;
	FVector GhostLoc;
	FRotator GhostRot;
	float HoldT = 0.f;
	FTransform HoldFrom;
	void TickTweens(float DT);
	void TickHeld(float DT);
	void TickGhost();
	void TickBuild(float DT);
	void KillGhost();
	void SetDownHeld();
	bool bHints = false;
	// the racked server whose lead is in your hand, and which lead (1 power, 2 network)
	TWeakObjectPtr<class APCBuildActor> Patching;
	int32 PatchKind = 0;
	bool TickPatch(class ATycoonGameMode* GM); // the next-step box at the top of the screen
	// outlines of the free snap-in places, only up while something that goes in one is being carried
	UPROPERTY() AActor* SpotMark = nullptr;
	FPrimBatch SpotVis;
	TWeakObjectPtr<AActor> SpotFor;
	double SpotNext = 0;
	int32 SpotCount = 0;
	void TickSpots();

	int32 App = 0;   // laptop: 0 desktop, 1 browser, 2 terminal
	int32 Site = 0;  // browser tab
	FString TermLine;
	TArray<FString> TermLog;
	void TermExec(const FString& Line);
	void TickTerminal();

	// the cable being routed right now
	TWeakObjectPtr<ACableActor> Route;
	bool StartCable(ATycoonGameMode* GM);
	bool HoldsCable() const;
	void TickRoute(ATycoonGameMode* GM);
	void CancelRoute();
	bool UsePort(ATycoonGameMode* GM, ATycoonProp* P);
	bool UseCardboard(ATycoonGameMode* GM);
	// finishes a run that was started at a port by plugging it into Dev; says why not in Problem
	bool ConnectToDevice(ACableActor* C, AActor* Dev, FString& Problem);
	// the outline round the port a cable would go into
	UPROPERTY() AActor* PortMark = nullptr;
	FPrimBatch PortMarkVis;
	int32 PortMarkLook = -1;
	void MarkPort(const FTransform* At, EPort K = EPort::Power, bool bOk = true);
	void MarkHeldCable();
private:
	void Interact(ATycoonGameMode* GM);
	void RemoveLast(ATycoonGameMode* GM);
	void UpdatePrompt(ATycoonGameMode* GM);
	bool PlaceTarget(FVector& Loc, FRotator& Rot) const;
};

UCLASS()
class ATycoonHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY() class UTycoonUI* WebUI = nullptr;
	bool WebReady() const;
	void Click(float X, float Y);
	TWeakObjectPtr<class APCBuildActor> Named; // the PC whose name is up right now

private:
	void DrawName(ATycoonPlayerController* PC);
	struct FBtn { float X, Y, W, H; TFunction<void()> Fn; };
	TArray<FBtn> Btns;
	float S = 1.f;
	UFont* Font = nullptr;

	void Rect(float X, float Y, float W, float H, FLinearColor C);
	void Txt(const FString& T, float X, float Y, FLinearColor C, float Scale = 1.f);
	void Button(const FString& Label, float X, float Y, float W, float H, FLinearColor C, TFunction<void()> Fn, bool bEnabled = true);
	void DrawStatus(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawLaptop(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawPartHaus(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawCoinBay(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawCrewUp(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawSpaceFinder(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void DrawTerminal(ATycoonGameMode* GM, ATycoonPlayerController* PC);
	void Btn(const FString& Label, float X, float Y, float W, float H, FLinearColor C, FLinearColor TextC, TFunction<void()> Fn, bool bEnabled = true, float Scale = 1.f);
	FVector2D Mouse = FVector2D(-1, -1);
	void DrawHelp(float X, float Y);
	void DrawBuild(ATycoonGameMode* GM, ATycoonPlayerController* PC);
};
