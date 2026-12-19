#include "TycoonLate.h"
#include "TycoonGame.h"
#include "TycoonSound.h"
#include "EngineUtils.h"

namespace TyNet
{
	float ServerNeeds(int32 Job)
	{
		static const float N[] = {40.f, 20.f, 1.f, 60.f, 60.f, 150.f};
		return Job >= 0 && Job < UE_ARRAY_COUNT(N) ? N[Job] : 0.f;
	}

	float SwitchGbps(FName Id)
	{
		if (Id == TEXT("net_switch_ib")) return 3600.f;
		if (Id == TEXT("net_switch_100")) return 1600.f;
		return 400.f;
	}

	float PcNeeds(int32 Job)
	{
		static const float N[] = {200.f, 60.f, 5.f, 150.f, 150.f, 250.f};
		return Job >= 0 && Job < UE_ARRAY_COUNT(N) ? N[Job] : 0.f;
	}

	int32 PlanMbps(int32 Stage, int32 Plan)
	{
		static const int32 Base[3] = {1000, 3000, 10000};
		static const int32 Mul[Plans] = {1, 3, 10};
		return Base[FMath::Clamp(Stage, 0, 2)] * Mul[FMath::Clamp(Plan, 0, Plans - 1)];
	}

	int32 PlanCost(int32 Stage, int32 Plan)
	{
		static const int32 C[3][Plans] = {{0, 300, 1500}, {0, 2500, 12000}, {0, 10000, 40000}};
		return C[FMath::Clamp(Stage, 0, 2)][FMath::Clamp(Plan, 0, Plans - 1)];
	}

	float Factor(float Need, float Cap)
	{
		return Need <= Cap ? 1.f : FMath::Lerp(0.4f, 1.f, Cap / Need);
	}
}

// ---------------------------------------------------------------- the lab

bool ATycoonGameMode::TrainsOn(const APCBuildActor* M) const
{
	if (!M || !M->Rack || !M->Outlet || M->Outlet->bTripped || !M->Net) return false;
	const FMachineStats S = M->State.Stats();
	return S.GpuCount > 0 && S.AiScore > 0.f && S.MaxVramGB >= TyLab::MinVramGB;
}

int32 ATycoonGameMode::TrainReady() const
{
	return TrainCount;
}

const TyLab::FOut* ATycoonGameMode::BestModel(int32 Node) const
{
	const TyLab::FOut* Best = nullptr;
	for (const TyLab::FOut& M : Models)
		if (M.Node == Node && (!Best || M.Pays() * M.Quality > Best->Pays() * Best->Quality)) Best = &M;
	return Best;
}

bool ATycoonGameMode::HasNode(int32 Node) const
{
	if (Node < 0) return false;
	const TyLab::FNode& N = TyLab::Nodes()[Node];
	for (const TyLab::FOut& M : Models)
	{
		if (M.Node == Node) return true;
		// whoever has the big language model has the smaller ones (older saves could skip a size)
		if (N.Kind == TyLab::Text && M.N().Kind == TyLab::Text && M.N().Y > N.Y) return true;
	}
	return false;
}

bool ATycoonGameMode::NodeOpen(int32 Node) const
{
	for (const TCHAR* K : TyLab::Nodes()[Node].Needs) if (K && !HasNode(TyLab::Find(K))) return false;
	return true;
}

void ATycoonGameMode::StartCompany(int32 InTheme, const FString& InName)
{
	CompanyTheme = FMath::Clamp(InTheme, 0, TyLab::Themes - 1);
	Company = InName.TrimStartAndEnd().Left(28);
	if (Company.IsEmpty()) Company = TyLab::Theme(CompanyTheme).Company;
	TySfx::Play(GetWorld(), TEXT("coins"));
	Notify(FString::Printf(TEXT("%s is in business."), *Company));
}

