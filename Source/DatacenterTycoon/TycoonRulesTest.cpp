// -DtRulesTest: every graphics card can actually be run where it is sold, a cable reaches as far as it says,
// and an order goes all the way from the cart to the recycling bin.
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonPlayer.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"

namespace
{
	int32 GRulesFails = 0;
	void Ok(bool bPass, const FString& What)
	{
		GRulesFails += bPass ? 0 : 1;
		UE_LOG(LogTemp, Display, TEXT("[RulesTest] %s  %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	TArray<APartActor*> Boxed(UWorld* W)
	{
		TArray<APartActor*> Out;
		for (TActorIterator<APartActor> It(W); It; ++It) if (It->bBoxed && !It->IsActorBeingDestroyed()) Out.Add(*It);
		return Out;
	}
	TArray<ACardboardActor*> Cardboard(UWorld* W, ECardboard Kind)
	{
		TArray<ACardboardActor*> Out;
		for (TActorIterator<ACardboardActor> It(W); It; ++It) if (It->Kind == Kind && !It->IsActorBeingDestroyed()) Out.Add(*It);
		return Out;
	}
}

void ATycoonGameMode::SetupRulesTest()
{
	GRulesFails = 0;
	// each step waits this long after the one before it
	TSharedRef<float> Clock = MakeShared<float>(0.f);
	auto At = [this, Clock](float Wait, TFunction<void()> F) { *Clock += Wait; AutoSteps.Add(TPair<float, TFunction<void()>>(*Clock, F)); };
	auto PC = [this]() { return Cast<ATycoonPlayerController>(GetWorld()->GetFirstPlayerController()); };

	At(3.f, [this]()
	{
		for (int32 s = 1; s < 3; s++) BuildRoom(s);
		static const TCHAR* Where[] = {TEXT("garage"), TEXT("warehouse"), TEXT("datacenter")};
		for (const FPartDef& G : FCatalog::All())
		{
			if (G.Cat != EPartCat::GPU || G.Stage > 2) continue;
			const int32 S = G.Stage;
			// the biggest machine you can put this card in at the location where it first shows up
			TArray<FName> Parts;
			int32 Cards = 1;
			const TCHAR* Case = TEXT("case_mid");
			if (S == 0) { Parts = {"mb_b450", "cpu_r5_5600", "cool_212", "ram_ddr4_16", "sto_2", "psu_1600"}; Cards = 2; }
			else if (S == 1) { Case = TEXT("case_frame8"); Parts = {"mb_mining", "cpu_r5_5600", "cool_212", "ram_ddr4_16", "sto_2", "psu_1600", "psu_1600", "psu_1600", "psu_1600"}; Cards = 8; }
			else { Case = TEXT("case_node"); Parts = {"mb_server", "cpu_epyc", "cool_sp5", "ram_ddr5_64", "sto_6", "psu_srv", "psu_srv", "psu_srv", "psu_srv"}; Cards = 8; }
			for (int32 i = 0; i < Cards; i++) Parts.Add(G.Id);
			FBuildState B;
			B.Case = FName(Case);
			FString Problem;
			for (FName Id : Parts)
			{
				const FPartDef* D = FCatalog::Find(Id);
				if (!D || D->Stage > S) { Problem = FString::Printf(TEXT("%s isn't sold there"), *Id.ToString()); break; }
				Problem = B.CanInstall(*D);
				if (!Problem.IsEmpty()) break;
				B.Install(*D);
			}
			if (Problem.IsEmpty()) Problem = B.CheckBoot();
			Ok(Problem.IsEmpty(), FString::Printf(TEXT("%s: %dx %s fits and boots %s"), Where[S], Cards, *G.Name, *Problem));
			if (S < 2)
			{
				const float Watts = B.Stats().Watts, Most = Supply(S);
				Ok(Watts <= Most, FString::Printf(TEXT("%s: %dx %s can be powered without an electrician (%.0fW of %.0fW)"), Where[S], Cards, *G.Name, Watts, Most));
			}
			if (S == 0)
			{
				FBuildState One = B;
				One.Gpus.SetNum(1);
				Ok(One.Stats().Watts <= Supply(0) * 0.5f, FString::Printf(TEXT("garage: two PCs with one %s each run on what a garage has (%.0fW each)"), *G.Name, One.Stats().Watts));
			}
		}
	});

	// cables: the number on the box is how far it reaches
	At(1.f, [this]()
	{
		const FVector Far(0, 0, 40000);
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), Far, FRotator::ZeroRotator);
		ACableActor* C = ACableActor::Spawn(GetWorld(), FName("cable_power_5"), B);
		const FVector P = C->StartPort().GetLocation();
		Ok(C->Reaches(P + FVector(0, 0, 499)), TEXT("a 5 m cable reaches 4.99 m"));
		Ok(!C->Reaches(P + FVector(0, 0, 510)), TEXT("a 5 m cable does not reach 5.10 m"));
		C->Trail = {P + FVector(300, 0, 0)};
		Ok(C->Reaches(P + FVector(300, 195, 0)) && !C->Reaches(P + FVector(300, 215, 0)), TEXT("going round a corner uses up cable"));
		C->Destroy();
		B->Destroy();
	});

	// cables can be run from either end
	At(1.f, [this, PC]()
	{
		ATycoonProp* O = Rooms[0].Outlets[0];
		FVector L = O->GetActorLocation() + O->Facing * 130.f;
		L.Z = Rooms[0].Origin.Z + 1.f;
		APCBuildActor* B = APCBuildActor::Spawn(GetWorld(), FName("case_mid"), L, FRotator::ZeroRotator);
		B->bFinished = true;
		APartActor* Coil = APartActor::Spawn(GetWorld(), FName("cable_power_5"), L + FVector(0, 0, 3000));
		PC()->Held = Coil;
		PC()->Focus = O;
		PC()->FocusHit.ImpactPoint = TyCable::PropPort(O, 0).GetLocation();
		PC()->StartCable(this);
		ACableActor* C = PC()->Route.Get();
		Ok(C && C->Start == O && !C->From, TEXT("a cable can be started at the outlet"));
		FString Why;
		const bool bDone = C && PC()->ConnectToDevice(C, B, Why);
		Ok(bDone && C->From == B && C->To == O, FString::Printf(TEXT("and finished at the PC %s"), *Why));
		SyncCables();
		Ok(B->Outlet == O, TEXT("the PC has power from that outlet"));
		PC()->Route.Reset();
		PC()->Focus = nullptr;
		if (C) { C->From = nullptr; C->To = nullptr; C->Destroy(); }
		B->Destroy();
		SyncCables();
	});

	// an order of several things comes as one package
	At(1.f, [this]()
	{
		for (APartActor* A : Boxed(GetWorld())) A->Destroy();
		Cash = 100000;
		Cart.Reset();
		CartAdd(FName("case_mid"), 1); CartAdd(FName("mb_b450"), 1); CartAdd(FName("cpu_r5_5600"), 1);
		CartAdd(FName("ram_ddr4_16"), 2); CartAdd(FName("nv_rtx3060"), 1); CartAdd(FName("psu_750"), 1); CartAdd(FName("sto_2"), 2);
		CartAdd(FName("sto_2"), -1);
		const int64 Total = CartTotal();
		Ok(Cart.Num() == 7 && Cart.FindRef(FName("sto_2")) == 1, TEXT("things can be added to and taken out of the cart"));
		Ok(Pending.Num() == 0 && Cash == 100000, TEXT("nothing is charged or ordered until checkout"));
		Ok(Checkout() && Cash == 100000 - Total, TEXT("checkout charges the cart total"));
		Ok(Cart.Num() == 0 && Pending.Num() == 1 && Pending[0].Items.Num() == 8, TEXT("it is one order with everything in it"));
	});
	At(12.f, [this]()
	{
		TArray<ACardboardActor*> P = Cardboard(GetWorld(), ECardboard::Package);
		if (P.Num() == 1)
		{
			const FVector L = P[0]->GetActorLocation();
			TestLook(L + FVector(240, 130, 170), L + FVector(0, -40, 20));
		}
	});
	At(3.f, [this]() { TestShot(TEXT("box_01_package")); });
	At(1.f, [this]()
	{
		TArray<ACardboardActor*> P = Cardboard(GetWorld(), ECardboard::Package);
		Ok(P.Num() == 1 && P[0]->Contents.Num() == 8 && Boxed(GetWorld()).Num() == 0, TEXT("it arrives as one package"));
		if (P.Num() == 1) TyLayout::Unpack(this, P[0]);
	});
	At(3.f, [this]()
	{
		int32 Left = 0;
		for (TActorIterator<ACardboardActor> It(GetWorld()); It; ++It) if (!It->IsActorBeingDestroyed()) Left++;
		Ok(Left == 0 && Boxed(GetWorld()).Num() == 0, TEXT("unpacking it leaves no boxes and no cardboard"));
		BuyPart(FName("sto_2"));
	});
	At(12.f, [this]()
	{
		Ok(Boxed(GetWorld()).Num() == 0 && Cardboard(GetWorld(), ECardboard::Package).Num() == 1, TEXT("a single thing comes in a package too"));
		UE_LOG(LogTemp, Display, TEXT("[RulesTest] finished, %d failures"), GRulesFails);
		FPlatformMisc::RequestExit(false);
	});
}
