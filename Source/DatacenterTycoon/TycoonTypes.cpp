#include "TycoonTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Math/RotationMatrix.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const TCHAR* CatLabel(EPartCat C)
{
	switch (C)
	{
	case EPartCat::Case: return TEXT("Case");
	case EPartCat::Motherboard: return TEXT("Motherboard");
	case EPartCat::CPU: return TEXT("CPU");
	case EPartCat::Cooler: return TEXT("Cooler");
	case EPartCat::RAM: return TEXT("RAM");
	case EPartCat::Storage: return TEXT("Storage");
	case EPartCat::GPU: return TEXT("GPU");
	case EPartCat::PSU: return TEXT("PSU");
	case EPartCat::Rack: return TEXT("Rack");
	case EPartCat::Cable: return TEXT("Cable");
	case EPartCat::Cooling: return TEXT("Cooling");
	default: return TEXT("?");
	}
}

static EPartCat CatFromString(const FString& S)
{
	for (int32 i = 0; i < (int32)EPartCat::Num; i++)
	{
		if (S.Equals(CatLabel((EPartCat)i), ESearchCase::IgnoreCase)) return (EPartCat)i;
	}
	return EPartCat::Case;
}

static TArray<FPartDef> GParts;
static TMap<FName, int32> GPartIndex;
static bool GPartsLoaded = false;

static void LoadParts()
{
	GPartsLoaded = true;
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/Parts.csv"));
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogTemp, Error, TEXT("Tycoon: could not read %s"), *Path);
		return;
	}
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	for (int32 i = 1; i < Lines.Num(); i++)
	{
		TArray<FString> C;
		Lines[i].ParseIntoArray(C, TEXT(","), false);
		if (C.Num() < 12) continue;
		FPartDef D;
		D.Id = FName(*C[0]);
		D.Cat = CatFromString(C[1]);
		D.Vendor = C[2]; D.Name = C[3];
		D.Price = FCString::Atoi(*C[4]);
		D.Score = FCString::Atof(*C[5]);
		D.Watts = FCString::Atof(*C[6]);
		D.Tag1 = C[7]; D.Tag2 = C[8]; D.Tag3 = C[9];
		D.Extra = FCString::Atoi(*C[10]);
		D.Stage = FCString::Atoi(*C[11]);
		if (C.Num() >= 15) { D.Mine = FCString::Atof(*C[12]); D.Render = FCString::Atof(*C[13]); D.Ai = FCString::Atof(*C[14]); }
		GPartIndex.Add(D.Id, GParts.Num());
		GParts.Add(D);
	}
	UE_LOG(LogTemp, Display, TEXT("Tycoon: loaded %d parts"), GParts.Num());
}

const TArray<FPartDef>& FCatalog::All()
{
	if (!GPartsLoaded) LoadParts();
	return GParts;
}

const FPartDef* FCatalog::Find(FName Id)
{
	if (!GPartsLoaded) LoadParts();
	if (Id.IsNone()) return nullptr;
	const int32* I = GPartIndex.Find(Id);
	return I ? &GParts[*I] : nullptr;
}

// ---------------------------------------------------------------- build rules

static int32 FormRank(const FString& S)
{
	if (S == TEXT("ITX")) return 0;
	if (S == TEXT("mATX")) return 1;
	if (S == TEXT("ATX")) return 2;
	return 3;
}

int32 FBuildState::DriveRoom(bool bHdd) const
{
	const FPartDef* CaseD = FCatalog::Find(Case);
	if (CaseD && CaseD->Tag3 == TEXT("Node")) return bHdd ? 0 : 4;
	if (bHdd) return 2;
	const FPartDef* BoardD = FCatalog::Find(Board);
	return BoardD && BoardD->Tag3 == TEXT("ATX") ? 2 : 1;
}

int32 FBuildState::DriveCount(bool bHdd) const
{
	int32 N = 0;
	for (FName Id : Storages) if (const FPartDef* D = FCatalog::Find(Id)) N += (D->Tag1 == TEXT("HDD")) == bHdd;
	return N;
}

