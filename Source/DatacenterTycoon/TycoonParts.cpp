#include "TycoonTypes.h"
#include "TycoonCables.h"
#include "Math/RotationMatrix.h"

// Realistic-ish hardware models built from cubes/cylinders. Part-local frame:
// X length, Y width, Z up, origin at bottom centre (RAM and the PCI-e card are centred in Y).

typedef FVector V;
typedef FLinearColor C;

// every card has its own model (Art/blender/part_gpu.py); these sizes match it
static FVector2f GpuSize(const FPartDef& D)
{
	static const TMap<FName, FVector2f> Sizes = {
		{"nv_gtx1660s", {19.f, 3.8f}}, {"nv_rtx3060", {23.5f, 3.8f}}, {"nv_rtx5060ti", {23.f, 3.8f}}, {"nv_rtx3070", {24.f, 4.f}}, {"nv_rtx5070", {24.5f, 4.f}},
		{"nv_rtx5070ti", {29.f, 4.6f}}, {"nv_rtx5080", {30.f, 4.6f}}, {"nv_rtx3090", {30.f, 5.4f}}, {"nv_rtx4090", {30.f, 5.4f}}, {"nv_rtx5090", {30.5f, 4.6f}}, {"nv_pro6000", {30.5f, 4.6f}},
		{"amd_rx580", {24.f, 3.8f}}, {"amd_rx9060xt", {24.f, 3.8f}}, {"amd_rx9070", {28.f, 4.6f}}, {"amd_rx6800xt", {27.f, 5.f}}, {"amd_rx9070xt", {30.f, 5.f}},
		{"intel_b570", {23.f, 3.8f}}, {"intel_b580", {27.f, 4.2f}}, {"intel_b70", {27.f, 4.f}},
		{"nv_l40s", {27.f, 3.8f}}, {"nv_h100", {27.f, 3.8f}}, {"nv_h200", {27.f, 3.8f}}, {"nv_b200", {30.f, 3.8f}}, {"nv_b300", {30.f, 3.8f}}, {"nv_rubin", {30.f, 3.8f}},
		{"amd_mi300x", {30.f, 3.8f}}, {"amd_mi355x", {30.f, 3.8f}}, {"amd_mi455x", {30.f, 3.8f}}, {"intel_gaudi3", {30.f, 3.8f}},
	};
	const FVector2f* S = Sizes.Find(D.Id);
	return S ? *S : FVector2f(27.f, 4.6f);
}

float GpuLength(const FPartDef& D) { return GpuSize(D).X; }
float GpuThick(const FPartDef& D) { return GpuSize(D).Y; }

namespace
{
struct FPaint
{
	FPrimBatch& B;
	FTransform F;
	FPaint(FPrimBatch& InB, const FTransform& InF) : B(InB), F(InF) {}
	void Add(EShape Sh, V L, V S, C Col, float M, float R, float E, FRotator Rot)
	{
		B.Add(Sh, F.TransformPosition(L), S * F.GetScale3D(), (F.GetRotation() * Rot.Quaternion()).Rotator(), Col, M, R, E, false);
	}
	void Bx(V L, V S, C Col, float M = 0.f, float R = 0.6f, float E = 0.f, FRotator Rot = FRotator::ZeroRotator) { Add(EShape::Cube, L, S, Col, M, R, E, Rot); }
	void Cy(V L, float Dia, float H, C Col, float M = 0.f, float R = 0.6f, float E = 0.f) { Add(EShape::Cylinder, L, V(Dia, Dia, H), Col, M, R, E, FRotator::ZeroRotator); }
	void CyX(V L, float Dia, float Len, C Col, float M = 0.f, float R = 0.6f, float E = 0.f) { Add(EShape::Cylinder, L, V(Dia, Dia, Len), Col, M, R, E, FRotator(90, 0, 0)); }
	void CyY(V L, float Dia, float Len, C Col, float M = 0.f, float R = 0.6f, float E = 0.f) { Add(EShape::Cylinder, L, V(Dia, Dia, Len), Col, M, R, E, FRotator(0, 0, 90)); }
};

C VendorAccent(const FString& Vn)
{
	if (Vn == TEXT("NVIDIA")) return C(0.35f, 0.9f, 0.05f);
	if (Vn == TEXT("AMD")) return C(0.95f, 0.05f, 0.08f);
	if (Vn == TEXT("Intel")) return C(0.05f, 0.45f, 0.95f);
	return C(0.9f, 0.9f, 0.9f);
}

const C kGold(0.75f, 0.55f, 0.12f);
const C kSilver(0.6f, 0.61f, 0.64f);
const C kBlack(0.012f, 0.012f, 0.014f);

// A round fan: frame disc, 9 pitched blades, hub, optional LED ring. Axis rotation maps +Z onto the airflow normal.
void Fan(FPaint& P, V Center, float R, FRotator Axis, C Blade, C Led, bool bLedOn, int32 Blades = 9)
{
	FPaint Q(P.B, FTransform(Axis, Center) * P.F);
	Q.Cy(V(0, 0, 0), R * 2.f + 0.3f, 0.2f, C(0.012f, 0.012f, 0.014f), 0.3f, 0.5f);
	const int32 Seg = 20;
	for (int32 k = 0; k < Seg; k++)
	{
		const float A = k * 360.f / Seg;
		const float X = FMath::Cos(FMath::DegreesToRadians(A)) * R * 0.97f;
		const float Y = FMath::Sin(FMath::DegreesToRadians(A)) * R * 0.97f;
		Q.Bx(V(X, Y, 0.14f), V(R * 0.33f, 0.22f, 0.1f), bLedOn ? Led : C(0.03f, 0.03f, 0.035f), 0.f, 0.4f, bLedOn ? 5.f : 0.f, FRotator(0, A + 90.f, 0));
	}
	for (int32 k = 0; k < Blades; k++)
	{
		const float A = k * 360.f / Blades;
		const float Rad = R * 0.58f;
		Q.Bx(V(Rad * FMath::Cos(FMath::DegreesToRadians(A)), Rad * FMath::Sin(FMath::DegreesToRadians(A)), 0.3f), V(R * 0.78f, R * 0.36f, 0.06f), Blade, 0.1f, 0.55f, 0.f, FRotator(0.f, A, 24.f));
	}
	Q.Cy(V(0, 0, 0.3f), R * 0.5f, 0.4f, C(0.02f, 0.02f, 0.022f), 0.6f, 0.4f);
	Q.Cy(V(0, 0, 0.52f), R * 0.3f, 0.06f, bLedOn ? Led : C(0.25f, 0.25f, 0.27f), 0.f, 0.3f, bLedOn ? 4.f : 0.f);
}

// A case/radiator fan seen as a square-frame fan, normal along Axis.
void SquareFan(FPaint& P, V Center, float Size, FRotator Axis, C Led, bool bLedOn)
{
	FPaint Q(P.B, FTransform(Axis, Center) * P.F);
	const float T = 2.5f;
	const C Frame(0.015f, 0.015f, 0.018f);
	Q.Bx(V(0, 0, 0), V(Size, Size, T), Frame, 0.2f, 0.6f);
	Fan(Q, V(0, 0, T * 0.5f - 0.1f), Size * 0.46f, FRotator::ZeroRotator, C(0.05f, 0.05f, 0.055f), Led, bLedOn, 7);
}
} // namespace

void BuildRadiatorVisual(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	FPaint P(B, F);
	const float Len = D.Watts >= 300.f ? 40.f : 28.f;
	const int32 Fans = D.Watts >= 300.f ? 3 : 2;
	P.Bx(V(0, 0, 1.4f), V(Len, 12.2f, 2.8f), C(0.02f, 0.02f, 0.024f), 0.7f, 0.45f);
	for (int32 k = 0; k < 18; k++)
		P.Bx(V(-Len * 0.5f + 1.5f + k * (Len - 3.f) / 17.f, 6.15f, 1.4f), V(0.2f, 0.1f, 2.5f), C(0.2f, 0.2f, 0.22f), 0.9f, 0.4f);
	const C Led = HashColor(D.Id, 0.9f, 1.f);
	for (int32 i = 0; i < Fans; i++)
	{
		const float X = -Len * 0.5f + 6.5f + i * 13.5f;
		Fan(P, V(X, 0, 2.9f), 5.7f, FRotator::ZeroRotator, C(0.05f, 0.05f, 0.055f), Led, true, 7);
	}
}

void BuildBoxVisual(FPrimBatch& B, const FPartDef& D)
{
	FPaint P(B, FTransform::Identity);
	const FVector H = BoxHalfExtent(D);
	const FLinearColor Card(0.46f, 0.33f, 0.19f);
	P.Bx(V(0, 0, H.Z), V(H.X * 2, H.Y * 2, H.Z * 2), Card, 0.f, 0.92f);
	P.Bx(V(0, 0, H.Z * 2 + 0.05f), V(H.X * 2 + 0.2f, 0.25f, 0.1f), C(0.38f, 0.27f, 0.15f), 0.f, 0.9f);
	P.Bx(V(0, 0, H.Z * 2 + 0.06f), V(4.5f, H.Y * 2 + 0.3f, 0.12f), C(0.78f, 0.66f, 0.4f), 0.f, 0.5f);
	C Print = VendorAccent(D.Vendor);
	if (D.Cat != EPartCat::GPU) Print = HashColor(FName(*D.Vendor), 0.75f, 0.85f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		P.Bx(V(0, s * (H.Y + 0.06f), H.Z), V(H.X * 1.5f, 0.12f, H.Z * 1.2f), Print * 0.55f, 0.f, 0.7f);
		P.Bx(V(-H.X * 0.3f, s * (H.Y + 0.12f), H.Z * 1.1f), V(H.X * 0.7f, 0.12f, H.Z * 0.28f), C(0.92f, 0.92f, 0.9f), 0.f, 0.5f);
		P.Bx(V(H.X * 0.45f, s * (H.Y + 0.12f), H.Z * 0.45f), V(H.X * 0.5f, 0.12f, H.Z * 0.16f), C(0.9f, 0.9f, 0.88f), 0.f, 0.5f);
		for (int32 k = 0; k < 9; k++)
			P.Bx(V(H.X * 0.2f + k * H.X * 0.05f, s * (H.Y + 0.15f), H.Z * 0.45f), V(H.X * 0.018f * (1 + (k % 3)), 0.12f, H.Z * 0.12f), C(0.02f, 0.02f, 0.02f), 0.f, 0.6f);
		P.Bx(V(-H.X * 0.3f, s * (H.Y + 0.16f), H.Z * 1.1f), V(H.X * 0.5f, 0.12f, H.Z * 0.1f), Print, 0.f, 0.5f);
	}
}

