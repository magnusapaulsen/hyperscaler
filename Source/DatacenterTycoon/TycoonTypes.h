#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UInstancedStaticMeshComponent;

enum class EPartCat : uint8 { Case, Motherboard, CPU, Cooler, RAM, Storage, GPU, PSU, Rack, Cable, Cooling, Num };

const TCHAR* CatLabel(EPartCat C);

struct FPartDef
{
	FName Id;
	EPartCat Cat = EPartCat::Case;
	FString Vendor, Name, Tag1, Tag2, Tag3;
	int32 Price = 0;
	float Score = 0.f;
	// graphics cards only: how good the card is at each kind of work
	float Mine = 0.f, Render = 0.f, Ai = 0.f;
	float Watts = 0.f;
	int32 Extra = 0;
	int32 Stage = 0;
	FString Label() const { return Vendor.IsEmpty() ? Name : Vendor + TEXT(" ") + Name; }
};

struct FCatalog
{
	static const TArray<FPartDef>& All();
	static const FPartDef* Find(FName Id);
};

struct FMachineStats
{
	float CpuScore = 0.f;
	float MineScore = 0.f, RenderScore = 0.f, AiScore = 0.f;
	int32 GpuCount = 0;
	int32 VramGB = 0;
	int32 MaxVramGB = 0; // memory on the biggest single card: a model has to fit on a card
	int32 RamGB = 0;
	int32 StorageGB = 0;
	float Watts = 0.f;
	float PsuWatts = 0.f;
	bool bThrottled = false;
	bool bSsd = false;
};

// what a cooler does to the speed of a processor: 0.6 when it is too small, up to 1.25 with lots of headroom
float CoolerBoost(float CoolerWatts, float CpuWatts);

struct FBuildState
{
	FName Case, Board, Cpu, Cooler;
	TArray<FName> Rams, Gpus, Storages, Psus;
	// SSDs sit on the motherboard, hard drives in the cage, server SSDs in the bays at the front
	int32 DriveRoom(bool bHdd) const;
	int32 DriveCount(bool bHdd) const;
	// takes out drives from older saves that there is no place for, and says which
	TArray<FName> DropExtraDrives();
	TArray<FName> History;

	bool HasParts() const { return History.Num() > 0; }
	FString CanInstall(const FPartDef& P) const;
	void Install(const FPartDef& P);
	bool RemoveLast(FName& OutId);
	FString CheckBoot() const;
	FMachineStats Stats() const;
	FString Summary() const;
};

enum class EShape : uint8 { Cube, Cylinder, Sphere };

// Collects many cube/cylinder/sphere primitives into a few instanced mesh components.
class UStaticMeshComponent;
struct FPrimBatch
{
	AActor* Owner = nullptr;
	USceneComponent* Parent = nullptr;
	bool bMovable = true;
	bool bShadow = true; // off for what sits inside a rack: the rack casts the shadow
	void SetShadow(bool bOn);
	TMap<FString, UInstancedStaticMeshComponent*> Comps;

	void Init(AActor* InOwner, USceneComponent* InParent, bool bInMovable)
	{
		Owner = InOwner; Parent = InParent; bMovable = bInMovable;
	}
	void Add(EShape Shape, FVector Loc, FVector SizeCm, FRotator Rot, FLinearColor Color,
		float Metal = 0.f, float Rough = 0.6f, float Emissive = 0.f, bool bCollide = false);
	void Box(FVector Loc, FVector SizeCm, FLinearColor Color, float Metal = 0.f, float Rough = 0.6f,
		float Emissive = 0.f, bool bCollide = false, FRotator Rot = FRotator::ZeroRotator)
	{
		Add(EShape::Cube, Loc, SizeCm, Rot, Color, Metal, Rough, Emissive, bCollide);
	}
	TArray<UStaticMeshComponent*> Meshes;
	// Places a Blender-made mesh. Material slots are named role_RRGGBB_mNN_rNN_eNN; slots whose role is in Tints get that colour instead.
	bool AddMesh(const TCHAR* AssetPath, const FTransform& Xf, const TMap<FName, FLinearColor>& Tints, bool bCollide = false);
	// Invisible collision box, for props whose visible mesh has no collision of its own.
	void Solid(FVector Loc, FVector SizeCm);
	TArray<class UBoxComponent*> Solids;
	// the blades of every fan on the meshes above (places from Data/Fans.json), and where they stand at rest
	TArray<UStaticMeshComponent*> Fans;
	TArray<FTransform> FanAt;
	void TurnFans(float Degrees);
	void Clear();
};

// F6: textured materials on/off, for comparing
bool TyLookTextures();
void TyLookToggleTextures(class UWorld* W);

FLinearColor HashColor(FName Id, float Sat, float Val);

// Draws one part in its canonical "loose" pose (X length, Y width, Z up, origin bottom centre).
void BuildPartVisual(FPrimBatch& B, const FPartDef& D, const FTransform& Frame, bool bFull = true);
void BuildRadiatorVisual(FPrimBatch& B, const FPartDef& D, const FTransform& Frame);
void BuildBoxVisual(FPrimBatch& B, const FPartDef& D);
float GpuLength(const FPartDef& D);
float GpuThick(const FPartDef& D);
FVector PartHalfExtent(const FPartDef& D);
FVector BoxHalfExtent(const FPartDef& D);

// Workloads
struct FWorkloadDef
{
	const TCHAR* Name;
	int32 Stage;
	bool bNeedsGpu;
	int32 MinVramGB;
	int32 MinRamGB;
	int32 MinStorageGB;
	float PowerFactor;
};
const TArray<FWorkloadDef>& Workloads();