TArray<FName> FBuildState::DropExtraDrives()
{
	TArray<FName> Out;
	for (int32 i = Storages.Num() - 1; i >= 0; i--)
	{
		const FPartDef* D = FCatalog::Find(Storages[i]);
		if (!D) continue;
		const bool bHdd = D->Tag1 == TEXT("HDD");
		if (DriveCount(bHdd) <= DriveRoom(bHdd) || Storages.Num() < 2) continue;
		const FName Id = Storages[i];
		Out.Add(Id);
		Storages.RemoveAt(i);
		const int32 H = History.FindLast(Id);
		if (H != INDEX_NONE) History.RemoveAt(H);
	}
	return Out;
}

FString FBuildState::CanInstall(const FPartDef& P) const
{
	const FPartDef* CaseD = FCatalog::Find(Case);
	const FPartDef* BoardD = FCatalog::Find(Board);
	const FPartDef* CpuD = FCatalog::Find(Cpu);
	if (P.Cat == EPartCat::Cable) return TEXT("Cables plug in from the outside, once the machine is finished.");
	if (P.Cat == EPartCat::Cooling) return TEXT("That cools the room. It doesn't go inside a PC.");
	if (P.Cat == EPartCat::Rack) return P.Tag3 == TEXT("Switch") ? TEXT("The switch goes in the top of a server rack.") : TEXT("The rack stands on the floor by itself.");
	if (!CaseD) return TEXT("Place a case on the workbench pad first.");
	const bool bNode = CaseD->Tag3 == TEXT("Node");
	switch (P.Cat)
	{
	case EPartCat::Case:
		return TEXT("This build already has a case.");
	case EPartCat::Motherboard:
		if (BoardD) return TEXT("A motherboard is already installed.");
		if (P.Tag3 == TEXT("Server") && !bNode) return TEXT("This is a server motherboard. It only fits in the Server chassis.");
		if (P.Tag3 != TEXT("Server") && bNode) return TEXT("The server chassis only takes the Server motherboard.");
		if (FormRank(P.Tag3) > FormRank(CaseD->Tag1))
			return FormRank(P.Tag3) == 3
				? FString(TEXT("This motherboard is too long for a tower case. It needs the Open rig frame."))
				: FString(TEXT("A standard ATX motherboard won't fit in the small case. Use the Standard tower case."));
		break;
	case EPartCat::CPU:
		if (!BoardD) return TEXT("Install a motherboard first.");
		if (CpuD) return TEXT("A CPU is already installed.");
		if (P.Tag1 != BoardD->Tag1)
			return P.Tag1 == TEXT("Server") ? TEXT("This is a server processor. It goes in the server motherboard.") : TEXT("The server motherboard needs a server processor.");
		break;
	case EPartCat::Cooler:
		if (!CpuD) return TEXT("Install the CPU before the cooler.");
		if (!Cooler.IsNone()) return TEXT("A cooler is already installed.");
		if (!P.Tag1.Contains(BoardD->Tag1))
			return P.Tag1 == TEXT("Server") ? TEXT("This heatsink is for a server processor. A PC takes a normal cooler.") : TEXT("A server processor needs the server heatsink.");
		break;
	case EPartCat::RAM:
		if (!BoardD) return TEXT("Install a motherboard first.");
		if (P.Tag1 != BoardD->Tag2)
			return P.Tag1 == TEXT("Server") ? TEXT("This is server RAM. A PC takes normal RAM.") : TEXT("A server needs server RAM.");
		if (Rams.Num() >= BoardD->Extra)
			return FString::Printf(TEXT("All %d RAM slots are full."), BoardD->Extra);
		break;
	case EPartCat::GPU:
		if (!BoardD) return TEXT("Install a motherboard first.");
		if (Gpus.Num() >= (int32)BoardD->Score)
			return (int32)BoardD->Score >= 8 ? FString(TEXT("All 8 graphics card slots are full."))
				: FString::Printf(TEXT("This motherboard only takes %d graphics card%s. For more, you need the Open rig motherboard (8 cards) and the Open rig frame."), (int32)BoardD->Score, BoardD->Score > 1 ? TEXT("s") : TEXT(""));
		if (Gpus.Num() >= CaseD->Extra)
			return FString::Printf(TEXT("This case only has room for %d graphics card%s. For more, use the Open rig frame."), CaseD->Extra, CaseD->Extra > 1 ? TEXT("s") : TEXT(""));
		break;
	case EPartCat::Storage:
		if (!BoardD) return TEXT("Install a motherboard first.");
		if ((P.Tag2 == TEXT("Server")) != bNode)
			return bNode ? TEXT("A server only takes the server SSD.") : TEXT("The server SSD slides into a server. A PC takes a normal SSD or a hard drive.");
		{
			const bool bHdd = P.Tag1 == TEXT("HDD");
			const int32 Room = DriveRoom(bHdd);
			if (DriveCount(bHdd) >= Room)
				return bNode ? FString::Printf(TEXT("All %d drive bays are full."), Room)
					: bHdd ? FString(TEXT("Both hard drive bays are full."))
					: Room > 1 ? FString::Printf(TEXT("This motherboard only has %d SSD slots, and they are full. Hard drives go in the drive bays."), Room)
					: FString(TEXT("This motherboard only has one SSD slot, and it is full. Hard drives go in the drive bays."));
		}
		break;
	case EPartCat::PSU:
		if (P.Tag2 == TEXT("Server") && !bNode) return TEXT("This power supply slides into a Server chassis. A PC needs a normal one.");
		if (P.Tag2 != TEXT("Server") && bNode) return TEXT("A server needs the server power supply.");
		if (Psus.Num() >= FCString::Atoi(*CaseD->Tag2))
			return FString::Printf(TEXT("This case only fits %s PSU(s)."), *CaseD->Tag2);
		break;
	default: break;
	}
	return FString();
}