FVector BoxHalfExtent(const FPartDef& D)
{
	switch (D.Cat)
	{
	case EPartCat::Case: return D.Tag3 == TEXT("Open") ? FVector((50.f + D.Extra * 6.f + 8.f) * 0.5f, 20.f, 10.f) : D.Tag3 == TEXT("Node") ? FVector(27.f, 40.f, 13.f) : FVector(26.f, 14.f, 26.f);
	case EPartCat::Rack: return D.Tag3 == TEXT("Switch") ? FVector(27.f, 19.f, 6.f) : FVector(33.f, 48.f, 24.f);
	case EPartCat::Motherboard: return FVector(17.f, 14.5f, 4.f);
	case EPartCat::CPU: return FVector(6.5f, 5.f, 3.5f);
	case EPartCat::Cooler: return D.Name.Contains(TEXT("AIO")) ? FVector(15.f, 12.f, 7.f) : D.Watts <= 70.f ? FVector(7.f, 7.f, 5.f) : FVector(12.f, 9.f, 9.f);
	case EPartCat::RAM: return FVector(9.f, 5.f, 3.5f);
	case EPartCat::Storage: return D.Tag1 == TEXT("NVMe") ? FVector(7.f, 4.f, 1.5f) : D.Tag1 == TEXT("SATA") ? FVector(8.f, 5.5f, 2.f) : FVector(11.f, 8.f, 3.5f);
	case EPartCat::GPU: return FVector(GpuLength(D) * 0.5f + 4.f, 9.f, (GpuThick(D) + 6.f) * 0.5f);
	case EPartCat::PSU: return FVector(13.f, 9.5f, 6.5f);
	case EPartCat::Cable: return FVector(13.f, 13.f, 6.f);
	case EPartCat::Cooling: return D.Tag1 == TEXT("Strip") ? FVector(21.f, 8.f, 4.f) : D.Tag1 == TEXT("AC") ? FVector(17.f, 34.f, 24.f) : D.Tag1 == TEXT("FloorAC") ? FVector(42.f, 34.f, 94.f) : D.Id == TEXT("fan_drum") ? FVector(56.f, 28.f, 54.f) : FVector(10.f, 28.f, 30.f);
	default: return FVector(8, 8, 8);
	}
}

FVector PartHalfExtent(const FPartDef& D)
{
	switch (D.Cat)
	{
	case EPartCat::Cable: return FVector(11.5f, 11.5f, 3.f);
	case EPartCat::Cooling: return D.Tag1 == TEXT("Strip") ? FVector(20.f, 4.f, 2.4f) : D.Tag1 == TEXT("AC") ? FVector(13.f, 78.f, 19.f)
		: D.Tag1 == TEXT("FloorAC") ? FVector(38.f, 30.f, 90.f) : D.Id == TEXT("fan_drum") ? FVector(53.f, 25.f, 52.f) : FVector(25.f, 11.f, 28.f);
	case EPartCat::Case: return D.Tag3 == TEXT("Open") ? FVector((50.f + D.Extra * 6.f) * 0.5f, 17.f, 13.f) : D.Tag3 == TEXT("Node") ? FVector(24.5f, 35.5f, 8.9f) : FVector(22.5f, 10.5f, 23.f);
	case EPartCat::Rack: return D.Tag3 == TEXT("Switch") ? FVector(24.f, 14.5f, 2.3f) : FVector(30.f, 45.f, 100.f);
	case EPartCat::Motherboard: return FVector(D.Tag3 == TEXT("ITX") ? 8.5f : 12.f, D.Tag3 == TEXT("ATX") ? 15.f : D.Tag3 == TEXT("mATX") ? 12.f : 8.5f, 1.5f);
	case EPartCat::CPU: return FVector(2.2f, 2.2f, 0.6f);
	case EPartCat::Cooler: return D.Name.Contains(TEXT("AIO")) ? FVector(3.6f, 3.6f, 3.f) : D.Watts <= 70.f ? FVector(4.8f, 4.8f, 2.f) : FVector(7.f, 6.f, 8.f);
	case EPartCat::RAM: return FVector(6.7f, 1.6f, 0.4f);
	case EPartCat::Storage: return D.Tag1 == TEXT("NVMe") ? FVector(4.f, 1.1f, 0.3f) : D.Tag1 == TEXT("SATA") ? FVector(5.f, 3.5f, 0.4f) : FVector(7.4f, 5.1f, 1.4f);
	case EPartCat::GPU: return FVector(GpuLength(D) * 0.5f, 5.7f, GpuThick(D) * 0.5f);
	case EPartCat::PSU: return FVector(7.5f, 7.f, 4.4f);
	default: return FVector(5, 5, 5);
	}
}

// ---------------------------------------------------------------- parts

static bool BuildGpuMesh(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	const FString Name = TEXT("SM_GPU_") + D.Id.ToString();
	return B.AddMesh(*FString::Printf(TEXT("/Game/Parts/%s.%s"), *Name, *Name), F, TMap<FName, FLinearColor>());
}


static bool Mesh(FPrimBatch& B, const TCHAR* Name, const FTransform& F, const TMap<FName, FLinearColor>& Tints)
{
	return B.AddMesh(*FString::Printf(TEXT("/Game/Parts/%s.%s"), Name, Name), F, Tints);
}