float ATycoonGameMode::StartQuality(const TyLab::FPlan& P) const
{
	// what it is built on rubs off
	float Sum = 0.f; int32 N = 0;
	for (const TCHAR* K : P.N().Needs)
		if (const TyLab::FOut* B = K ? BestModel(TyLab::Find(K)) : nullptr) { Sum += B->Quality; N++; }
	return P.D().Quality * (N > 0 ? FMath::Sqrt(FMath::Clamp(Sum / N, 0.7f, 1.8f)) : 1.f);
}

int32 ATycoonGameMode::TrainFree(int32 Except) const
{
	// what is promised to the other runs; one that takes everything it can get still only has a right to its minimum
	int32 Busy = 0;
	for (int32 i = 0; i < Runs.Num(); i++) if (i != Except) Busy += FMath::Max(Runs[i].Want, Runs[i].Servers());
	return FMath::Max(0, TrainCount - Busy);
}

FString ATycoonGameMode::WhyNotTrain(const TyLab::FPlan& P) const
{
	if (Stage < 2) return TEXT("Training takes racks full of servers. Move into the datacenter first.");
	if (Company.IsEmpty()) return TEXT("Start your company first.");
	for (const TCHAR* K : P.N().Needs)
		if (K && !HasNode(TyLab::Find(K))) return FString::Printf(TEXT("Release %s first."), *NodeName(TyLab::Find(K)));
	if (Runs.Num() >= TyLab::MaxRuns) return FString::Printf(TEXT("You can have %d runs going at once."), TyLab::MaxRuns);
	if (P.D().Needs && !HasNode(TyLab::Find(P.D().Needs))) return FString::Printf(TEXT("\"%s\" needs %s first."), P.D().Name, *NodeName(TyLab::Find(P.D().Needs)));
	const int32 Free = TrainFree();
	const int32 Need = FMath::Max(P.Servers(), P.Want);
	if (Free < Need)
		return Runs.Num() > 0 ? FString::Printf(TEXT("It needs %d servers. You have %d that aren't on another run."), Need, Free)
			: FString::Printf(TEXT("It needs %d server%s in racks, online, with 48 GB cards or bigger. You have %d."), Need, Need == 1 ? TEXT("") : TEXT("s"), Free);
	if (Cash < P.Cost()) return FString::Printf(TEXT("The data costs $%.0f more than you have."), P.Cost() - Cash);
	return FString();
}

bool ATycoonGameMode::StartTraining(const TyLab::FPlan& P)
{
	const FString Why = WhyNotTrain(P);
	if (!Why.IsEmpty()) { TySfx::Play(GetWorld(), TEXT("error")); Notify(Why); return false; }
	Cash -= P.Cost();
	TyLab::FRun R;
	(TyLab::FPlan&)R = P;
	if (R.Name.IsEmpty()) R.Name = FreshModelName(P);
	R.bMoe &= R.N().bMoe;
	R.Base = StartQuality(P);
	Runs.Add(R);
	TySfx::Play(GetWorld(), TEXT("order"));
	Notify(FString::Printf(TEXT("Training started: %s."), *R.Name));
	return true;
}

FString ATycoonGameMode::NodeName(int32 Node) const
{
	return Node < 0 ? FString() : FString(TyLab::Theme(CompanyTheme).Names[FMath::Clamp(Node, 0, TyLab::Nodes().Num() - 1)]);
}

FString ATycoonGameMode::FreshModelName(const TyLab::FPlan& P) const
{
	const FString Stem = NodeName(P.Node);
	// numbered like the real ones: the second Thor is Thor 2
	int32 Had = 0;
	for (const TyLab::FOut& M : Models) Had += M.Node == P.Node ? 1 : 0;
	for (const TyLab::FRun& M : Runs) Had += M.Node == P.Node ? 1 : 0;
	return Had == 0 ? Stem : FString::Printf(TEXT("%s %d"), *Stem, Had + 1);
}

