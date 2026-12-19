#pragma once
#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

// Adds up where the time goes; -DtHall prints it.
namespace TyProf
{
	extern TMap<FString, double> Sum;
	struct FScope
	{
		const TCHAR* Name; double T;
		FScope(const TCHAR* N) : Name(N), T(FPlatformTime::Seconds()) {}
		~FScope() { Sum.FindOrAdd(Name) += FPlatformTime::Seconds() - T; }
	};
}
