#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonBoxes.generated.h"

class UBoxComponent;

enum class ECardboard : uint8
{
	Package, // a big shipping carton with the boxed parts of one order inside
	Empty,   // what is left when you take a part out of its box
	Flat,    // flattened; any number of these carry as one stack
};

// Cardboard: shipping cartons, empty boxes and stacks of flattened ones.
UCLASS()
class ACardboardActor : public AActor
{
	GENERATED_BODY()
public:
	ACardboardActor();

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	FPrimBatch Vis;
	ECardboard Kind = ECardboard::Empty;
	TArray<FName> Contents; // Package only
	FString Kit;            // a server in parts: the name of its design. Engineers build these.
	FVector Half = FVector(12.f); // size of the box while it still is a box
	int32 Count = 1;              // Flat only: how many sheets are in the stack

	static const int32 MaxStack = 30;

	void Rebuild();
	void Flatten();
	static ACardboardActor* Spawn(UWorld* W, ECardboard Kind, const FVector& Loc, const FRotator& Rot, const FVector& Half, int32 Count = 1, const TArray<FName>& Contents = TArray<FName>());
};

namespace TyBox
{
	// How big the carton for a whole order has to be.
	FVector PackageHalf(const TArray<FName>& Items);
	// Cuts a package open: its boxes are stacked where it stood and the carton is left behind, empty.
	void Open(ACardboardActor* Package);
	// Where something of this size comes to rest when it is put down at Spot: on the floor, or on whatever is already there.
	FVector RestingPlace(UWorld* W, const FVector& Spot, const FVector& Half, float Yaw);
	// Boxes and cardboard fall until something holds them up. Called every frame.
	void Settle(UWorld* W, float DT);
}