void FBuildState::Install(const FPartDef& P)
{
	switch (P.Cat)
	{
	case EPartCat::Case: Case = P.Id; break;
	case EPartCat::Motherboard: Board = P.Id; break;
	case EPartCat::CPU: Cpu = P.Id; break;
	case EPartCat::Cooler: Cooler = P.Id; break;
	case EPartCat::RAM: Rams.Add(P.Id); break;
	case EPartCat::GPU: Gpus.Add(P.Id); break;
	case EPartCat::Storage: Storages.Add(P.Id); break;
	case EPartCat::PSU: Psus.Add(P.Id); break;
	default: break;
	}
	if (P.Cat != EPartCat::Case) History.Add(P.Id);
}

bool FBuildState::RemoveLast(FName& OutId)
{
	if (History.Num() == 0) return false;
	OutId = History.Pop();
	const FPartDef* D = FCatalog::Find(OutId);
	if (!D) return true;
	switch (D->Cat)
	{
	case EPartCat::Motherboard: Board = NAME_None; break;
	case EPartCat::CPU: Cpu = NAME_None; break;
	case EPartCat::Cooler: Cooler = NAME_None; break;
	case EPartCat::RAM: Rams.RemoveSingle(OutId); break;
	case EPartCat::GPU: Gpus.RemoveSingle(OutId); break;
	case EPartCat::Storage: Storages.RemoveSingle(OutId); break;
	case EPartCat::PSU: Psus.RemoveSingle(OutId); break;
	default: break;
	}
	return true;
}

float CoolerBoost(float CoolerWatts, float CpuWatts)
{
	if (CpuWatts <= 0.f || CoolerWatts < CpuWatts) return 0.6f;
	return 1.f + 0.25f * FMath::Clamp((CoolerWatts / CpuWatts - 1.f) / 3.f, 0.f, 1.f);
}

