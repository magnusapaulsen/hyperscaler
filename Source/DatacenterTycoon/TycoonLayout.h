// The layout of a room: storage shelving that parts put themselves away on, and the places machines and fans snap into.
#pragma once

#include "CoreMinimal.h"
#include "TycoonTypes.h"

class ATycoonGameMode;
class ARoomActor;
class APartActor;
class APCBuildActor;
class ACardboardActor;
struct FRoom;

enum class ELevel : uint8 { Machine, Bench, Cooling, Store };

// One straight run of shelf, bench top or marked floor.
struct FLevel
{
	ELevel Kind = ELevel::Machine;
	FVector A = FVector::ZeroVector;   // one end, on the surface, middle of its depth
	FVector Dir = FVector(1, 0, 0);    // along the run
	FVector Out = FVector(0, 1, 0);    // out of the shelf, towards the player
	float Len = 100.f, Depth = 50.f, Clear = 90.f;
	int32 Slots = 0;                   // machine shelf only: how many machines it is meant for, spread evenly; 0 packs them in
	int32 Bins = 0;                    // cable shelf only: how many boxes stand on it
	uint32 Cats = 0;                   // storage only: which part categories live here (bits of EPartCat)
};

namespace TyLayout
{
	inline uint32 Bit(EPartCat C) { return 1u << (uint32)C; }

	// Shelving for parts. At is the middle of its footprint on the floor, Out is the way it faces.
	void Storage(FRoom& R, FPrimBatch& B, ARoomActor* Owner, const FVector& At, const FVector& Out, bool bMetal = false);
	// Is there room for something this big standing at Loc?
	bool RoomFor(UWorld* W, const FVector& Loc, const FRotator& Rot, const FVector& Half, const AActor* Ignore);
	void AddLevel(FRoom& R, ELevel Kind, const FVector& A, const FVector& Dir, const FVector& Out, float Len, float Depth, float Clear);
	// A marked place on the floor for a fan.
	void CoolingSpot(FRoom& R, FPrimBatch& B, const FVector& At, const FVector& Out);

	// If the player is aiming at a snap zone that takes what they hold, where it goes.
	bool Snap(UWorld* W, const FRoom& R, AActor* Held, AActor* Ghost, const FHitResult& Aim, FVector& Loc, FRotator& Rot);
	// Every free place for what the player holds, and its footprint, for drawing outlines while they carry it.
	void Spots(UWorld* W, const FRoom& R, AActor* Held, AActor* Ghost, TArray<FTransform>& Out, FVector2D& Half);
	// The next free place for a machine on the machine shelves.
	bool FreeMachineSpot(UWorld* W, const FRoom& R, APCBuildActor* M, FVector& Loc, FRotator& Rot);

	const int32 MaxCoils = 12; // cables of one kind in their box; the rest wait in the truck
	bool Storable(FName Id);
	// The coil you get by looking at a point on a cable box. Null if that isn't a box, or it's empty.
	APartActor* CableAt(UWorld* W, const FRoom& R, const FVector& Point);
	// Moves a loose part to its place in storage. False if it doesn't belong there or there is no room.
	bool PutAway(UWorld* W, const FRoom& R, APartActor* P, FTransform& Out);
	// Empties every package that has arrived: parts fly to storage, big things are left standing where the package was.
	// Server kits are left for the engineers unless one is asked for; bOnly opens just this package.
	int32 Unpack(ATycoonGameMode* GM, ACardboardActor* Package, bool bOnly = false);
}