bool ATycoonGameMode::ReleaseModel(int32 i, bool bOpen)
{
	if (!Runs.IsValidIndex(i)) return false;
	const TyLab::FRun R = Runs[i];
	const double Progress = R.Done / R.Work();
	if (Progress < 1.0) return false;
	TyLab::FOut M;
	(TyLab::FPlan&)M = R;
	M.Quality = R.Base * TyLab::Quality(Progress);
	M.bOpen = bOpen;
	TArray<bool> Was;
	for (int32 n = 0; n < TyLab::Nodes().Num(); n++) Was.Add(NodeOpen(n));
	Runs.RemoveAt(i);
	Models.Add(M);
	TySfx::Play(GetWorld(), TEXT("coins"));
	FString New;
	for (int32 n = 0; n < TyLab::Nodes().Num(); n++)
		if (!Was[n] && NodeOpen(n)) New += (New.IsEmpty() ? TEXT("") : TEXT(", ")) + NodeName(n);
	Notify(FString::Printf(TEXT("%s is out%s.%s"), *M.Name, bOpen ? TEXT(" for everyone to download") : TEXT(""), New.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" You can now train %s."), *New)));
	return true;
}

bool ATycoonGameMode::OpenModel(int32 i)
{
	if (!Models.IsValidIndex(i) || Models[i].bOpen) return false;
	Models[i].bOpen = true;
	TySfx::Play(GetWorld(), TEXT("coins"));
	Notify(FString::Printf(TEXT("Anyone can download %s now."), *Models[i].Name));
	return true;
}

bool ATycoonGameMode::CancelRun(int32 i)
{
	if (!Runs.IsValidIndex(i)) return false;
	Notify(FString::Printf(TEXT("You stopped training %s."), *Runs[i].Name));
	Runs.RemoveAt(i);
	return true;
}

// how many different models you have given away; another version of the same one changes nothing
int32 ATycoonGameMode::OpenCount() const
{
	TSet<int32> Open;
	for (const TyLab::FOut& M : Models) if (M.bOpen) Open.Add(M.Node);
	return Open.Num();
}

float ATycoonGameMode::Fame() const { return FMath::Min(OpenCount() * TyLab::OpenFame, TyLab::MaxFame); }
float ATycoonGameMode::Helpers() const { return FMath::Min(OpenCount() * TyLab::OpenHelp, TyLab::MaxHelp); }

bool ATycoonGameMode::Undercut(int32 i) const
{
	if (Models[i].bOpen) return false;
	const TyLab::FOut& M = Models[i];
	for (const TyLab::FOut& O : Models)
		if (O.bOpen && O.N().Kind == M.N().Kind && (M.N().Kind != TyLab::Side || O.Node == M.Node) && O.Pays() >= M.Pays()) return true;
	return false;
}

// Customers of one kind mostly want the best one: your second best earns half of what it could, the next a quarter, and so on.
float ATycoonGameMode::ModelEarns(int32 i) const
{
	auto Worth = [](const TyLab::FOut& M) { return M.Pays() * M.Quality * (M.bOpen ? TyLab::OpenPays : 1.f); };
	const float Mine = Worth(Models[i]);
	const bool bSide = Models[i].N().Kind == TyLab::Side;
	int32 Better = 0;
	for (int32 k = 0; k < Models.Num(); k++)
		if (k != i && (bSide ? Models[k].Node == Models[i].Node : Models[k].N().Kind == Models[i].N().Kind) && (Worth(Models[k]) > Mine || (Worth(Models[k]) == Mine && k < i))) Better++;
	return Mine * FMath::Pow(0.5f, (float)Better) * (Undercut(i) ? TyLab::OpenHurts : 1.f) * (1.f + Fame());
}

float ATycoonGameMode::Royalties() const
{
	float Sum = 0.f;
	for (int32 i = 0; i < Models.Num(); i++) Sum += ModelEarns(i);
	return Sum;
}