FMachineStats FBuildState::Stats() const
{
	FMachineStats S;
	const FPartDef* CpuD = FCatalog::Find(Cpu);
	const FPartDef* CoolD = FCatalog::Find(Cooler);
	float Watts = 30.f;
	if (CpuD)
	{
		S.CpuScore = CpuD->Score;
		Watts += CpuD->Watts;
		if (CoolD && CoolD->Watts < CpuD->Watts) { S.CpuScore *= 0.6f; S.bThrottled = true; }
		// a cooler with room to spare lets the processor hold its boost clocks
		else if (CoolD) S.CpuScore *= CoolerBoost(CoolD->Watts, CpuD->Watts);
	}
	for (FName G : Gpus)
	{
		if (const FPartDef* D = FCatalog::Find(G))
		{
			S.MineScore += D->Mine; S.RenderScore += D->Render; S.AiScore += D->Ai; S.GpuCount++; S.VramGB += D->Extra; S.MaxVramGB = FMath::Max(S.MaxVramGB, D->Extra); Watts += D->Watts;
		}
	}
	for (FName R : Rams) if (const FPartDef* D = FCatalog::Find(R)) { S.RamGB += D->Extra; Watts += 4.f; }
	for (FName R : Storages) if (const FPartDef* D = FCatalog::Find(R)) { S.StorageGB += D->Extra; S.bSsd |= D->Tag1 == TEXT("NVMe"); Watts += 5.f; }
	for (FName P : Psus) if (const FPartDef* D = FCatalog::Find(P)) S.PsuWatts += D->Watts;
	S.Watts = Watts;
	return S;
}

FString FBuildState::CheckBoot() const
{
	const FPartDef* BoardD = FCatalog::Find(Board);
	const FPartDef* CpuD = FCatalog::Find(Cpu);
	if (!BoardD) return TEXT("Nothing happens. There is no motherboard.");
	if (!CpuD) return TEXT("No POST: the board has no CPU.");
	if (Cooler.IsNone()) return TEXT("Thermal trip: the CPU has no cooler and shut itself off.");
	if (Rams.Num() == 0) return TEXT("No POST: long beeps. No RAM installed.");
	if (Psus.Num() == 0) return TEXT("Dead. There is no power supply installed.");
	if (CpuD->Tag2 == TEXT("NoIGPU") && Gpus.Num() == 0)
		return TEXT("Black screen: this CPU has no integrated graphics. Install a GPU.");
	if (Storages.Num() == 0) return TEXT("POST ok, but there is no bootable drive. Install storage.");
	const FMachineStats S = Stats();
	if (S.Watts > S.PsuWatts * 0.9f)
		return FString::Printf(TEXT("PSU overload: build needs ~%.0fW but the PSU gives %.0fW. It reboots in a loop."), S.Watts, S.PsuWatts);
	return FString();
}

FString FBuildState::Summary() const
{
	FString S;
	if (const FPartDef* C = FCatalog::Find(Cpu)) S += C->Name; else S += TEXT("no CPU");
	if (Gpus.Num() > 0)
	{
		if (const FPartDef* G = FCatalog::Find(Gpus[0]))
			S += FString::Printf(TEXT(" + %s%s"), Gpus.Num() > 1 ? *FString::Printf(TEXT("%dx "), Gpus.Num()) : TEXT(""), *G->Name);
	}
	return S;
}

// ---------------------------------------------------------------- mesh batch

namespace TySurf
{
	enum EKind { None, Concrete, Plaster, Wood, Cardboard, Paint, Steel, Plastic, Rubber, Fabric, Tile, PCB };

	// Texture, cm per repeat, colour detail, roughness, roughness variation, large blotches / wear
	struct FDef { const TCHAR* Tex; float Scale, Amt, Rough, RoughAmt, Wear; };
	static const FDef Defs[] = {
		{nullptr, 100, 0, 0, 0, 0},
		{TEXT("Concrete"), 230, 0.42f, 0.92f, 0.25f, 0.38f},
		{TEXT("Plaster"), 190, 0.16f, 0.95f, 0.10f, 0.16f},
		{TEXT("Wood"), 95, 0.48f, 0.78f, 0.30f, 0.24f},
		{TEXT("Cardboard"), 65, 0.30f, 0.96f, 0.10f, 0.26f},
		{TEXT("Paint"), 130, 0.16f, 0.66f, 0.30f, 0.20f},
		{TEXT("Steel"), 60, 0.28f, 0.50f, 0.35f, 0.14f},
		{TEXT("Plastic"), 28, 0.13f, 0.74f, 0.18f, 0.08f},
		{TEXT("Rubber"), 38, 0.34f, 0.96f, 0.10f, 0.14f},
		{TEXT("Fabric"), 34, 0.42f, 1.00f, 0.05f, 0.18f},
		{TEXT("Tile"), 130, 0.20f, 0.70f, 0.20f, 0.12f},
		{TEXT("PCB"), 12, 0.38f, 0.58f, 0.25f, 0.10f},
	};