static void BuildGpu(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	if (BuildGpuMesh(B, D, F)) return;
	FPaint P(B, F);
	const C Acc = VendorAccent(D.Vendor);
	const bool bDc = D.Tag1 == TEXT("Datacenter");
	const float L = GpuLength(D), T = GpuThick(D), HL = L * 0.5f;
	const int32 Tier = D.Price < 250 ? 0 : D.Price < 700 ? 1 : 2;
	const uint32 H = GetTypeHash(D.Id);
	const int32 Look = H % 5; // 0..3 dark, 4 white
	const C Shroud = bDc ? C(0.5f, 0.51f, 0.53f) : Look == 4 ? C(0.62f, 0.63f, 0.65f) : Look == 3 ? C(0.07f, 0.07f, 0.08f) : C(0.022f, 0.024f, 0.028f);
	const C Back = bDc ? C(0.55f, 0.56f, 0.58f) : Look == 4 ? C(0.7f, 0.71f, 0.73f) : C(0.09f, 0.09f, 0.1f);
	// PCB + backplate (z = 0 is the back of the card)
	P.Bx(V(0.1f, 0, 0.5f), V(L - 0.8f, 10.2f, 0.2f), C(0.01f, 0.045f, 0.02f), 0.1f, 0.5f);
	P.Bx(V(0.1f, 0, 0.14f), V(L - 0.8f, 10.6f, 0.28f), Back, 0.85f, 0.35f);
	P.Bx(V(-HL * 0.35f, 0, -0.02f), V(L * 0.22f, 1.2f, 0.06f), Acc, 0.f, 0.4f, 1.6f);
	P.Bx(V(HL - 5.f, 0, -0.02f), V(6.f, 6.f, 0.06f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	// heatsink block with fin slits visible on both long edges
	P.Bx(V(0.1f, 0, T * 0.5f), V(L - 1.2f, 10.5f, T - 0.8f), C(0.09f, 0.09f, 0.1f), 0.9f, 0.4f);
	const int32 Fins = FMath::RoundToInt(L * 0.6f);
	for (int32 k = 0; k < Fins; k++)
	{
		const float X = -HL + 2.2f + k * (L - 4.4f) / (Fins - 1);
		for (int32 s = -1; s <= 1; s += 2)
			P.Bx(V(X, s * 5.27f, T * 0.5f), V(0.3f, 0.1f, T - 1.5f), C(0.003f, 0.003f, 0.004f), 0.f, 0.8f);
	}
	// shroud
	P.Bx(V(0.1f, 0, T - 0.3f), V(L - 0.8f, 10.9f, 0.6f), Shroud, bDc ? 0.9f : 0.35f, 0.4f);
	for (int32 s = -1; s <= 1; s += 2)
		P.Bx(V(0.1f, s * 5.5f, T - 0.3f), V(L - 0.8f, 0.2f, 0.62f), C(0.35f, 0.36f, 0.38f), 0.9f, 0.3f);
	if (!bDc)
	{
		const int32 Fans = L < 20.f ? 1 : L < 25.f ? 2 : (L < 29.f && D.Watts < 250.f) ? 2 : 3;
		const float R = Fans == 3 ? 3.65f : Fans == 2 ? 4.5f : 4.4f;
		const float Usable = L - 3.4f;
		const float Step = Usable / Fans;
		for (int32 i = 0; i < Fans; i++)
			Fan(P, V(-HL + 2.4f + Step * (i + 0.5f), 0.1f, T), R, FRotator::ZeroRotator, C(0.06f, 0.06f, 0.065f), Acc, Tier >= 1, 9);
		// shroud accents
		P.Bx(V(HL - 2.2f, -3.6f, T + 0.05f), V(3.6f, 0.5f, 0.1f), Acc * 0.5f, 0.f, 0.4f, Tier >= 1 ? 1.2f : 0.f, FRotator(0, 35, 0));
		P.Bx(V(-HL + 1.2f, 3.6f, T + 0.05f), V(2.4f, 0.5f, 0.1f), Acc * 0.5f, 0.f, 0.4f, Tier >= 1 ? 1.2f : 0.f, FRotator(0, -35, 0));
	}
	else
	{
		for (int32 k = 0; k < 16; k++)
			P.Bx(V(-HL + 3.f + k * (L - 6.f) / 15.f, 0, T + 0.12f), V(0.45f, 9.6f, 0.28f), C(0.3f, 0.31f, 0.33f), 0.9f, 0.4f);
		P.Bx(V(0, 0, T + 0.3f), V(8.f, 3.5f, 0.06f), C(0.9f, 0.9f, 0.88f), 0.f, 0.5f);
		P.Bx(V(HL - 1.2f, 0, T * 0.5f), V(2.4f, 8.f, T - 0.6f), C(0.04f, 0.04f, 0.045f), 0.5f, 0.5f);
	}
	// glowing brand strip on the top edge (what you see through the side panel)
	P.Bx(V(-HL * 0.1f, 5.58f, T * 0.62f), V(L * 0.3f, 0.12f, 0.7f), Acc, 0.f, 0.3f, bDc ? 0.f : 6.f);
	// I/O bracket
	P.Bx(V(-HL + 0.15f, 0.2f, (T + 0.5f) * 0.5f - 0.1f), V(0.3f, 11.8f, T + 0.5f), C(0.65f, 0.66f, 0.7f), 1.f, 0.28f);
	P.Bx(V(-HL - 0.02f, 4.1f, 1.4f), V(0.2f, 1.5f, 0.55f), kBlack, 0.f, 0.5f);
	P.Bx(V(-HL - 0.02f, 2.4f, 1.4f), V(0.2f, 1.5f, 0.55f), kBlack, 0.f, 0.5f);
	P.Bx(V(-HL - 0.02f, 0.7f, 1.4f), V(0.2f, 1.5f, 0.55f), kBlack, 0.f, 0.5f);
	P.Bx(V(-HL - 0.02f, -1.4f, 1.4f), V(0.2f, 2.0f, 0.65f), kBlack, 0.f, 0.5f);
	for (int32 k = 0; k < 6; k++)
		P.Bx(V(-HL - 0.02f, 4.3f - k * 1.6f, T - 1.3f), V(0.2f, 0.9f, 1.6f), C(0.02f, 0.02f, 0.02f), 0.f, 0.6f);
	// gold fingers (8.9 cm) with the key notch
	P.Bx(V(-HL + 5.6f, -5.45f, 0.5f), V(8.9f, 0.25f, 0.45f), kGold, 1.f, 0.28f);
	P.Bx(V(-HL + 8.3f, -5.45f, 0.5f), V(0.3f, 0.3f, 0.5f), C(0.01f, 0.04f, 0.02f), 0.f, 0.6f);
	// power connectors on the top edge
	int32 Pwr = D.Watts >= 320.f ? 3 : D.Watts >= 200.f ? 2 : D.Watts >= 90.f ? 1 : 0;
	if (D.Watts >= 380.f && D.Vendor == TEXT("NVIDIA")) { P.Bx(V(HL - 4.5f, 5.35f, 1.3f), V(2.6f, 1.2f, 1.7f), C(0.015f, 0.015f, 0.017f), 0.f, 0.5f); P.Bx(V(HL - 4.5f, 5.98f, 1.3f), V(2.f, 0.06f, 0.6f), C(0.8f, 0.8f, 0.78f), 0.f, 0.4f); Pwr = 0; }
	for (int32 k = 0; k < Pwr; k++)
	{
		const float X = HL - 3.4f - k * 4.4f;
		P.Bx(V(X, 5.35f, 1.4f), V(3.9f, 1.4f, 2.3f), C(0.015f, 0.015f, 0.017f), 0.f, 0.5f);
		P.Bx(V(X, 6.06f, 1.9f), V(3.1f, 0.12f, 0.7f), C(0.2f, 0.2f, 0.22f), 0.f, 0.5f);
		for (int32 q = 0; q < 4; q++) P.Bx(V(X - 1.4f + q * 0.95f, 6.09f, 0.9f), V(0.45f, 0.05f, 0.45f), kGold, 1.f, 0.3f);
	}
	P.Bx(V(HL - 0.8f, 5.3f, 2.4f), V(0.5f, 0.3f, 0.3f), C(0.1f, 1.f, 0.2f), 0.f, 0.3f, 5.f);
}

static void BuildMotherboard(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	{
		const int32 Tr = D.Price < 100 ? 0 : D.Price < 220 ? 1 : 2;
		const uint32 H2 = GetTypeHash(D.Id);
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("pcb"), (Tr == 0 && (H2 % 2) == 0) ? C(0.008f, 0.06f, 0.02f) : (H2 % 7) == 0 ? C(0.55f, 0.56f, 0.58f) : C(0.012f, 0.012f, 0.015f));
		T.Add(TEXT("snk"), Tr == 2 ? C(0.1f, 0.1f, 0.12f) : Tr == 1 ? C(0.06f, 0.06f, 0.07f) : C(0.3f, 0.3f, 0.32f));
		T.Add(TEXT("led"), HashColor(D.Id, 0.9f, 1.f));
		if (Mesh(B, D.Tag3 == TEXT("Server") ? TEXT("SM_MB_SERVER") : D.Tag3 == TEXT("mATX") ? TEXT("SM_MB_MATX") : D.Tag3 == TEXT("Mining") ? TEXT("SM_MB_MINING") : TEXT("SM_MB_ATX"), F, T)) return;
	}
	FPaint P(B, F);
	const int32 Tier = D.Price < 100 ? 0 : D.Price < 220 ? 1 : 2;
	const uint32 Hh = GetTypeHash(D.Id);
	const C Pcb = (Tier == 0 && (Hh % 2) == 0) ? C(0.008f, 0.06f, 0.02f) : (Hh % 7) == 0 ? C(0.55f, 0.56f, 0.58f) : C(0.012f, 0.012f, 0.015f);
	const float W = D.Tag3 == TEXT("ITX") ? 17.f : 24.4f;
	const float H = D.Tag3 == TEXT("ATX") ? 30.5f : D.Tag3 == TEXT("mATX") ? 24.4f : 17.f;
	const float Top = -H * 0.2f;
	const C Sink = Tier == 2 ? C(0.1f, 0.1f, 0.12f) : Tier == 1 ? C(0.06f, 0.06f, 0.07f) : C(0.3f, 0.3f, 0.32f);
	const C Led = HashColor(D.Id, 0.9f, 1.f);
	P.Bx(V(0, 0, 0.25f), V(W, H, 0.5f), Pcb, 0.15f, 0.45f);
	// rear I/O stack
	const float Io = 3.4f;
	P.Bx(V(-W * 0.5f + Io * 0.5f, Top - 0.3f, 2.4f), V(Io, 15.f, 4.4f), C(0.05f, 0.05f, 0.055f), 0.8f, 0.4f);
	for (int32 k = 0; k < 4; k++)
		for (int32 r = 0; r < 2; r++)
			P.Bx(V(-W * 0.5f - 0.04f, Top - 6.3f + k * 1.75f, 1.2f + r * 2.2f), V(0.15f, 1.35f, 0.95f), (k % 2) ? C(0.05f, 0.2f, 0.9f) : C(0.02f, 0.02f, 0.02f), 0.2f, 0.4f);
	P.Bx(V(-W * 0.5f - 0.05f, Top + 2.6f, 1.6f), V(0.15f, 1.7f, 1.5f), kSilver, 0.9f, 0.3f);
	P.Bx(V(-W * 0.5f - 0.05f, Top + 4.6f, 1.2f), V(0.15f, 2.1f, 1.1f), C(0.02f, 0.02f, 0.02f), 0.1f, 0.4f);
	for (int32 k = 0; k < 3; k++) P.CyX(V(-W * 0.5f - 0.1f, Top + 3.3f + k * 1.4f, 3.6f), 0.9f, 0.3f, k == 0 ? C(0.1f, 0.8f, 0.1f) : k == 1 ? C(0.9f, 0.1f, 0.6f) : C(0.1f, 0.3f, 0.9f), 0.5f, 0.4f);
	// VRM heatsinks
	const float SW = W > 20.f ? 2.6f : 1.5f;
	const float SX = -W * 0.5f + Io + SW * 0.5f + 0.1f;
	P.Bx(V(SX, Top, 2.2f), V(SW, 12.5f, 3.6f), Sink, 0.85f, 0.35f);
	for (int32 k = 0; k < 7; k++) P.Bx(V(SX, Top - 5.4f + k * 1.8f, 4.02f), V(SW - 0.3f, 0.3f, 0.12f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	P.Bx(V(SX + SW * 0.5f + 1.8f, Top - 7.2f, 2.0f), V(W * 0.42f, 2.8f, 3.1f), Sink, 0.85f, 0.35f);
	P.Bx(V(SX + SW * 0.5f + 1.8f, Top - 7.2f, 3.58f), V(W * 0.42f - 0.4f, 0.3f, 0.1f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	if (Tier >= 1) P.Bx(V(SX, Top, 4.1f), V(SW * 0.6f, 5.5f, 0.1f), Led, 0.f, 0.3f, 4.f);
	for (int32 k = 0; k < 5; k++) P.Bx(V(SX + SW * 0.5f + 1.1f, Top - 4.f + k * 2.f, 0.9f), V(1.1f, 1.1f, 0.9f), C(0.05f, 0.05f, 0.055f), 0.5f, 0.5f);
	for (int32 k = 0; k < 4; k++) P.Cy(V(SX + SW * 0.5f + 3.4f, Top - 3.5f + k * 2.3f, 0.95f), 0.9f, 1.f, C(0.03f, 0.03f, 0.035f), 0.6f, 0.4f);
	// CPU socket
	P.Bx(V(0, Top, 0.6f), V(5.9f, 5.9f, 0.4f), C(0.5f, 0.5f, 0.52f), 0.8f, 0.35f);
	P.Bx(V(0, Top, 0.82f), V(4.4f, 4.4f, 0.1f), C(0.45f, 0.33f, 0.1f), 1.f, 0.35f);
	P.Bx(V(0, Top + 3.f, 0.95f), V(5.6f, 0.3f, 0.3f), kSilver, 0.9f, 0.3f);
	// RAM slots
	for (int32 i = 0; i < D.Extra; i++)
	{
		const float X = W * 0.27f + i * 1.3f;
		P.Bx(V(X, Top, 0.9f), V(0.95f, 13.7f, 0.8f), (i % 2) ? C(0.025f, 0.025f, 0.03f) : C(0.3f, 0.3f, 0.32f), 0.f, 0.5f);
		P.Bx(V(X, Top, 1.32f), V(0.2f, 12.8f, 0.06f), kGold, 1.f, 0.3f);
		P.Bx(V(X, Top - 6.9f, 1.05f), V(0.95f, 0.55f, 1.1f), C(0.8f, 0.8f, 0.82f), 0.f, 0.5f);
	}
	// PCI-e slots: x16 reinforced + x1 + x16
	P.Bx(V(-6.4f, 6.5f, 1.05f), V(8.9f, 1.15f, 1.1f), C(0.02f, 0.02f, 0.025f), 0.f, 0.5f);
	P.Bx(V(-6.4f, 6.5f, 1.62f), V(8.2f, 0.25f, 0.06f), kGold, 1.f, 0.3f);
	P.Bx(V(-6.4f, 5.85f, 1.15f), V(8.9f, 0.16f, 1.3f), kSilver, 0.9f, 0.3f);
	P.Bx(V(-6.4f, 7.15f, 1.15f), V(8.9f, 0.16f, 1.3f), kSilver, 0.9f, 0.3f);
	if (H > 20.f) P.Bx(V(-9.6f, 10.2f, 1.f), V(2.6f, 1.0f, 0.9f), C(0.02f, 0.02f, 0.025f), 0.f, 0.5f);
	if (H > 28.f) P.Bx(V(-6.4f, 12.9f, 1.f), V(8.9f, 1.0f, 0.9f), C(0.02f, 0.02f, 0.025f), 0.f, 0.5f);
	// M.2, chipset, power headers, SATA, battery
	P.Bx(V(-1.7f, H * 0.12f, 0.8f), V(0.8f, 2.4f, 0.7f), C(0.03f, 0.03f, 0.035f), 0.2f, 0.5f);
	P.Cy(V(-10.f, H * 0.12f, 0.8f), 0.7f, 0.6f, kGold, 1.f, 0.3f);
	P.Bx(V(W * 0.28f, H * 0.33f, 1.1f), V(5.f, 5.f, 1.4f), Sink, 0.8f, 0.4f);
	for (int32 k = 0; k < 5; k++) P.Bx(V(W * 0.28f, H * 0.33f - 1.8f + k * 0.9f, 1.82f), V(4.6f, 0.3f, 0.1f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	if (Tier >= 1) P.Bx(V(W * 0.28f, H * 0.33f, 1.84f), V(2.2f, 2.2f, 0.06f), Led, 0.f, 0.3f, 5.f);
	P.Bx(V(W * 0.5f - 0.9f, 1.f, 1.4f), V(1.4f, 6.2f, 2.0f), C(0.88f, 0.88f, 0.84f), 0.f, 0.5f);
	P.Bx(V(-W * 0.12f, -H * 0.5f + 0.9f, 1.2f), V(5.f, 1.5f, 2.f), C(0.02f, 0.02f, 0.022f), 0.f, 0.5f);
	for (int32 k = 0; k < 4; k++) P.Bx(V(W * 0.5f - 6.f + k * 1.1f, H * 0.5f - 1.2f, 0.9f), V(0.85f, 1.8f, 1.f), k < 2 ? C(0.02f, 0.02f, 0.022f) : C(0.8f, 0.1f, 0.05f), 0.f, 0.5f);
	P.Cy(V(1.4f, 3.7f, 0.85f), 2.f, 0.7f, kSilver, 0.9f, 0.3f);
	for (int32 k = 0; k < 6; k++) P.Cy(V((k % 2 ? 1 : -1) * (W * 0.5f - 0.9f), (k / 2 - 1) * (H * 0.5f - 1.2f), 0.55f), 0.7f, 0.2f, kSilver, 1.f, 0.3f);
}

static void BuildServerHeatsink(FPrimBatch& B, const FTransform& F)
{
	FPaint P(B, F);
	const C Al(0.66f, 0.68f, 0.71f);
	P.Bx(V(0, 0, 0.5f), V(9.4f, 11.6f, 1.f), C(0.72f, 0.42f, 0.2f), 1.f, 0.3f);
	for (int32 k = 0; k < 22; k++)
		P.Bx(V(-4.5f + k * 9.f / 21.f, 0, 5.2f), V(0.16f, 11.f, 8.4f), Al, 1.f, 0.32f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		P.Bx(V(0, s * 5.6f, 9.6f), V(9.4f, 0.5f, 0.5f), C(0.3f, 0.31f, 0.33f), 0.9f, 0.4f);
		for (int32 h = 0; h < 3; h++) P.Cy(V(-2.6f + h * 2.6f, s * 5.9f, 5.f), 0.8f, 9.f, C(0.72f, 0.42f, 0.2f), 1.f, 0.28f);
		for (int32 x = -1; x <= 1; x += 2)
		{
			P.Cy(V(x * 5.3f, s * 5.f, 1.3f), 1.2f, 2.6f, kSilver, 1.f, 0.3f);
			P.Cy(V(x * 5.3f, s * 5.f, 2.8f), 1.6f, 0.5f, C(0.9f, 0.45f, 0.05f), 0.3f, 0.4f);
		}
	}
}

static void BuildNodeChassis(FPrimBatch& B, const FTransform& F, bool bFull)
{
	FPaint P(B, F);
	const C Steel(0.5f, 0.52f, 0.55f), Dark(0.025f, 0.027f, 0.032f), Hole(0.003f, 0.003f, 0.004f);
	P.Bx(V(0, 0, 0.5f), V(44.f, 70.f, 1.f), Steel, 0.9f, 0.42f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		P.Bx(V(s * 21.6f, 0, 8.8f), V(0.8f, 70.f, 17.6f), Steel, 0.9f, 0.42f);
		// slide rail
		P.Bx(V(s * 22.5f, -1.f, 8.8f), V(1.f, 64.f, 3.6f), C(0.7f, 0.72f, 0.75f), 1.f, 0.28f);
		for (int32 k = 0; k < 6; k++) P.Bx(V(s * 23.02f, -26.f + k * 10.f, 8.8f), V(0.1f, 4.f, 1.2f), Hole, 0.f, 0.8f);
		// rack ear with pull handle
		P.Bx(V(s * 23.3f, 34.7f, 8.8f), V(2.6f, 1.4f, 17.6f), Dark, 0.6f, 0.45f);
		P.Bx(V(s * 23.3f, 38.f, 8.8f), V(1.2f, 1.2f, 10.f), C(0.75f, 0.77f, 0.8f), 1.f, 0.25f);
		for (int32 z = -1; z <= 1; z += 2) P.Bx(V(s * 23.3f, 36.6f, 8.8f + z * 4.6f), V(1.2f, 3.6f, 1.f), C(0.75f, 0.77f, 0.8f), 1.f, 0.25f);
	}
	// rear wall: fan exhausts and power inlets
	P.Bx(V(0, -34.6f, 8.8f), V(44.f, 0.8f, 17.6f), Steel, 0.9f, 0.42f);
	for (int32 k = 0; k < 4; k++) P.Bx(V(-9.f + k * 6.f, -35.05f, 11.5f), V(5.f, 0.15f, 8.f), Hole, 0.f, 0.8f);
	// standoff tray for the board
	P.Bx(V(0, -20.f, 1.1f), V(24.8f, 30.8f, 0.2f), C(0.3f, 0.31f, 0.33f), 0.8f, 0.5f);
	// GPU riser cage
	P.Bx(V(0, -3.8f, 2.f), V(42.f, 0.9f, 2.f), Dark, 0.4f, 0.5f);
	P.Bx(V(0, 27.6f, 2.f), V(42.f, 0.9f, 2.f), Dark, 0.4f, 0.5f);
	for (int32 k = 0; k < 8; k++) P.Bx(V(-18.1f + k * 5.2f, 4.f, 1.2f), V(1.f, 9.f, 0.5f), C(0.75f, 0.55f, 0.12f), 1.f, 0.3f);
	// the cage behind the drive bays: a shelf with a divider between every two (NodeSlot() in TycoonActors.cpp puts the drives in)
	P.Bx(V(-2.7f, 29.9f, 9.2f), V(37.4f, 8.4f, 0.2f), C(0.3f, 0.31f, 0.33f), 0.8f, 0.5f);
	for (int32 k = 0; k < 9; k++) P.Bx(V(-20.9f + k * 4.55f, 29.9f, 10.4f), V(0.16f, 8.4f, 2.4f), C(0.3f, 0.31f, 0.33f), 0.8f, 0.5f);
	// front: a row of hot-swap drive bays over four fan intakes, controls down the right side
	const C Tray(0.075f, 0.08f, 0.09f), Latch(0.62f, 0.64f, 0.68f), Grille(0.28f, 0.29f, 0.32f);
	P.Bx(V(0, 34.7f, 8.8f), V(44.f, 1.2f, 17.6f), Dark, 0.5f, 0.45f);
	for (int32 k = 0; k < 8; k++)
	{
		const float X = -18.6f + k * 4.55f;
		P.Bx(V(X, 35.4f, 13.f), V(4.1f, 0.35f, 7.6f), Tray, 0.6f, 0.5f);
		for (int32 r = 0; r < 4; r++) P.Bx(V(X, 35.62f, 11.3f + r * 1.05f), V(2.9f, 0.12f, 0.42f), Hole, 0.f, 0.8f);
		P.Bx(V(X, 35.68f, 15.5f), V(3.2f, 0.3f, 1.25f), Latch, 1.f, 0.3f);
		P.Bx(V(X + 0.95f, 35.88f, 15.5f), V(0.8f, 0.14f, 0.65f), C(0.95f, 0.32f, 0.02f), 0.f, 0.45f);
		P.Bx(V(X - 1.3f, 35.64f, 10.f), V(0.5f, 0.14f, 0.5f), C(0.02f, 0.05f, 0.03f), 0.f, 0.3f);
	}
	for (int32 k = 0; k < 4; k++)
	{
		const float X = -15.8f + k * 9.1f;
		P.CyY(V(X, 35.38f, 4.6f), 8.f, 0.3f, Grille, 0.9f, 0.4f);
		P.CyY(V(X, 35.48f, 4.6f), 7.2f, 0.3f, Hole, 0.f, 0.85f);
		for (int32 s = 0; s < 4; s++)
			P.Bx(V(X, 35.72f, 4.6f), V(7.6f, 0.14f, 0.28f), Grille, 0.9f, 0.4f, 0.f, FRotator(s * 45.f, 0, 0));
		P.CyY(V(X, 35.78f, 4.6f), 2.2f, 0.2f, Tray, 0.6f, 0.45f);
	}
	// power button, health lights and the service tag
	P.CyY(V(19.95f, 35.45f, 15.3f), 1.9f, 0.3f, Latch, 1.f, 0.25f);
	P.CyY(V(19.95f, 35.62f, 15.3f), 1.2f, 0.22f, C(0.02f, 0.05f, 0.03f), 0.f, 0.3f);
	for (int32 k = 0; k < 3; k++)
		P.Bx(V(19.95f, 35.45f, 11.8f - k * 1.7f), V(0.85f, 0.3f, 0.85f), k == 2 ? C(0.01f, 0.03f, 0.06f) : C(0.02f, 0.05f, 0.03f), 0.f, 0.3f);
	for (int32 k = 0; k < 2; k++)
		P.Bx(V(19.95f, 35.45f, 5.6f - k * 1.7f), V(1.7f, 0.3f, 0.75f), Hole, 0.f, 0.8f);
	P.Bx(V(19.95f, 35.45f, 1.5f), V(2.2f, 0.25f, 1.3f), C(0.9f, 0.9f, 0.88f), 0.f, 0.5f);
	if (bFull)
	{
		P.Bx(V(0, 0, 17.3f), V(44.f, 70.f, 0.6f), Steel, 0.9f, 0.38f);
		for (int32 k = 0; k < 12; k++) P.Bx(V(0, -31.f + k * 1.8f, 17.65f), V(32.f, 0.7f, 0.12f), Hole, 0.f, 0.8f);
		P.Bx(V(0, 14.f, 17.65f), V(20.f, 11.f, 0.1f), C(0.9f, 0.9f, 0.88f), 0.f, 0.5f);
		P.Bx(V(0, 17.f, 17.72f), V(16.f, 1.6f, 0.08f), C(0.35f, 0.9f, 0.05f), 0.f, 0.5f);
		P.Bx(V(-2.f, 12.f, 17.72f), V(12.f, 0.7f, 0.08f), C(0.1f, 0.1f, 0.1f), 0.f, 0.5f);
	}
}

static void BuildRackFrame(FPrimBatch& B, const FTransform& F)
{
	FPaint P(B, F);
	const C Body(0.018f, 0.02f, 0.024f), Skin(0.035f, 0.038f, 0.045f), Rail(0.6f, 0.62f, 0.65f), Hole(0.003f, 0.003f, 0.004f);
	P.Bx(V(0, 0, 4.f), V(60.f, 90.f, 8.f), Body, 0.6f, 0.45f);
	P.Bx(V(0, 0, 197.f), V(60.f, 90.f, 6.f), Body, 0.6f, 0.45f);
	for (int32 sx = -1; sx <= 1; sx += 2)
	{
		for (int32 sy = -1; sy <= 1; sy += 2)
		{
			P.Bx(V(sx * 28.f, sy * 43.f, 101.f), V(4.f, 4.f, 188.f), Body, 0.6f, 0.45f);
			P.Cy(V(sx * 25.f, sy * 39.f, -0.5f), 5.f, 1.f, Hole, 0.f, 0.8f);
		}
		// side panels with a pressed line
		P.Bx(V(sx * 29.4f, 0, 101.f), V(1.2f, 82.f, 186.f), Skin, 0.6f, 0.4f);
		P.Bx(V(sx * 30.05f, 0, 101.f), V(0.2f, 72.f, 1.f), Hole, 0.f, 0.7f);
		// mounting rail with square holes
		P.Bx(V(sx * 25.f, 41.6f, 101.f), V(2.6f, 1.6f, 184.f), Rail, 1.f, 0.32f);
		for (int32 k = 0; k < 40; k++) P.Bx(V(sx * 25.f, 42.5f, 12.f + k * 4.5f), V(1.1f, 0.25f, 1.1f), Hole, 0.f, 0.8f);
		// ledges the nodes sit on
		for (int32 k = 0; k < 8; k++) P.Bx(V(sx * 23.9f, 6.f, 9.4f + k * 19.6f), V(2.4f, 68.f, 1.f), Rail * 0.55f, 0.9f, 0.45f);
	}
	// perforated rear door
	P.Bx(V(0, -44.3f, 101.f), V(52.f, 1.2f, 186.f), Skin, 0.6f, 0.5f);
	for (int32 r = 0; r < 34; r++)
		for (int32 c = 0; c < 9; c++)
			P.Bx(V(-20.f + c * 5.f, -43.55f, 16.f + r * 5.2f), V(3.2f, 0.3f, 3.2f), Hole, 0.f, 0.8f);
	// orange power strip down the right front
	P.Bx(V(28.2f, 45.6f, 101.f), V(3.4f, 2.2f, 172.f), C(0.95f, 0.32f, 0.02f), 0.2f, 0.45f);
	for (int32 k = 0; k < 16; k++) P.Bx(V(28.2f, 46.8f, 22.f + k * 10.4f), V(2.2f, 0.3f, 3.6f), Hole, 0.f, 0.7f);
	// cable channel down the left front
	P.Bx(V(-28.2f, 45.3f, 101.f), V(3.4f, 1.6f, 172.f), C(0.06f, 0.065f, 0.075f), 0.4f, 0.5f);
	for (int32 k = 0; k < 16; k++) P.Bx(V(-28.2f, 46.4f, 22.f + k * 10.4f), V(3.8f, 1.f, 0.9f), C(0.12f, 0.13f, 0.15f), 0.4f, 0.5f);
	// header
	P.Bx(V(0, 45.3f, 197.f), V(34.f, 0.8f, 1.2f), C(0.55f, 0.85f, 1.f), 0.f, 0.3f, 3.f);
}

static void BuildSwitch(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	FPaint P(B, F);
	const bool bFast = D.Id == TEXT("net_switch_100"), bIb = D.Id == TEXT("net_switch_ib");
	const C Body = bFast ? C(0.04f, 0.13f, 0.36f) : bIb ? C(0.035f, 0.035f, 0.04f) : C(0.16f, 0.17f, 0.19f), Hole(0.004f, 0.004f, 0.005f);
	const C Led = bFast ? C(0.1f, 0.7f, 1.f) : bIb ? C(1.f, 0.55f, 0.02f) : C(0.1f, 1.f, 0.3f);
	if (bFast || bIb) P.Bx(V(0, 0, 4.45f), V(44.f, 2.4f, 0.2f), Led, 0.f, 0.4f, 2.5f);
	P.Bx(V(0, 0, 2.2f), V(44.f, 28.f, 4.4f), Body, 0.7f, 0.4f);
	for (int32 k = 0; k < 10; k++) P.Bx(V(0, -10.f + k * 1.6f, 4.46f), V(30.f, 0.6f, 0.12f), Hole, 0.f, 0.8f);
	P.Bx(V(0, 14.2f, 2.2f), V(44.f, 0.6f, 4.4f), C(0.03f, 0.035f, 0.045f), 0.5f, 0.45f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		P.Bx(V(s * 23.2f, 13.9f, 2.2f), V(2.6f, 1.2f, 4.4f), C(0.6f, 0.62f, 0.65f), 1.f, 0.3f);
		P.Cy(V(s * 23.2f, 14.f, 4.5f), 1.f, 0.2f, Hole, 0.f, 0.8f);
	}
	for (int32 r = 0; r < 2; r++)
		for (int32 c = 0; c < 24; c++)
		{
			const float X = -15.5f + c * 1.38f + (c / 6) * 0.9f;
			P.Bx(V(X, 14.6f, 1.25f + r * 1.75f), V(1.05f, 0.3f, 1.05f), C(0.45f, 0.47f, 0.5f), 1.f, 0.35f);
			P.Bx(V(X, 14.78f, 1.2f + r * 1.75f), V(0.8f, 0.2f, 0.75f), Hole, 0.f, 0.8f);
			if ((c + r) % 3 != 1) P.Bx(V(X + 0.3f, 14.84f, 1.82f + r * 1.75f), V(0.28f, 0.2f, 0.2f), Led, 0.f, 0.3f, 8.f);
		}
	P.Bx(V(-19.4f, 14.6f, 2.2f), V(3.6f, 0.3f, 1.2f), C(0.1f, 0.5f, 1.f), 0.f, 0.3f, 3.f);
}

static void BuildCooler(FPrimBatch& B, const FPartDef& D, const FTransform& F, bool bFull)
{
	if (D.Tag1 == TEXT("Server")) { BuildServerHeatsink(B, F); return; }
	{
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("led"), HashColor(D.Id, 0.9f, 1.f));
		const bool bAio = D.Name.Contains(TEXT("AIO"));
		const TCHAR* Nm = bAio ? TEXT("SM_COOL_AIO") : D.Watts <= 70.f ? TEXT("SM_COOL_STOCK") : D.Watts >= 200.f ? TEXT("SM_COOL_DUAL") : TEXT("SM_COOL_TOWER");
		if (Mesh(B, Nm, F, T))
		{
			if (bAio && bFull) Mesh(B, D.Watts >= 300.f ? TEXT("SM_RAD_3") : TEXT("SM_RAD_2"), FTransform(FRotator::ZeroRotator, FVector(-12.f - (D.Watts >= 300.f ? 20.f : 14.f), 0, 0)) * F, T);
			return;
		}
	}
	FPaint P(B, F);
	const C Led = HashColor(D.Id, 0.9f, 1.f);
	if (D.Name.Contains(TEXT("AIO")))
	{
		P.Bx(V(0, 0, 0.2f), V(7.8f, 7.8f, 0.4f), C(0.7f, 0.5f, 0.2f), 1.f, 0.3f);
		P.Cy(V(0, 0, 2.5f), 7.2f, 4.2f, C(0.02f, 0.02f, 0.025f), 0.6f, 0.35f);
		P.Cy(V(0, 0, 4.66f), 6.4f, 0.12f, C(0.03f, 0.03f, 0.04f), 0.9f, 0.1f);
		P.Cy(V(0, 0, 4.76f), 5.2f, 0.1f, Led, 0.f, 0.3f, 5.f);
		P.Cy(V(0, 0, 4.82f), 3.6f, 0.1f, C(0.01f, 0.01f, 0.012f), 0.9f, 0.1f);
		P.CyX(V(-4.5f, 1.5f, 2.f), 1.3f, 4.f, C(0.015f, 0.015f, 0.017f), 0.f, 0.7f);
		P.CyX(V(-4.5f, -1.5f, 2.f), 1.3f, 4.f, C(0.015f, 0.015f, 0.017f), 0.f, 0.7f);
		if (bFull) BuildRadiatorVisual(B, D, FTransform(FRotator::ZeroRotator, FVector(-12.f - (D.Watts >= 300.f ? 20.f : 14.f), 0, 0)) * F);
	}
	else if (D.Watts <= 70.f)
	{
		P.Cy(V(0, 0, 0.5f), 9.f, 1.f, C(0.45f, 0.45f, 0.48f), 0.9f, 0.4f);
		for (int32 k = 0; k < 20; k++)
			P.Bx(V(FMath::Cos(k * PI / 10.f) * 4.f, FMath::Sin(k * PI / 10.f) * 4.f, 1.7f), V(1.3f, 0.12f, 1.4f), C(0.5f, 0.5f, 0.53f), 0.9f, 0.4f, 0.f, FRotator(0, k * 18.f, 0));
		P.Cy(V(0, 0, 1.5f), 6.6f, 1.2f, C(0.02f, 0.02f, 0.022f), 0.4f, 0.5f);
		Fan(P, V(0, 0, 2.1f), 3.3f, FRotator::ZeroRotator, C(0.07f, 0.07f, 0.075f), Led, false, 7);
	}
	else
	{
		const bool bDual = D.Watts >= 200.f;
		const float Tall = bDual ? 16.f : 14.5f;
		const float Wd = bDual ? 12.f : 10.f;
		P.Bx(V(-0.5f, 0, 0.6f), V(8.5f, 7.5f, 1.2f), C(0.55f, 0.56f, 0.58f), 1.f, 0.3f);
		for (int32 h = 0; h < 5; h++)
			P.Cy(V(-3.f + h * 1.5f, h % 2 ? 1.f : -1.f, Tall * 0.5f), 0.6f, Tall, C(0.7f, 0.42f, 0.2f), 1.f, 0.3f);
		const int32 Fn = 20;
		for (int32 k = 0; k < Fn; k++)
			P.Bx(V(-5.2f + k * 0.45f, 0, 1.2f + (Tall - 1.2f) * 0.5f), V(0.1f, Wd, Tall - 1.2f), C(0.62f, 0.63f, 0.66f), 1.f, 0.35f);
		P.Bx(V(-1.1f, 0, Tall + 0.2f), V(9.5f, Wd, 0.4f), C(0.02f, 0.02f, 0.024f), 0.5f, 0.4f);
		P.Bx(V(-1.1f, 0, Tall + 0.42f), V(6.f, 0.4f, 0.06f), Led, 0.f, 0.3f, 4.f);
		SquareFan(P, V(4.9f, 0, Tall * 0.5f + 0.4f), 12.f, FRotator(90, 0, 0), Led, true);
		if (bDual) SquareFan(P, V(-6.5f, 0, Tall * 0.5f + 0.4f), 12.f, FRotator(90, 0, 0), Led, true);
	}
}

static void BuildRam(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	{
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("spr"), HashColor(D.Id, 0.55f, 0.35f));
		T.Add(TEXT("led"), D.Extra >= 16 ? HashColor(D.Id, 0.9f, 1.f) : HashColor(D.Id, 0.4f, 0.5f));
		if (Mesh(B, D.Tag2 == TEXT("ECC") ? TEXT("SM_RAM_SRV") : TEXT("SM_RAM"), F, T)) return;
	}
	FPaint P(B, F);
	const C Spread = HashColor(D.Id, 0.55f, 0.35f);
	const C Led = HashColor(D.Id, 0.9f, 1.f);
	P.Bx(V(0, 0, 0), V(13.3f, 3.1f, 0.18f), C(0.01f, 0.06f, 0.025f), 0.1f, 0.5f);
	P.Bx(V(0, -1.46f, 0), V(12.7f, 0.2f, 0.2f), kGold, 1.f, 0.28f);
	P.Bx(V(-1.3f, -1.46f, 0), V(0.3f, 0.3f, 0.26f), C(0.01f, 0.03f, 0.015f), 0.f, 0.6f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		P.Bx(V(-0.1f, 0.15f, s * 0.255f), V(12.9f, 2.6f, 0.2f), Spread, 0.85f, 0.3f);
		P.Bx(V(-0.1f, 0.18f, s * 0.37f), V(9.f, 0.5f, 0.05f), kSilver, 0.9f, 0.3f);
		P.Bx(V(-0.1f, -0.6f, s * 0.37f), V(5.f, 0.3f, 0.05f), C(0.02f, 0.02f, 0.025f), 0.3f, 0.4f);
	}
	P.Bx(V(-0.1f, 1.5f, 0), V(12.9f, 0.18f, 0.66f), Spread * 0.7f, 0.85f, 0.3f);
	if (D.Extra >= 16) P.Bx(V(-0.1f, 1.59f, 0), V(12.4f, 0.08f, 0.5f), Led, 0.f, 0.3f, 6.f);
	else P.Bx(V(-0.1f, 1.59f, 0), V(12.4f, 0.08f, 0.5f), Spread * 1.5f, 0.5f, 0.4f);
}

static void BuildStorage(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	{
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("led"), HashColor(D.Id, 0.8f, 0.9f));
		if (Mesh(B, D.Tag2 == TEXT("Server") ? TEXT("SM_SSD_SRV") : D.Tag1 == TEXT("NVMe") ? TEXT("SM_NVME") : D.Tag1 == TEXT("SATA") ? TEXT("SM_SATA") : TEXT("SM_HDD"), F, T)) return;
	}
	FPaint P(B, F);
	const C Led = HashColor(D.Id, 0.8f, 0.9f);
	if (D.Tag1 == TEXT("NVMe"))
	{
		P.Bx(V(0, 0, 0.1f), V(8.f, 2.2f, 0.16f), C(0.01f, 0.07f, 0.03f), 0.1f, 0.5f);
		P.Bx(V(2.4f, 0, 0.23f), V(1.6f, 1.6f, 0.12f), C(0.02f, 0.02f, 0.024f), 0.5f, 0.4f);
		P.Bx(V(0.1f, 0, 0.23f), V(1.5f, 1.2f, 0.1f), C(0.02f, 0.02f, 0.024f), 0.5f, 0.4f);
		P.Bx(V(-1.8f, 0, 0.23f), V(1.5f, 1.2f, 0.1f), C(0.02f, 0.02f, 0.024f), 0.5f, 0.4f);
		P.Bx(V(0.5f, 0, 0.3f), V(5.2f, 1.9f, 0.04f), Led * 0.6f, 0.2f, 0.4f);
		P.Bx(V(-3.9f, 0, 0.1f), V(0.2f, 2.0f, 0.2f), kGold, 1.f, 0.3f);
	}
	else if (D.Tag1 == TEXT("SATA"))
	{
		P.Bx(V(0, 0, 0.35f), V(10.f, 6.98f, 0.7f), C(0.45f, 0.46f, 0.5f), 0.95f, 0.35f);
		P.Bx(V(-0.2f, 0, 0.71f), V(8.f, 5.2f, 0.04f), C(0.03f, 0.03f, 0.04f), 0.2f, 0.5f);
		P.Bx(V(-0.2f, 0, 0.73f), V(5.f, 1.f, 0.03f), Led, 0.f, 0.4f, 1.2f);
		P.Bx(V(5.f, 1.6f, 0.35f), V(0.4f, 1.6f, 0.4f), kBlack, 0.f, 0.5f);
		P.Bx(V(5.f, -1.4f, 0.35f), V(0.4f, 3.3f, 0.4f), kBlack, 0.f, 0.5f);
	}
	else
	{
		P.Bx(V(0, 0, 1.3f), V(14.7f, 10.1f, 2.6f), C(0.58f, 0.59f, 0.62f), 1.f, 0.38f);
		P.Bx(V(0, 0, 2.62f), V(14.7f, 10.1f, 0.06f), C(0.4f, 0.41f, 0.44f), 1.f, 0.3f);
		P.Bx(V(-0.8f, 0, 2.66f), V(8.5f, 6.8f, 0.03f), C(0.9f, 0.9f, 0.86f), 0.f, 0.5f);
		P.Bx(V(-0.8f, 1.4f, 2.7f), V(7.f, 0.7f, 0.02f), Led, 0.f, 0.5f);
		P.Bx(V(-0.8f, -0.2f, 2.7f), V(6.f, 0.2f, 0.02f), C(0.1f, 0.1f, 0.1f), 0.f, 0.5f);
		P.Bx(V(-0.8f, -1.2f, 2.7f), V(6.f, 0.2f, 0.02f), C(0.1f, 0.1f, 0.1f), 0.f, 0.5f);
		for (int32 k = 0; k < 4; k++) P.Cy(V((k % 2 ? 1 : -1) * 6.4f, (k / 2 ? 1 : -1) * 4.2f, 2.65f), 0.7f, 0.06f, C(0.25f, 0.25f, 0.27f), 1.f, 0.3f);
		P.Bx(V(7.3f, -1.1f, 1.f), V(0.15f, 3.2f, 0.8f), kBlack, 0.f, 0.5f);
		P.Bx(V(7.3f, 2.5f, 1.f), V(0.15f, 1.6f, 0.8f), kBlack, 0.f, 0.5f);
	}
}

static void BuildPsu(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	{
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("led"), HashColor(D.Id, 0.75f, 0.95f));
		T.Add(TEXT("gold"), D.Watts >= 1000.f ? C(0.85f, 0.85f, 0.9f) : D.Watts >= 750.f ? kGold : C(0.7f, 0.5f, 0.3f));
		if (Mesh(B, D.Tag2 == TEXT("Server") ? TEXT("SM_PSU_SRV") : TEXT("SM_PSU"), F, T)) return;
	}
	FPaint P(B, F);
	const C Led = HashColor(D.Id, 0.75f, 0.95f);
	const C Body(0.02f, 0.021f, 0.024f);
	P.Bx(V(0, 0, 4.3f), V(15.f, 14.f, 8.6f), Body, 0.55f, 0.5f);
	P.Bx(V(0, 0, 8.62f), V(14.6f, 13.6f, 0.1f), C(0.035f, 0.036f, 0.04f), 0.5f, 0.5f);
	// fan grill with concentric rings
	P.Cy(V(1.f, 0, 8.7f), 12.6f, 0.06f, C(0.005f, 0.005f, 0.006f), 0.2f, 0.6f);
	for (int32 k = 0; k < 4; k++)
		P.Cy(V(1.f, 0, 8.74f + k * 0.015f), 12.f - k * 3.f, 0.05f, (k % 2) ? C(0.01f, 0.01f, 0.012f) : C(0.3f, 0.3f, 0.32f), 0.8f, 0.4f);
	P.Cy(V(1.f, 0, 8.8f), 2.2f, 0.1f, C(0.15f, 0.15f, 0.17f), 0.8f, 0.4f);
	P.Bx(V(1.f, 0, 8.84f), V(12.4f, 0.35f, 0.06f), C(0.3f, 0.3f, 0.32f), 0.8f, 0.4f);
	P.Bx(V(1.f, 0, 8.84f), V(0.35f, 12.4f, 0.06f), C(0.3f, 0.3f, 0.32f), 0.8f, 0.4f);
	// rear plate: honeycomb, AC inlet, switch
	P.Bx(V(-7.55f, 0, 4.3f), V(0.2f, 13.8f, 8.4f), C(0.04f, 0.04f, 0.045f), 0.6f, 0.5f);
	for (int32 r = 0; r < 3; r++)
		for (int32 c = 0; c < 8; c++)
			P.Bx(V(-7.68f, -5.3f + c * 1.15f + (r % 2) * 0.5f, 1.3f + r * 1.7f), V(0.1f, 0.8f, 1.0f), C(0.003f, 0.003f, 0.004f), 0.f, 0.8f);
	P.Bx(V(-7.7f, 5.2f, 6.1f), V(0.3f, 3.6f, 2.5f), C(0.01f, 0.01f, 0.012f), 0.f, 0.6f);
	P.Bx(V(-7.8f, -5.4f, 6.1f), V(0.25f, 1.4f, 2.2f), C(0.9f, 0.9f, 0.9f), 0.f, 0.4f);
	P.Bx(V(-7.85f, -5.4f, 6.5f), V(0.1f, 0.9f, 0.8f), C(0.9f, 0.05f, 0.05f), 0.f, 0.4f);
	// modular output face with cables
	P.Bx(V(7.55f, 0, 4.3f), V(0.2f, 13.8f, 8.4f), C(0.03f, 0.03f, 0.034f), 0.5f, 0.5f);
	for (int32 r = 0; r < 2; r++)
		for (int32 c = 0; c < 6; c++)
			P.Bx(V(7.68f, -5.f + c * 1.9f, 2.2f + r * 3.2f), V(0.1f, 1.5f, 1.5f), (c % 2) ? C(0.01f, 0.01f, 0.012f) : C(0.2f, 0.2f, 0.22f), 0.f, 0.6f);
	for (int32 k = 0; k < 3; k++) P.Bx(V(11.f, -4.f + k * 3.5f, 1.4f), V(7.f, 1.1f, 0.4f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	P.Bx(V(11.f, 0, 6.f), V(7.f, 4.4f, 0.4f), C(0.01f, 0.01f, 0.012f), 0.f, 0.7f);
	// label sticker + efficiency badge
	P.Bx(V(0, 7.02f, 4.3f), V(9.f, 0.05f, 4.f), C(0.82f, 0.82f, 0.8f), 0.f, 0.5f);
	P.Bx(V(-1.f, 7.06f, 4.9f), V(5.f, 0.03f, 0.9f), Led, 0.f, 0.4f, 0.8f);
	P.Bx(V(-1.f, 7.06f, 3.5f), V(6.f, 0.03f, 0.4f), C(0.1f, 0.1f, 0.1f), 0.f, 0.5f);
	P.Bx(V(0, -7.02f, 4.3f), V(6.f, 0.05f, 2.2f), Led, 0.f, 0.4f, 0.5f);
	P.Cy(V(3.5f, 7.07f, 3.3f), 1.4f, 0.04f, D.Watts >= 1000.f ? C(0.85f, 0.85f, 0.9f) : D.Watts >= 750.f ? kGold : C(0.7f, 0.5f, 0.3f), 1.f, 0.3f);
}

static void BuildCpu(FPrimBatch& B, const FPartDef& D, const FTransform& F)
{
	if (Mesh(B, D.Tag1 == TEXT("Server") ? TEXT("SM_CPU_EPYC") : D.Vendor == TEXT("AMD") ? TEXT("SM_CPU_AMD") : TEXT("SM_CPU_INTEL"), F, TMap<FName, FLinearColor>())) return;
	FPaint P(B, F);
	const bool bAmd = D.Vendor == TEXT("AMD");
	P.Bx(V(0, 0, 0.1f), V(4.f, 4.f, 0.2f), bAmd ? C(0.015f, 0.075f, 0.03f) : C(0.02f, 0.11f, 0.055f), 0.15f, 0.45f);
	for (int32 k = 0; k < 8; k++)
	{
		const float A = k * 45.f;
		P.Bx(V(FMath::Cos(FMath::DegreesToRadians(A)) * 1.8f, FMath::Sin(FMath::DegreesToRadians(A)) * 1.8f, 0.24f), V(0.3f, 0.2f, 0.12f), C(0.35f, 0.3f, 0.15f), 0.8f, 0.4f);
	}
	P.Bx(V(0, 0, 0.38f), V(2.9f, 2.9f, 0.28f), C(0.78f, 0.79f, 0.82f), 1.f, 0.22f);
	if (bAmd) { P.Bx(V(1.5f, 0, 0.38f), V(0.6f, 1.2f, 0.26f), C(0.78f, 0.79f, 0.82f), 1.f, 0.22f); P.Bx(V(-1.5f, 0, 0.38f), V(0.6f, 1.2f, 0.26f), C(0.78f, 0.79f, 0.82f), 1.f, 0.22f); }
	P.Bx(V(0, 0.4f, 0.53f), V(1.9f, 0.18f, 0.02f), C(0.1f, 0.1f, 0.1f), 0.5f, 0.5f);
	P.Bx(V(0, 0.05f, 0.53f), V(1.5f, 0.12f, 0.02f), C(0.1f, 0.1f, 0.1f), 0.5f, 0.5f);
	P.Bx(V(0, -0.35f, 0.53f), V(1.9f, 0.15f, 0.02f), bAmd ? C(0.9f, 0.3f, 0.05f) : C(0.1f, 0.4f, 0.9f), 0.5f, 0.3f);
	P.Bx(V(-1.75f, -1.75f, 0.22f), V(0.4f, 0.4f, 0.06f), kGold, 1.f, 0.3f, 0.f, FRotator(0, 45, 0));
	for (int32 k = 0; k < 8; k++) P.Bx(V(-1.4f + k * 0.4f, -2.05f, 0.1f), V(0.2f, 0.06f, 0.2f), kGold, 1.f, 0.3f);
}

static void BuildCase(FPrimBatch& B, const FPartDef& D, const FTransform& F, bool bFull)
{
	{
		const uint32 H2 = GetTypeHash(D.Id);
		const bool bW = (H2 % 3) == 0;
		TMap<FName, FLinearColor> T;
		T.Add(TEXT("led"), HashColor(D.Id, 0.85f, 1.f));
		if (bW) { T.Add(TEXT("body"), C(0.6f, 0.61f, 0.63f)); T.Add(TEXT("trim"), C(0.3f, 0.31f, 0.33f)); }
		if (D.Tag3 == TEXT("Open"))
		{
			if (Mesh(B, D.Extra >= 8 ? TEXT("SM_FRAME_8") : TEXT("SM_FRAME_6"), F, T)) return;
		}
		else
		{
			const int32 Fr = (H2 / 3) % 3;
			if (Mesh(B, Fr == 0 ? TEXT("SM_CASE_T0") : Fr == 1 ? TEXT("SM_CASE_T1") : TEXT("SM_CASE_T2"), F, T))
			{
				if (bFull) { if (bW) { T.Add(TEXT("trim"), C(0.25f, 0.26f, 0.28f)); } Mesh(B, TEXT("SM_CASE_PANEL"), F, T); }
				return;
			}
		}
	}
	FPaint P(B, F);
	const uint32 Hh = GetTypeHash(D.Id);
	if (D.Tag3 == TEXT("Open"))
	{
		const float L = 50.f + D.Extra * 6.f;
		const C Al(0.55f, 0.57f, 0.6f);
		for (int32 sx = -1; sx <= 1; sx += 2)
			for (int32 sy = -1; sy <= 1; sy += 2)
				P.Bx(V(sx * (L * 0.5f - 1.f), sy * 15.5f, 12.f), V(2.f, 2.f, 24.f), Al, 0.9f, 0.35f);
		P.Bx(V(0, 0, 5.2f), V(L, 34.f, 0.5f), C(0.12f, 0.12f, 0.13f), 0.8f, 0.45f);
		for (int32 sx = -1; sx <= 1; sx += 2)
			P.Bx(V(0, sx * 15.5f, 23.f), V(L, 2.f, 2.f), Al, 0.9f, 0.35f);
		for (int32 sy = -1; sy <= 1; sy += 2)
		{
			P.Bx(V(sy * (L * 0.5f - 1.f), 0, 23.f), V(2.f, 34.f, 2.f), Al, 0.9f, 0.35f);
			P.Bx(V(sy * (L * 0.5f - 1.f), 0, 6.f), V(2.f, 34.f, 2.f), Al, 0.9f, 0.35f);
		}
		for (int32 sx = -1; sx <= 1; sx += 2) P.Bx(V(0, sx * 15.5f, 6.f), V(L, 2.f, 2.f), Al, 0.9f, 0.35f);
		for (int32 x = 0; x < (int32)(L / 5.f) - 1; x++)
			for (int32 y = 0; y < 5; y++)
				P.Bx(V(-L * 0.5f + 5.f + x * 5.f, -10.f + y * 5.f, 5.5f), V(2.2f, 2.2f, 0.12f), C(0.01f, 0.01f, 0.012f), 0.f, 0.8f);
		for (int32 sx = -1; sx <= 1; sx += 2)
			for (int32 sy = -1; sy <= 1; sy += 2)
				P.Bx(V(sx * (L * 0.5f - 1.f), sy * 15.5f, -0.4f), V(3.f, 3.f, 0.8f), kBlack, 0.f, 0.9f);
		return;
	}
	const bool bWhite = (Hh % 3) == 0;
	const C Body = bWhite ? C(0.6f, 0.61f, 0.63f) : C(0.035f, 0.037f, 0.042f);
	const C Trim = bWhite ? C(0.3f, 0.31f, 0.33f) : C(0.012f, 0.012f, 0.014f);
	const C Led = HashColor(D.Id, 0.85f, 1.f);
	const int32 Front = (Hh / 3) % 3; // 0 mesh, 1 solid + strip, 2 RGB fans
	P.Bx(V(0, 0, 0.4f), V(45.f, 21.f, 0.8f), Body, 0.3f, 0.5f);
	P.Bx(V(0, 0, 45.6f), V(45.f, 21.f, 0.8f), Body, 0.3f, 0.5f);
	for (int32 k = 0; k < 6; k++) P.Bx(V(-14.f + k * 3.f, 0, 46.05f), V(1.f, 14.f, 0.12f), Trim, 0.f, 0.7f);
	P.Bx(V(0, -10.1f, 23.f), V(45.f, 0.8f, 46.f), Body, 0.3f, 0.5f);
	P.Bx(V(0, -9.62f, 23.f), V(44.f, 0.2f, 45.f), C(0.02f, 0.02f, 0.024f), 0.4f, 0.5f);
	P.Bx(V(-9.5f, -9.5f, 26.f), V(8.f, 0.2f, 8.f), C(0.005f, 0.005f, 0.006f), 0.f, 0.7f);
	// rear panel: fan, I/O, PCI covers
	P.Bx(V(-22.1f, 0, 23.f), V(0.8f, 21.f, 46.f), Body, 0.3f, 0.5f);
	P.Bx(V(-21.7f, -5.f, 34.f), V(0.2f, 8.f, 12.f), C(0.005f, 0.005f, 0.006f), 0.f, 0.8f);
	for (int32 k = 0; k < 7; k++) P.Bx(V(-21.95f, -2.5f, 10.f + k * 1.95f), V(0.2f, 12.f, 1.6f), C(0.02f, 0.02f, 0.024f), 0.5f, 0.5f);
	SquareFan(P, V(-20.4f, 3.5f, 36.f), 12.f, FRotator(-90, 0, 0), Led, true);
	// front
	P.Bx(V(22.1f, 0, 23.f), V(0.8f, 21.f, 46.f), Body, 0.3f, 0.5f);
	if (Front == 0)
	{
		P.Bx(V(22.55f, 0, 23.f), V(0.2f, 19.f, 43.f), C(0.004f, 0.004f, 0.005f), 0.f, 0.7f);
		for (int32 k = 0; k < 18; k++) P.Bx(V(22.7f, -8.5f + k, 23.f), V(0.1f, 0.18f, 41.f), C(0.04f, 0.04f, 0.045f), 0.3f, 0.6f);
	}
	else if (Front == 1)
	{
		P.Bx(V(22.55f, 0, 23.f), V(0.2f, 19.f, 43.f), Trim, 0.3f, 0.4f);
		P.Bx(V(22.7f, 8.f, 23.f), V(0.12f, 0.6f, 38.f), Led, 0.f, 0.3f, 3.f);
	}
	else
	{
		P.Bx(V(22.55f, 0, 23.f), V(0.2f, 19.f, 43.f), C(0.004f, 0.004f, 0.005f), 0.f, 0.7f);
		for (int32 k = 0; k < 3; k++) SquareFan(P, V(19.9f, 0, 11.f + k * 12.f), 12.f, FRotator(-90, 0, 0), Led, true);
	}
	P.Cy(V(22.5f, 6.5f, 44.f), 1.8f, 0.5f, kSilver, 0.9f, 0.3f);
	P.Bx(V(22.5f, 6.5f, 44.f), V(0.4f, 1.f, 0.6f), C(0.01f, 0.01f, 0.01f), 0.f, 0.5f);
	for (int32 k = 0; k < 2; k++) P.Bx(V(22.5f, 2.f + k * 1.5f, 44.f), V(0.4f, 1.1f, 0.5f), C(0.1f, 0.3f, 0.9f), 0.f, 0.5f);
	P.Bx(V(22.9f, -7.f, 4.f), V(0.2f, 8.f, 0.5f), Led, 0.f, 0.3f, 4.f);
	if (bFull)
	{
		// tempered glass panel (frame only) and PSU shroud
		const C Edge = bWhite ? C(0.25f, 0.26f, 0.28f) : C(0.01f, 0.01f, 0.012f);
		P.Bx(V(0, 10.55f, 45.f), V(45.f, 0.5f, 1.6f), Edge, 0.2f, 0.4f);
		P.Bx(V(0, 10.55f, 1.f), V(45.f, 0.5f, 1.6f), Edge, 0.2f, 0.4f);
		P.Bx(V(-21.7f, 10.55f, 23.f), V(1.6f, 0.5f, 46.f), Edge, 0.2f, 0.4f);
		P.Bx(V(21.7f, 10.55f, 23.f), V(1.6f, 0.5f, 46.f), Edge, 0.2f, 0.4f);
		P.Bx(V(-4.f, 0, 10.4f), V(36.f, 19.f, 0.7f), Body, 0.3f, 0.5f);
		P.Bx(V(14.f, 0, 10.4f), V(8.f, 19.f, 0.7f), Body, 0.3f, 0.5f);
		P.Bx(V(13.f, 9.6f, 6.f), V(0.3f, 0.3f, 8.f), Led, 0.f, 0.3f, 3.f);
		P.Bx(V(-2.f, 9.9f, 10.9f), V(24.f, 0.2f, 0.3f), Led, 0.f, 0.3f, 3.f);
	}
}

void BuildPartVisual(FPrimBatch& B, const FPartDef& D, const FTransform& F, bool bFull)
{
	switch (D.Cat)
	{
	case EPartCat::Case:
		if (D.Tag3 == TEXT("Node")) BuildNodeChassis(B, F, bFull);
		else BuildCase(B, D, F, bFull);
		break;
	case EPartCat::Rack:
		if (D.Tag3 == TEXT("Switch")) BuildSwitch(B, D, F);
		else if (D.Tag3 == TEXT("Liquid"))
		{
			// pump unit with its two hoses coiled on top
			FPaint P(B, F);
			P.Bx(V(0, 0, 9.f), V(48.f, 34.f, 18.f), C(0.07f, 0.08f, 0.1f), 0.5f, 0.45f);
			P.Bx(V(0, 17.3f, 12.f), V(30.f, 0.8f, 3.f), C(0.1f, 0.55f, 1.f), 0.f, 0.3f, 6.f);
			for (int32 k = 0; k < 3; k++)
			{
				P.Cy(V(-12.f, 0, 19.5f + k * 3.f), 20.f - k * 1.5f, 3.f, C(0.02f, 0.25f, 0.95f), 0.1f, 0.4f);
				P.Cy(V(12.f, 0, 19.5f + k * 3.f), 20.f - k * 1.5f, 3.f, C(0.85f, 0.05f, 0.02f), 0.1f, 0.4f);
			}
		}
		else BuildRackFrame(B, F);
		break;
	case EPartCat::Motherboard: BuildMotherboard(B, D, F); break;
	case EPartCat::CPU: BuildCpu(B, D, F); break;
	case EPartCat::Cooler: BuildCooler(B, D, F, bFull); break;
	case EPartCat::RAM: BuildRam(B, D, F); break;
	case EPartCat::Storage: BuildStorage(B, D, F); break;
	case EPartCat::GPU: BuildGpu(B, D, F); break;
	case EPartCat::PSU: BuildPsu(B, D, F); break;
	case EPartCat::Cable: BuildCableCoil(B, D, F); break;
	case EPartCat::Cooling:
	{
		// turned so the front faces the player like the other parts
		const FTransform R(FRotator(0, 90, 0));
		const TMap<FName, FLinearColor> None;
		if (D.Tag1 == TEXT("Strip")) B.AddMesh(TEXT("/Game/Props/SM_P_PowerStrip.SM_P_PowerStrip"), R * F, None);
		else if (D.Tag1 == TEXT("AC")) B.AddMesh(TEXT("/Game/Props/SM_P_WindowAC.SM_P_WindowAC"), FTransform(FVector(-12, 0, 0)) * R * F, None);
		else if (D.Tag1 == TEXT("FloorAC")) B.AddMesh(TEXT("/Game/Props/SM_P_FloorAC.SM_P_FloorAC"), R * F, None);
		else if (D.Id == TEXT("fan_drum")) B.AddMesh(TEXT("/Game/Props/SM_P_DrumFan.SM_P_DrumFan"), R * F, None), B.AddMesh(TEXT("/Game/Props/SM_P_DrumBlades.SM_P_DrumBlades"), FTransform(FVector(0, 0, 58)) * R * F, None);
		else
		{
			B.AddMesh(TEXT("/Game/Props/SM_P_BoxFan.SM_P_BoxFan"), R * F, None);
			B.AddMesh(TEXT("/Game/Props/SM_P_FanBlades.SM_P_FanBlades"), FTransform(FVector(1.5f, 0, 28)) * R * F, None);
		}
		break;
	}
	default: break;
	}
}
