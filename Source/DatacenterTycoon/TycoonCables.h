#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TycoonTypes.h"
#include "TycoonCables.generated.h"

class ATycoonProp;
class ATycoonGameMode;

// The four kinds of cable. A cable only fits ports of its own kind.
enum class EPort : uint8 { Power, Ethernet, RackPower, Fiber };

EPort CableKind(const FPartDef& D);
const TCHAR* PortName(EPort K);
void BuildCableCoil(FPrimBatch& B, const FPartDef& D, const FTransform& F);

// One cable run: plugged into a machine or rack at From and into port Port of To.
// To is null while the player is still routing it, or after it has been pulled out.
// How far it reaches is measured along Trail, the tightest way between the two ends. How it looks is a rope
// simulation: spare length droops and lies on the floor, and a cable at the end of its reach pulls straight.
UCLASS()
class ACableActor : public AActor
{
	GENERATED_BODY()
public:
	ACableActor();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() class UInstancedStaticMeshComponent* Tube = nullptr;
	UPROPERTY() class UMaterialInstanceDynamic* TubeMat = nullptr;
	FPrimBatch Vis;
	FName PartId;
	EPort Kind = EPort::Power;
	float MaxLen = 500.f;
	UPROPERTY() AActor* From = nullptr;
	UPROPERTY() ATycoonProp* To = nullptr;
	int32 Port = 0;
	// set instead of From while a run that was started at an outlet or network port is looking for its machine
	UPROPERTY() ATycoonProp* Start = nullptr;
	int32 StartIndex = 0;
	// the corners the cable has to go round on its way; empty when it can go straight
	TArray<FVector> Trail;
	// Finds the tightest way to End. False if there is no way there.
	bool Lay(const FVector& End);
	bool LayTo(const ATycoonProp* P, int32 InPort);
	FVector LaidFor = FVector(BIG_NUMBER);
	bool bLaid = false;
	TArray<FVector> Path; // the simulated cable, plug to plug

	static ACableActor* Spawn(UWorld* W, FName Id, AActor* From);
	FTransform StartPort() const;
	// length of cable needed from the machine, round the corners in Trail, to End
	float LengthTo(const FVector& End) const;
	// true if End is within reach (a couple of centimetres of give)
	bool Reaches(const FVector& End) const { return LengthTo(End) <= MaxLen + 2.f; }
	// draws the run; PreviewEnd is where the free end is while routing
	void Rebuild(const FVector* PreviewEnd = nullptr, bool bOk = true);
	bool Connect(ATycoonProp* P, int32 InPort);

private:
	TArray<FVector> Old;
	FVector PinA, NormA, PinB, NormB;
	bool bPinB = false, bPlugB = false;
	float Rope = 100.f, Awake = 0.f, FloorZ = 0.f, Thick = 1.f;
	bool Clear(const FVector& P0, const FVector& P1, const FVector& End) const;
	void Seed();
	void Step(float DT);
	void Draw();
};

namespace TyCable
{
	// shortest way along the floor from A to B that doesn't pass through walls, furniture or machines
	bool FloorPath(UWorld* W, const FVector& A, const FVector& B, float Budget, TArray<FVector>& Out);
	// where a cable of kind K enters a machine or rack; local +X of the result points out of the port
	FTransform DevicePort(const AActor* A, EPort K);
	// does this thing have a port of kind K at all
	bool Takes(const AActor* A, EPort K);
	FTransform PropPort(const ATycoonProp* P, int32 Index);
	int32 NumPorts(const ATycoonProp* P);
	EPort PropKind(const ATycoonProp* P);
	// nearest unused port on P, or -1
	int32 FreePort(UWorld* W, const ATycoonProp* P, const FVector& Near);
	ACableActor* Find(UWorld* W, const AActor* From, EPort K);
	// pull every cable out of A; with bKeep the cables land on the floor beside it to be used again
	void Disconnect(UWorld* W, AActor* A, bool bKeep);
	// run a cable of kind K from A to the nearest free port (tests, moving house, old saves)
	ACableActor* Auto(ATycoonGameMode* GM, AActor* A, EPort K, ATycoonProp* Prefer = nullptr);
	void AutoAll(ATycoonGameMode* GM, AActor* A);
}