	static bool IsBrown(const FLinearColor& C)
	{
		return C.R > 0.12f && C.R < 0.75f && C.G > C.B * 1.25f && C.R > C.G * 1.2f && C.R < C.G * 2.3f;
	}

	static EKind ForPrim(EShape Shape, const FVector& Size, const FLinearColor& C, float Metal, float Rough, float Emissive, bool bCollide)
	{
		if (Emissive > 0.3f || Rough < 0.15f) return None;
		if (Metal >= 0.85f) return Steel;
		if (Metal >= 0.4f) return Paint;
		if (Rough >= 0.97f) return Fabric;
		if (Size.X > 400 && Size.Y > 400 && Size.Z <= 25)
		{
			if (!bCollide) return Plaster;
			return C.GetLuminance() > 0.4f ? Tile : Concrete;
		}
		if (Size.Z <= 1.5f && FMath::Max(Size.X, Size.Y) > 90) return C.GetLuminance() < 0.25f && C.GetMax() < C.GetMin() * 1.6f ? Concrete : Paint;
		if (IsBrown(C)) return Rough >= 0.9f && Size.GetMax() < 120 ? Cardboard : Wood;
		if (Size.GetMax() > 120 && Rough >= 0.55f) return Plaster;
		return Plastic;
	}

	static EKind ForSlot(const FString& Asset, const FString& Role, float Metal, float Emissive)
	{
		if (Emissive > 0.05f || Role.StartsWith(TEXT("chrome")) || Role == TEXT("gild") || Role == TEXT("coffee") || Role == TEXT("glass") || Asset.Contains(TEXT("Laptop"))) return None;
		if (Role == TEXT("wood") || Role == TEXT("woodL")) return Wood;
		if (Role == TEXT("rubber")) return Rubber;
		if (Role == TEXT("plug") || Role == TEXT("boot") || Role == TEXT("clear")) return Plastic;
		if (Role == TEXT("card")) return Cardboard;
		if (Role == TEXT("pcb")) return PCB;
		if (Role == TEXT("black") && Asset.Contains(TEXT("Chair"))) return Fabric;
		if (Role == TEXT("black") && (Asset.Contains(TEXT("Tires")) || Asset.Contains(TEXT("Forklift")))) return Rubber;
		for (const TCHAR* R : {TEXT("steel"), TEXT("brass"), TEXT("sil"), TEXT("fin"), TEXT("cu"), TEXT("gold"), TEXT("alu"), TEXT("ihs"), TEXT("cas2"), TEXT("dsil"), TEXT("snk")})
			if (Role == R) return Steel;
		for (const TCHAR* R : {TEXT("black"), TEXT("blk"), TEXT("blk2"), TEXT("key"), TEXT("blade"), TEXT("shr"), TEXT("shr2"), TEXT("acc"), TEXT("tape"), TEXT("trim"), TEXT("lbl")})
			if (Role == R) return Plastic;
		return Paint;
	}

	static void Apply(UMaterialInstanceDynamic* M, EKind K, float Metal, float Rough)
	{
		const FDef& D = Defs[K];
		M->SetScalarParameterValue(TEXT("MetalT"), K == Steel || K == None ? Metal : 0.f);
		M->SetScalarParameterValue(TEXT("RoughT"), K == None ? Rough : D.Rough);
		if (!D.Tex) return;
		const FString P = FString::Printf(TEXT("/Game/Textures/T_%s.T_%s"), D.Tex, D.Tex);
		if (UTexture* T = LoadObject<UTexture>(nullptr, *P)) M->SetTextureParameterValue(TEXT("Tex"), T);
		M->SetScalarParameterValue(TEXT("TexScale"), D.Scale);
		M->SetScalarParameterValue(TEXT("TexAmt"), D.Amt);
		M->SetScalarParameterValue(TEXT("RoughAmt"), D.RoughAmt);
		M->SetScalarParameterValue(TEXT("Wear"), D.Wear);
	}
}

