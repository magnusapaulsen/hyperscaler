#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonActors.generated.h"

class UBoxComponent;
class ARackActor;

// A loose hardware part you can carry.
UCLASS()
class APartActor : public AActor
{
	GENERATED_BODY()
public:
	APartActor();

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	FName PartId;
	bool bBoxed = false;
	FPrimBatch Vis;

	void Init(FName InId, bool bInBoxed = false);
	void Unbox();
	static APartActor* Spawn(UWorld* W, FName Id, const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator, bool bInBoxed = false);
};

// A PC being assembled on the bench, or a finished machine.
UCLASS()
class APCBuildActor : public AActor
{
	GENERATED_BODY()
public:
	APCBuildActor();

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	FBuildState State;
	FPrimBatch Vis;
	bool bFinished = false;
	bool bRunning = false;
	bool bShownRunning = false;
	// switched on at its own power button. A new build comes off the bench switched off.
	bool bOn = true;
	// which of a racked server's leads are plugged in: 1 power, 2 network
	uint8 Patch = 0;
	bool IsLive() const;
	int32 ShownLook = -1;
	int32 LookNow() const;
	// where the power button is, in the world
	FVector PowerButton() const;
	static int32 RamSlot(int32 Slots, int32 Index);
	int32 WorkloadIdx = -1;
	FString MachineName;
	// what it mines: a coin, -1 for whatever CoinBay is set to
	int32 CoinPick = -1;
	// what the terminal calls it: "PC 01" is pc1, "Server 12" is server12
	FString Handle() const;
	float Income = 0.f;
	float Watts = 0.f;
	float LinkFactor = 1.f; // share of its income it makes with the bandwidth it gets
	// ordered assembled: an engineer may carry it to its place
	bool bStaffJob = false;
	bool bStaffBuild = false; // the player asked an engineer to assemble this
	TArray<FName> Kit;        // the parts that came in the box with this server and are not in it yet
	bool bTraining = false;   // working on one of your models right now
	FString Design;           // the design it was ordered as
	bool bWaitPower = false;  // an engineer switches it on as soon as there is power for it
	// the flicker of its drives and network, only drawn close by
	float FanSpeed = 0.f, FanAngle = 0.f; // its own fans, in degrees (per second)
	FPrimBatch Blink[2];
	bool bBlinking = false;
	void ShowBlink(bool bShow);
	class ATycoonProp* Slot = nullptr;
	class ATycoonProp* Pad = nullptr;
	class ATycoonProp* Outlet = nullptr;
	// server nodes only: the rack this node is mounted in
	UPROPERTY() ARackActor* Rack = nullptr;
	int32 RackSlot = -1;
	bool IsNode() const;

	static APCBuildActor* Spawn(UWorld* W, FName CaseId, const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator);
	void Rebuild();
	FString TryInstall(FName PartId);
	bool RemoveLast(FName& OutId);
	FString TryBoot();
	void OpenCase();
	// internet port this machine is cabled to
	class ATycoonProp* Net = nullptr;
	class UPointLightComponent* InnerLight = nullptr;
	UPROPERTY() class UPointLightComponent* HeatLight = nullptr;
	bool IsOpenFrame() const;
	// Where the next part of this kind sits, relative to the case.
	FTransform SlotFor(const FPartDef& D) const;
};

// A server rack. Holds a network switch and up to eight server nodes; front is local +Y.
UCLASS()
class ARackActor : public AActor
{
	GENERATED_BODY()
public:
	ARackActor();

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	UPROPERTY() class ATycoonProp* Outlet = nullptr;
	UPROPERTY() class ATycoonProp* Net = nullptr;
	// the marked floor space the rack is standing in
	UPROPERTY() class ATycoonProp* Space = nullptr;
	FPrimBatch Vis;
	bool bSwitch = false;
	FName SwitchId = FName("net_switch");
	bool bLiquid = false;
	FString Plan;      // the design its servers have to be, empty for any
	int32 PlanCount = 8;
	float NetNeed = 0.f, NetFactor = 1.f;
	static const int32 NumSlots = 8;
	static float SlotZ(int32 i) { return 10.f + i * 19.6f; }
	static const float SwitchZ;

	static ARackActor* Spawn(UWorld* W, const FVector& Loc, const FRotator& Rot);
	void Rebuild();
	TArray<APCBuildActor*> Nodes() const;
	int32 FreeSlot() const;
	FTransform SlotTransform(int32 i) const;
	FTransform SwitchTransform() const;
	void Mount(APCBuildActor* Node, int32 Slot);
	// the lead being dragged while the player cables a server up
	FPrimBatch Lead;
	static FVector LeadPort(int32 Slot, int32 Kind);
	static bool LeadFitsAt(int32 Kind, const FVector& Local);
	void ShowLead(int32 Slot, int32 Kind, const FVector* LocalEnd);
	void Unmount(APCBuildActor* Node);
};

// A pair of doors that slide apart when you walk up to them.
UCLASS()
class ASlidingDoor : public AActor
{
	GENERATED_BODY()
public:
	ASlidingDoor();
	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() USceneComponent* Leaf[2] = {};
	UPROPERTY() UBoxComponent* Block = nullptr;
	FPrimBatch Frame, LeafVis[2];
	float Open = 0.f;
	static ASlidingDoor* Spawn(UWorld* W, const FVector& Loc, float Yaw);
	virtual void Tick(float DT) override;
};

// Holds the static shell/decor of one room.
UCLASS()
class ARoomActor : public AActor
{
	GENERATED_BODY()
public:
	ARoomActor();
	UPROPERTY() USceneComponent* Pivot = nullptr;
	FPrimBatch Vis;
};

enum class EPropType : uint8 { Laptop, Breaker, BenchPad, Slot, Outlet, Net, Crah, Bin };

// Static interactive things: laptop, breaker panel, bench pad, shelf slots.
UCLASS()
class ATycoonProp : public AActor
{
	GENERATED_BODY()
public:
	ATycoonProp();

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	EPropType Type = EPropType::Slot;
	FPrimBatch Vis;
	APCBuildActor* Occupant = nullptr;
	int32 RoomIndex = 0;
	// Outlet data
	float Cap = 0.f;
	float Load = 0.f;
	int32 Sockets = 0;
	int32 Used = 0;
	bool bTripped = false;
	// the sockets on an extension cord: they draw through whatever the cord is plugged into
	bool bStrip = false;
	UPROPERTY() AActor* Cord = nullptr; // the extension cord these sockets are part of
	bool bPedestal = false;
	bool bRackFeed = false;
	uint8 PortKind = 0; // EPort
	FVector Facing = FVector(1, 0, 0);
	int32 OutletId = 0;

	static ATycoonProp* Spawn(UWorld* W, EPropType InType, const FVector& Loc, const FVector& BoxHalf, const FVector& BoxOffset);
};
