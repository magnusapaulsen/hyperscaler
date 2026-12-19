// Heat: running machines warm the garage up, a hot room makes them earn less, and fans or a window AC bring it back down.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonHeat.generated.h"

class UBoxComponent;
class ATycoonProp;

// A box fan or window AC standing in the room. It has its own cord, which plugs into an outlet like any cable.
UCLASS()
class ACoolerActor : public AActor
{
	GENERATED_BODY()
public:
	ACoolerActor();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UBoxComponent* Box = nullptr;
	UPROPERTY() USceneComponent* Spin = nullptr;
	UPROPERTY() ATycoonProp* Outlet = nullptr;
	// an extension cord's own sockets; null for fans and air conditioners
	UPROPERTY() ATycoonProp* Strip = nullptr;
	bool IsStrip() const;
	// takes its sockets away, putting whatever was plugged into them back in the cable box
	void DropStrip();
	UPROPERTY() class UAudioComponent* Hum = nullptr;
	FPrimBatch Vis, BladeVis;
	FName PartId;
	float SpinSpeed = 0.f;

	bool IsAC() const;      // the window unit
	bool IsWinFan() const;  // the fan that sits in the window
	bool InWindow() const { return IsAC() || IsWinFan(); }
	bool IsChiller() const; // anything that pumps heat out, window or standing
	bool IsDrum() const;
	bool IsOn() const;
	float Watts() const;
	FName CordId() const;
	FTransform CordPort() const;

	static ACoolerActor* Spawn(UWorld* W, FName Id, const FVector& Loc, const FRotator& Rot);
};

// The thermometer on the garage wall.
UCLASS()
class AThermometerActor : public AActor
{
	GENERATED_BODY()
public:
	AThermometerActor();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() class UTextRenderComponent* Label = nullptr;
	FPrimBatch Vis, Column;
	int32 Shown = -1000;
};

namespace TyHeat
{
	const float Outside = 20.f;   // a garage with nothing running
	const float LiquidAir = 0.04f; // what a liquid cooled rack still gives off to the room
	const float Comfort = 30.f;   // above this, machines start slowing down
	const float Worst = 45.f;     // from here on they earn MinEarn
	const float MinEarn = 0.6f;
	// temperature the room settles at with this much heat and cooling
	float Settles(float MachineWatts, int32 Fans, int32 ACs);
	float SettlesWarehouse(float MachineWatts, int32 BoxFans, int32 DrumFans, int32 WindowACs, int32 FloorACs);
	float SettlesHall(float AirWatts, int32 Units);
	float HallCapacity(int32 Units);
	// share of their normal income machines make at this temperature
	float Earn(float Temp);
	bool IsCord(const FPartDef& D);
	// where a window AC hangs
	FTransform WindowSpot(bool bFan = false);
	inline bool WindowPart(const FPartDef& D) { return D.Cat == EPartCat::Cooling && (D.Tag1 == TEXT("AC") || D.Tag1 == TEXT("WinFan")); }
	ACoolerActor* WindowAC(UWorld* W);
}