// Everything with the same look shares one material, so a hall full of the same server is drawn in a few calls.
// Nothing may change the parameters of one of these afterwards: whoever needs that makes a material of its own.
static UMaterialInstanceDynamic* SharedMat(UMaterialInterface* Base, const FString& Key, TFunctionRef<void(UMaterialInstanceDynamic*)> Fill)
{
	static TMap<FString, TStrongObjectPtr<UMaterialInstanceDynamic>> All;
	TStrongObjectPtr<UMaterialInstanceDynamic>& M = All.FindOrAdd(Key);
	if (!M.IsValid())
	{
		M = TStrongObjectPtr<UMaterialInstanceDynamic>(UMaterialInstanceDynamic::Create(Base, nullptr));
		Fill(M.Get());
	}
	return M.Get();
}

void FPrimBatch::Add(EShape Shape, FVector Loc, FVector SizeCm, FRotator Rot, FLinearColor Color,
	float Metal, float Rough, float Emissive, bool bCollide)
{
	if (!Owner) return;
	const TySurf::EKind Kind = TySurf::ForPrim(Shape, SizeCm, Color, Metal, Rough, Emissive, bCollide);
	const bool bTiny = !bShadow && SizeCm.GetMax() < 6.f; // screws, sockets and labels are only drawn up close
	const FString Key = FString::Printf(TEXT("%d|%.3f|%.3f|%.3f|%.2f|%.2f|%.2f|%d|%d|%d%d"), (int32)Shape,
		Color.R, Color.G, Color.B, Metal, Rough, Emissive, bCollide ? 1 : 0, (int32)Kind, bShadow ? 1 : 0, bTiny ? 1 : 0);
	UInstancedStaticMeshComponent* C = nullptr;
	if (UInstancedStaticMeshComponent** Found = Comps.Find(Key))
	{
		C = *Found;
	}
	else
	{
		const TCHAR* Path = Shape == EShape::Cube ? TEXT("/Engine/BasicShapes/Cube.Cube")
			: Shape == EShape::Cylinder ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder")
			: TEXT("/Engine/BasicShapes/Sphere.Sphere");
		C = NewObject<UInstancedStaticMeshComponent>(Owner);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Path));
		C->SetMobility(bMovable ? EComponentMobility::Movable : EComponentMobility::Static);
		C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Master.M_Master")))
		{
			C->SetMaterial(0, SharedMat(Base, FString::Printf(TEXT("p|%.3f|%.3f|%.3f|%.2f|%.2f|%.2f|%d"), Color.R, Color.G, Color.B, Metal, Rough, Emissive, (int32)Kind), [&](UMaterialInstanceDynamic* M)
			{
				M->SetVectorParameterValue(TEXT("Color"), Color);
				M->SetScalarParameterValue(TEXT("Metallic"), Metal);
				M->SetScalarParameterValue(TEXT("Roughness"), Rough);
				M->SetScalarParameterValue(TEXT("Emissive"), Emissive);
				TySurf::Apply(M, Kind, Metal, Rough);
			}));
		}
		C->CastShadow = bShadow;
		if (bTiny) C->LDMaxDrawDistance = C->CachedMaxDrawDistance = 900.f;
		C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
		C->RegisterComponent();
		Comps.Add(Key, C);
	}
	C->AddInstance(FTransform(Rot, Loc, SizeCm / 100.f));
}

