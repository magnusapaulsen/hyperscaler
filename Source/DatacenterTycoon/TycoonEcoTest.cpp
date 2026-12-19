// -DtEcoTest: builds a typical machine for each line of work out of real parts and measures what it earns.
#include "TycoonGame.h"

namespace
{
	struct FRef
	{
		const TCHAR* Name;
		int32 Stage;
		int32 Path; // the job this machine is meant for
		TArray<FName> Parts; // first entry is the case
	};

	TArray<FName> Pc(const TCHAR* Cpu, const TCHAR* Gpu, const TCHAR* Ram, int32 Sticks, const TCHAR* Drive)
	{
		TArray<FName> P = {"case_mid", "mb_b450", FName(Cpu), "cool_212", FName(Drive), "psu_750", "cable_power_5", "cable_net_10"};
		for (int32 i = 0; i < Sticks; i++) P.Add(FName(Ram));
		if (Gpu) P.Add(FName(Gpu));
		return P;
	}
	TArray<FName> Rig(const TCHAR* Gpu)
	{
		TArray<FName> P = {"case_frame8", "mb_mining", "cpu_r5_3600", "cool_212", "ram_ddr4_8", "sto_2", "psu_1600", "psu_1600", "psu_1600", "cable_power_5", "cable_net_10"};
		for (int32 i = 0; i < 8; i++) P.Add(FName(Gpu));
		return P;
	}
	TArray<FName> Server(const TCHAR* Gpu)
	{
		TArray<FName> P = {"case_node", "mb_server", "cpu_epyc", "cool_sp5", "sto_6", "psu_srv", "psu_srv", "psu_srv"};
		for (int32 i = 0; i < 8; i++) P.Add("ram_ddr5_64");
		if (Gpu) for (int32 i = 0; i < 8; i++) P.Add(FName(Gpu));
		return P;
	}
}

void ATycoonGameMode::SetupEcoTest()
{
	AutoSteps.Add(TPair<float, TFunction<void()>>(3.f, [this]()
	{
		TArray<FRef> Refs = {
			{TEXT("garage hosting, Athlon"),        0, 0, {"case_mini", "mb_a320", "cpu_ath3000", "cool_stock", "ram_ddr4_16", "sto_2", "psu_450", "cable_power_5", "cable_net_10"}},
			{TEXT("garage crypto, RX 580"),         0, 2, Pc(TEXT("cpu_r5_3600"), TEXT("amd_rx580"), TEXT("ram_ddr4_8"), 1, TEXT("sto_2"))},
			{TEXT("garage rendering, RTX 3060"),    0, 1, Pc(TEXT("cpu_r5_5600"), TEXT("nv_rtx3060"), TEXT("ram_ddr4_16"), 1, TEXT("sto_2"))},
			{TEXT("warehouse hosting, 5700G"),      1, 0, Pc(TEXT("cpu_r7_5700g"), nullptr, TEXT("ram_ddr4_32"), 2, TEXT("sto_4"))},
			{TEXT("warehouse hosting, maxed 5950X"), 1, 0, Pc(TEXT("cpu_r9_5950x"), TEXT("nv_gtx1660s"), TEXT("ram_ddr4_32"), 4, TEXT("sto_4"))},
			{TEXT("warehouse crypto, 8x RX 580"),   1, 2, Rig(TEXT("amd_rx580"))},
			{TEXT("warehouse rendering, RTX 3070"), 1, 1, Pc(TEXT("cpu_r5_5600"), TEXT("nv_rtx3070"), TEXT("ram_ddr4_16"), 1, TEXT("sto_2"))},
			{TEXT("warehouse AI, RTX 3090"),        1, 3, Pc(TEXT("cpu_r5_5600"), TEXT("nv_rtx3090"), TEXT("ram_ddr4_16"), 2, TEXT("sto_4"))},
			{TEXT("datacenter hosting, EPYC"),      2, 0, Server(nullptr)},
			{TEXT("datacenter rendering, 8x 4090"), 2, 1, Server(TEXT("nv_rtx4090"))},
			{TEXT("datacenter rendering, 8x 5090"), 2, 1, Server(TEXT("nv_rtx5090"))},
			{TEXT("datacenter AI, 8x MI300X"),      2, 5, Server(TEXT("amd_mi300x"))},
			{TEXT("datacenter AI, 8x H100"),        2, 5, Server(TEXT("nv_h100"))},
		};
		Market = 1.f; Demand = 1.f;
		int32 Failed = 0;
		for (const FRef& R : Refs)
		{
			Stage = R.Stage;
			FBuildState B;
			B.Case = R.Parts[0];
			int32 Cost = 0;
			for (FName Id : R.Parts)
			{
				const FPartDef* D = FCatalog::Find(Id);
				check(D);
				Cost += D->Price;
				if (D->Cat != EPartCat::Case && D->Cat != EPartCat::Cable) B.Install(*D);
			}
			const FMachineStats S = B.Stats();
			float W = 0.f;
			const float Income = EvalWorkload(S, R.Path, W);
			const float Payback = Income > 0.f ? Cost / Income : -1.f;
			int32 Best = -1; float BestRate = 0.f;
			for (int32 i = 0; i < Workloads().Num(); i++)
			{
				float X = 0.f;
				const float Rate = EvalWorkload(S, i, X);
				if (Rate > BestRate) { BestRate = Rate; Best = i; }
			}
			const bool bOk = Income > 0.f && Payback > 60.f && Payback < 450.f && Best == R.Path;
			Failed += bOk ? 0 : 1;
			UE_LOG(LogTemp, Display, TEXT("[EcoTest] %s  %-30s cost $%6d  earns %7.1f/s  pays for itself in %3.0fs  best job: %s"),
				bOk ? TEXT("PASS") : TEXT("FAIL"), R.Name, Cost, Income, Payback, Best >= 0 ? Workloads()[Best].Name : TEXT("none"));
		}
		UE_LOG(LogTemp, Display, TEXT("[EcoTest] finished, %d out of line"), Failed);
		FPlatformMisc::RequestExit(false);
	}));
}
