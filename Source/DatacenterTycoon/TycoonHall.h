#pragma once

#include "CoreMinimal.h"

// Datacenter floor plan: four hot aisles, each with a row of rack spaces on either side.
namespace TyDC
{
	static const int32 Pods = 4, Spaces = 16;
	static const float Pitch = 75.f, FirstX = -530.f, AisleHalf = 75.f, RackHalfDepth = 45.f;
	static float PodY(int32 p) { return -900.f + p * 600.f; }
	// the trays in the hot aisles
	static const float TrayY = 33.f, TrayW = 30.f, TrayZ = 212.f;
	// loading docks along the +Y wall, and the bays server kits are stacked in (Y from that wall)
	static float DockX(int32 k) { return -750.f + k * 750.f; }
	static const int32 KitCols = 3, KitRows = 5, KitHigh = 3;
	static const float KitDX = 104.f, KitDY = 86.f;
	static float KitY(int32 Row) { return -190.f - Row * KitDY; }
	// workbenches along the -X wall, in the order engineers are hired
	static float BenchY(int32 i) { static const float Y[5] = {215.f, 525.f, -60.f, -920.f, -1180.f}; return Y[i % 5]; }
}