struct FFanSpot { FTransform At; int32 Blades; };
static const TArray<FFanSpot>& FanSpots(FName MeshName)
{
	static TMap<FName, TArray<FFanSpot>> All;
	static const TArray<FFanSpot> None;
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/Fans.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root)
			for (const auto& KV : Root->Values)
			{
				TArray<FFanSpot>& Out = All.Add(FName(FString(KV.Key)));
				for (const auto& V : KV.Value->AsArray())
				{
					const TSharedPtr<FJsonObject> O = V->AsObject();
					const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("at"));
					const float Radius = O->GetNumberField(TEXT("r")) / 10.f;
					FFanSpot S;
					S.Blades = (int32)O->GetNumberField(TEXT("blades"));
					S.At = FTransform(O->GetStringField(TEXT("axis")) == TEXT("X") ? FRotationMatrix::MakeFromZ(FVector(1, 0, 0)).Rotator() : FRotator::ZeroRotator,
						FVector(P[0]->AsNumber(), P[1]->AsNumber(), P[2]->AsNumber()), FVector(Radius, Radius, O->GetNumberField(TEXT("depth")) / 2.0));
					Out.Add(S);
				}
			}
	}
	const TArray<FFanSpot>* F = All.Find(MeshName);
	return F ? *F : None;
}

bool FPrimBatch::AddMesh(const TCHAR* AssetPath, const FTransform& Xf, const TMap<FName, FLinearColor>& Tints, bool bCollide)
{
	if (!Owner) return false;
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, AssetPath);
	if (!SM) return false;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Master.M_Master"));
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetStaticMesh(SM);
	C->SetMobility(bMovable ? EComponentMobility::Movable : EComponentMobility::Static);
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
	C->SetRelativeTransform(Xf);
	const TArray<FStaticMaterial>& Slots = SM->GetStaticMaterials();
	for (int32 i = 0; i < Slots.Num() && Base; i++)
	{
		const FString Name = Slots[i].MaterialSlotName.ToString();
		TArray<FString> P;
		Name.ParseIntoArray(P, TEXT("_"));
		if (P.Num() < 5) continue;
		FLinearColor Col = FLinearColor(FColor::FromHex(P[1]));
		float M = FCString::Atof(*P[2].Mid(1)) / 100.f, R = FCString::Atof(*P[3].Mid(1)) / 100.f, E = FCString::Atof(*P[4].Mid(1)) / 10.f;
		if (P[0].StartsWith(TEXT("tx")))
		{
			// a picture, laid out by the mesh's own UVs (Tools/create_picture_material.py)
			static const TCHAR* PicPath = TEXT("/Game/Materials/M_Picture.M_Picture");
			if (UMaterialInterface* Pic = LoadObject<UMaterialInterface>(nullptr, PicPath))
			{
				const FString N = P[0].Mid(2);
				C->SetMaterial(i, SharedMat(Pic, FString::Printf(TEXT("t|%s|%s|%.2f|%.2f"), *N, *P[1], R, E), [&](UMaterialInstanceDynamic* PicM)
				{
				auto Tex = [&N](const TCHAR* Kind) { const FString A = FString::Printf(TEXT("/Game/Textures/%s_%s.%s_%s"), Kind, *N, Kind, *N); return LoadObject<UTexture>(nullptr, *A, nullptr, LOAD_NoWarn | LOAD_Quiet); };
				if (UTexture* T = Tex(TEXT("TC"))) PicM->SetTextureParameterValue(TEXT("Tex"), T);
				UTexture* Nrm = Tex(TEXT("TN"));
				if (Nrm) PicM->SetTextureParameterValue(TEXT("Nrm"), Nrm);
				PicM->SetScalarParameterValue(TEXT("Bump"), Nrm ? 1.f : 0.f);
				PicM->SetVectorParameterValue(TEXT("Color"), Col);
				PicM->SetScalarParameterValue(TEXT("Roughness"), R);
				PicM->SetScalarParameterValue(TEXT("Glow"), E); // things outside light themselves; there is no sun
				PicM->SetScalarParameterValue(TEXT("Lit"), E > 0.f ? 0.f : 1.f);
				}));
				continue;
			}
		}
		if (const FLinearColor* T = Tints.Find(FName(*P[0]))) Col = *T;
		const TySurf::EKind Kind = TySurf::ForSlot(SM->GetName(), P[0], M, E);
		C->SetMaterial(i, SharedMat(Base, FString::Printf(TEXT("m|%.3f|%.3f|%.3f|%.2f|%.2f|%.2f|%d"), Col.R, Col.G, Col.B, M, R, E, (int32)Kind), [&](UMaterialInstanceDynamic* MI)
		{
			MI->SetVectorParameterValue(TEXT("Color"), Col);
			MI->SetScalarParameterValue(TEXT("Metallic"), M);
			MI->SetScalarParameterValue(TEXT("Roughness"), R);
			MI->SetScalarParameterValue(TEXT("Emissive"), E);
			TySurf::Apply(MI, Kind, M, R);
		}));
	}
	if (bMovable)
	{
		// small things are not drawn from the other end of the hall, and their shadows are too small to see
		const float Radius = SM->GetBounds().SphereRadius * Xf.GetMaximumAxisScale();
		if (Radius < 30.f) C->LDMaxDrawDistance = C->CachedMaxDrawDistance = FMath::Max(700.f, Radius * 140.f);
		if (Radius < 7.f || !bShadow) C->CastShadow = false;
	}
	C->RegisterComponent();
	Meshes.Add(C);
	for (const FFanSpot& S : FanSpots(SM->GetFName()))
	{
		const FString Path = FString::Printf(TEXT("/Game/Parts/SM_ROTOR_%d.SM_ROTOR_%d"), S.Blades, S.Blades);
		if (!AddMesh(*Path, S.At * Xf, TMap<FName, FLinearColor>())) continue;
		Fans.Add(Meshes.Last());
		FanAt.Add(S.At * Xf);
	}
	return true;
}

