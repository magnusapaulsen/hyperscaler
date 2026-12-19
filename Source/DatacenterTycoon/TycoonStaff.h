// Engineers you can see. In the warehouse they carry what you order assembled to its place. In the datacenter they do the whole job:
// fetch server kits from the docks, build them on their bench, rack them, and fit the racks with switches and cables from the shelves.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonStaff.generated.h"

class APCBuildActor;
class ARackActor;
class ATycoonGameMode;
class ATycoonProp;
class ACardboardActor;
class APartActor;
class UAnimSequence;
class USkeletalMeshComponent;

UCLASS()
class AStaffActor : public AActor
{
	GENERATED_BODY()
public:
	AStaffActor();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() USkeletalMeshComponent* Person = nullptr;
	UPROPERTY() UAnimSequence* AnimIdle = nullptr;
	UPROPERTY() UAnimSequence* AnimWalk = nullptr;
	UPROPERTY() UAnimSequence* AnimCarry = nullptr;
	UPROPERTY() UAnimSequence* AnimPickUp = nullptr;
	UPROPERTY() UAnimSequence* AnimFix = nullptr;
	UPROPERTY() UAnimSequence* AnimWork = nullptr;

	int32 Stage = 0;
	enum class EDoing : uint8 { Idle, Fetching, Lifting, Carrying, Placing, Working, Going, Assembling,
		ToKit, LiftKit, CarryKit, PutKit,      // a server kit, from the docks to a bench
		ToBox, OpenBox,                        // an ordinary delivery that goes on the shelves
		ToPart, GrabPart, ToFit, Fit } Doing = EDoing::Idle;
	TWeakObjectPtr<APCBuildActor> Job;
	TWeakObjectPtr<ARackActor> ToRack;
	TWeakObjectPtr<ATycoonProp> ToOutlet;
	TArray<FVector> Path;
	float Wait = 0.f;
	float Act = 0.f;      // seconds into picking up, putting down or working
	bool bHandled = false; // the machine has changed hands in this pick-up or put-down
	float Speed = 170.f;
	int32 Index = 0;
	int32 Bench = -1;                      // the workbench they have taken
	TWeakObjectPtr<ACardboardActor> Box;   // the package they are after or carrying
	TWeakObjectPtr<ARackActor> FitRack;    // the rack they are fitting out
	TArray<TWeakObjectPtr<APartActor>> Parts; // what it needs, in the order they fetch it
	int32 InHand = 0;                      // how many of those they have picked up
	// what they are up to, for the laptop
	FString Says() const;
	FString Stuck; // the last reason a build couldn't be finished, so it is only said once

	static AStaffActor* Spawn(UWorld* W, int32 InStage, int32 Index);
	void Drop();

	void Play(UAnimSequence* A, bool bLoop, float Rate = 1.f);

private:
	void WalkTo(const FVector& To);
	bool Walk(float DT); // true once there
	void Think(ATycoonGameMode* GM);
	bool FindJob(ATycoonGameMode* GM);
	void PickUp();
	void FaceTowards(const FVector& P, float DT);
	void Deliver(ATycoonGameMode* GM);
	bool FindHallJob(ATycoonGameMode* GM);
	bool FindKit(ATycoonGameMode* GM);
	bool FindFitting(ATycoonGameMode* GM);
	bool ChooseRack(ATycoonGameMode* GM, const APCBuildActor* M);
	void TickHall(ATycoonGameMode* GM, float DT, bool bThere);
	void FitOut(ATycoonGameMode* GM);
	void WalkNear(const AActor* A, float Dist);
};