// Shares the servers out between the runs: first what each one was promised, then the rest to those that take all they can get.
void ATycoonGameMode::ShareServers()
{
	int32 Left = TrainCount, Greedy = 0;
	for (TyLab::FRun& R : Runs)
	{
		const int32 Min = R.Servers();
		R.Got = Left >= Min ? FMath::Min(Left, FMath::Max(R.Want, Min)) : 0; // too few and it waits
		Left -= R.Got;
		Greedy += R.Want == 0 && R.Got > 0 ? 1 : 0;
	}
	for (TyLab::FRun& R : Runs)
		if (R.Want == 0 && R.Got > 0) { const int32 More = Left / Greedy--; R.Got += More; Left -= More; }
	TrainTake = TrainCount - Left;
}

void ATycoonGameMode::TickTraining(float DT, float AllRate)
{
	TrainRate = 0.f;
	AllRate *= 1.f + Helpers();
	for (TyLab::FRun& R : Runs)
	{
		// twice the servers is twice the speed
		R.Rate = TrainServers > 0 ? AllRate * R.Got / FMath::Max(TrainServers, TrainTake) : 0.f;
		TrainRate += R.Rate;
		R.Done = FMath::Min(R.Done + (double)R.Rate * DT, R.Work() * 2.0);
		if (!R.bTold && R.Done >= R.Work())
		{
			R.bTold = true;
			Notify(FString::Printf(TEXT("%s works! Release it from the Lab on your laptop, or keep training to make it better."), *R.Name));
		}
	}
}

// ---------------------------------------------------------------- bandwidth

void ATycoonGameMode::MeasureLinks(const TArray<APCBuildActor*>& Ms)
{
	PcNeed = 0.f;
	TMap<ARackActor*, float> Need;
	for (APCBuildActor* M : Ms)
	{
		M->LinkFactor = 1.f;
		if (!M->Outlet || M->Outlet->bTripped || !M->Net) continue;
		if (M->Rack)
		{
			const float Job = TyNet::ServerNeeds(M->WorkloadIdx);
			Need.FindOrAdd(M->Rack) += M->bTraining ? TyNet::TrainingNeeds : Job;
		}
		else PcNeed += TyNet::PcNeeds(M->WorkloadIdx);
	}
	for (TActorIterator<ARackActor> It(GetWorld()); It; ++It)
	{
		It->NetNeed = Need.FindRef(*It);
		It->NetFactor = TyNet::Factor(It->NetNeed, TyNet::SwitchGbps(It->SwitchId));
	}
	const float PcFactor = TyNet::Factor(PcNeed, TyNet::PlanMbps(Stage, NetPlan[Stage]));
	bool bSlow = false;
	for (APCBuildActor* M : Ms)
	{
		M->LinkFactor = M->Rack ? M->Rack->NetFactor : PcFactor;
		bSlow |= M->LinkFactor < 0.97f;
	}
	if (bSlow && !bWarnedNet)
	{
		bWarnedNet = true;
		Notify(PcFactor < 0.97f ? TEXT("Your internet line is full, so your PCs earn less. CrewUp can get you a faster line.") : TEXT("A rack is pushing more data than its switch can carry, so it earns less. PartHaus sells faster switches under Rack gear."));
	}
	else if (!bSlow) bWarnedNet = false;
}

bool ATycoonGameMode::BuyNetPlan()
{
	const int32 Next = NetPlan[Stage] + 1;
	if (Next >= TyNet::Plans) return false;
	const int32 Cost = TyNet::PlanCost(Stage, Next);
	if (Cash < Cost) { TySfx::Play(GetWorld(), TEXT("error")); Notify(TEXT("Not enough cash for the installer.")); return false; }
	Cash -= Cost;
	NetPlan[Stage] = Next;
	TySfx::Play(GetWorld(), TEXT("zap"));
	Notify(FString::Printf(TEXT("New line is live: %g Gbps."), TyNet::PlanMbps(Stage, Next) / 1000.0));
	return true;
}