void FPrimBatch::SetShadow(bool bOn)
{
	if (bShadow == bOn) return;
	bShadow = bOn;
	for (auto& KV : Comps) if (KV.Value) KV.Value->SetCastShadow(bOn);
	for (UStaticMeshComponent* M : Meshes) if (M) M->SetCastShadow(bOn);
}

void FPrimBatch::TurnFans(float Degrees)
{
	const FTransform Turn(FRotator(0, Degrees, 0));
	for (int32 i = 0; i < Fans.Num(); i++)
		if (Fans[i]) Fans[i]->SetRelativeTransform(Turn * FanAt[i]);
}

void FPrimBatch::Solid(FVector Loc, FVector SizeCm)
{
	if (!Owner) return;
	UBoxComponent* C = NewObject<UBoxComponent>(Owner);
	C->SetMobility(bMovable ? EComponentMobility::Movable : EComponentMobility::Static);
	C->SetBoxExtent(SizeCm * 0.5f, false);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
	C->SetRelativeLocation(Loc);
	C->RegisterComponent();
	Solids.Add(C);
}

void FPrimBatch::Clear()
{
	for (UBoxComponent* S : Solids) if (S) S->DestroyComponent();
	Solids.Empty();
	for (UStaticMeshComponent* M : Meshes) if (M) M->DestroyComponent();
	Meshes.Empty();
	Fans.Empty();
	FanAt.Empty();
	for (auto& KV : Comps)
	{
		if (KV.Value) KV.Value->DestroyComponent();
	}
	Comps.Empty();
}

FLinearColor HashColor(FName Id, float Sat, float Val)
{
	const uint32 H = GetTypeHash(Id) % 256;
	return FLinearColor::MakeFromHSV8((uint8)H, (uint8)(Sat * 255), (uint8)(Val * 255));
}

// ---------------------------------------------------------------- part visuals

// ---------------------------------------------------------------- workloads

const TArray<FWorkloadDef>& Workloads()
{
	static const TArray<FWorkloadDef> W = {
		{TEXT("Web hosting"),       0, false,  0,  8,  200, 0.45f},
		{TEXT("Render farm"),       0, true,   4,  8,  200, 0.90f},
		{TEXT("Crypto hashing"),    0, true,   4,  4,  100, 1.00f},
		{TEXT("Cloud GPU rental"),  1, true,   8, 16,  400, 0.85f},
		{TEXT("Inference API"),     2, true,  16, 32,  500, 0.90f},
		{TEXT("Fine-tuning jobs"),  2, true,  48, 64, 1000, 1.00f},
	};
	return W;
}
