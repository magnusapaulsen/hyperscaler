// The late game: training your own AI models, and how much internet bandwidth each line of work needs.
#pragma once

#include "CoreMinimal.h"
#include "TycoonTypes.h"

namespace TyLab
{
	// what a model is for. Customers of one kind mostly want your best one.
	enum { Text, Think, Image, Video, Audio, Agent, Omni, Final, Side, Kinds };
	const TCHAR* KindName(int32 Kind);
	const int32 Datas = 3, MaxRuns = 4, Themes = 8;

	// One model on the map. Arrows run from what it needs to what it makes possible; nodes nothing needs are dead ends.
	struct FNode
	{
		const TCHAR* Key;    // what the save file calls it
		const TCHAR* Job;    // what it is
		const TCHAR* Label;  // how big it is
		const TCHAR* Blurb;
		int32 Kind;
		double Cost;         // collecting the data, paid up front, with ordinary data
		int32 Servers;       // the fewest servers it can be trained on
		double Work;         // AI score x seconds until it can be released
		float Royalty;       // dollars per second once it is out, at quality 1
		const TCHAR* Needs[5];
		float X; int32 Y;    // where it sits on the map
		bool bMoe;           // can be a mixture of experts
	};
	const TArray<FNode>& Nodes();
	int32 Find(const FString& Key); // -1 if there is none
	bool IsEnd(int32 Node);         // nothing builds on it

	struct FData
	{
		const TCHAR* Name;
		const TCHAR* Text;
		float Cost, Work, Quality; // what it does to the numbers above
		const TCHAR* Needs;        // a model you must have released first, or null
	};
	const FData& Data(int32 Kind, int32 i);

	// a company to run: a name, a logo and a name for every model on the map
	struct FTheme
	{
		const TCHAR* Id;        // the laptop draws the logo that goes with it
		const TCHAR* Company;
		const TCHAR* Text;
		const TCHAR* Names[24]; // in the order of Nodes()
	};
	const FTheme& Theme(int32 i);

	// everything you choose before a run starts
	struct FPlan
	{
		int32 Node = 0, Data = 1;
		bool bMoe = false;
		FString Name;
		int32 Want = 0;      // servers it gets: 0 for every one that is free
		const FNode& N() const { return Nodes()[FMath::Clamp(Node, 0, Nodes().Num() - 1)]; }
		const FData& D() const { return TyLab::Data(N().Kind, Data); }
		double Cost() const { return N().Cost * D().Cost; }
		// only a few experts work on each word, so there is far less to calculate; but all of them have to fit in memory
		double Work() const { return N().Work * D().Work * (bMoe ? 0.4 : 1.0); }
		int32 Servers() const { return N().Servers * (bMoe ? 2 : 1); }
		float Pays() const { return N().Royalty * (bMoe ? 1.15f : 1.f); }
	};
	struct FRun : FPlan
	{
		double Done = 0.0;
		float Base = 1.f;   // quality it starts from: the data, and the models it was built on
		float Rate = 0.f;
		int32 Got = 0;      // servers working on it right now
		bool bTold = false;
	};
	struct FOut : FPlan
	{
		float Quality = 1.f;
		bool bOpen = false; // anyone can download it
	};
	// saves from before the map: a kind and a size
	int32 FromOld(int32 Kind, int32 Size);

	const int32 MinVramGB = 48;
	// releasing as soon as it works gives quality 1; training twice as long gives MaxQuality
	const float MaxQuality = 1.6f;
	float Quality(double Progress);
	// Open weights: you earn little on the model itself, but people build on it. That brings in helpers (faster training) and
	// customers for the rest. It also gives rivals something to copy, so your closed models that are no better lose customers.
	const float OpenPays = 0.25f, OpenFame = 0.07f, MaxFame = 0.42f, OpenHelp = 0.1f, MaxHelp = 0.6f, OpenHurts = 0.5f;
}

namespace TyNet
{
	// Gbps a racked server wants for a job (index into Workloads)
	float ServerNeeds(int32 Job);
	const float TrainingNeeds = 300.f;
	float SwitchGbps(FName SwitchId);
	// Mbps a PC on an ethernet cable wants for a job
	float PcNeeds(int32 Job);
	const int32 Plans = 3;
	int32 PlanMbps(int32 Stage, int32 Plan);
	int32 PlanCost(int32 Stage, int32 Plan);
	// share of their income machines make when they want Need and the link carries Cap
	float Factor(float Need, float Cap);
}
