// What the engineers in the datacenter work with: loading docks, server kits, workbenches and the cables over the racks.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonCrew.generated.h"

// A loading dock: a roll-up door with a trailer parked behind it. Nobody walks through it, boxes come out.
UCLASS()
class ADockDoor : public AActor
{
	GENERATED_BODY()
public:
	ADockDoor();
	virtual void Tick(float DT) override;

	static constexpr float Wide = 360.f, High = 330.f;

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() USceneComponent* Leaf = nullptr;
	UPROPERTY() class UBoxComponent* Block = nullptr;
	FPrimBatch Frame, LeafVis, Lamp;
	float Open = 0.f, Stay = 0.f;
	int32 Number = 0;
	bool bLampOn = false;

	static ADockDoor* Spawn(UWorld* W, const FVector& Loc, int32 k);
	// rolls the door up, and slides the box out of the trailer to where it is standing now
	void Bring(AActor* Box);
	void ShowLamp(bool bOn);
};
