#include "TycoonUI.h"
#include "TycoonProf.h"
#include "TycoonStaff.h"
#include "Misc/App.h"
#include "TycoonBoxes.h"
#include "TycoonCables.h"
#include "TycoonHeat.h"
#include "TycoonLate.h"
#include "TycoonSound.h"
#include "EngineUtils.h"
#include "TycoonPlayer.h"
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "SWebBrowser.h"
#include "IWebBrowserWindow.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

namespace TyUI
{
	using FObj = TSharedRef<FJsonObject>;

	static FString ToString(const FObj& O)
	{
		FString Out;
		auto W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(O, W);
		return Out;
	}

	static const TCHAR* Plain(EPartCat C)
	{
		switch (C)
		{
		case EPartCat::Case: return TEXT("Case");
		case EPartCat::Motherboard: return TEXT("Motherboard");
		case EPartCat::CPU: return TEXT("Processor");
		case EPartCat::Cooler: return TEXT("Cooler");
		case EPartCat::RAM: return TEXT("Memory");
		case EPartCat::Storage: return TEXT("Storage");
		case EPartCat::GPU: return TEXT("Graphics card");
		case EPartCat::PSU: return TEXT("Power supply");
		case EPartCat::Rack: return TEXT("Rack gear");
		case EPartCat::Cable: return TEXT("Cable");
		case EPartCat::Cooling: return TEXT("Cooling");
		default: return TEXT("Part");
		}
	}

	static void Describe(const FPartDef& D, FString& Badge, FString& Line)
	{
		const int32 N = (int32)D.Score;
		switch (D.Cat)
		{
		case EPartCat::Cable:
			Badge = FString::Printf(TEXT("Reaches %d m"), D.Extra);
			switch (CableKind(D))
			{
			case EPort::Ethernet: Line = TEXT("Connects a PC to the network box or a switch"); break;
			case EPort::RackPower: Line = TEXT("Connects a server rack to its orange power tap"); break;
			case EPort::Fiber: Line = TEXT("Connects a server rack to the fiber overhead"); break;
			default: Line = TEXT("Connects a PC to a wall outlet"); break;
			}
			break;
		case EPartCat::Cooling:
			Badge = FString::Printf(TEXT("Draws %.0f W"), D.Watts);
			Line = D.Tag1 == TEXT("WinFan") ? TEXT("Sits in the garage window and blows the hot air outside. As good as three box fans.")
				: D.Tag1 == TEXT("AC") ? TEXT("Goes in the window and pumps the heat outside. Handles a room full of PCs.")
				: D.Tag1 == TEXT("FloorAC") ? TEXT("Pumps 9 kW of heat outside. A few of these keep a warehouse of rigs at full speed.")
				: D.Id == TEXT("fan_drum") ? TEXT("Moves as much air as nine box fans.") : TEXT("Cheap. Takes the edge off two or three PCs.");
			break;
		case EPartCat::Rack:
			if (D.Tag3 == TEXT("Switch"))
			{
				Badge = FString::Printf(TEXT("%.0f Gbps"), TyNet::SwitchGbps(D.Id));
				Line = D.Id == TEXT("net_switch_ib") ? TEXT("For a full rack of servers training models.") : D.Id == TEXT("net_switch_100") ? TEXT("For a full rack of AI servers.") : TEXT("Fine for hosting, rendering and mining. A couple of training servers fill it up.");
			}
			else if (D.Tag3 == TEXT("Liquid")) { Badge = TEXT("One per rack"); Line = TEXT("Carries a rack's heat away in water, so it doesn't count against the hall's cooling units."); }
			else { Badge = TEXT("Holds 8 servers"); Line = TEXT("Put it in an orange rack space along a hot aisle"); }
			break;
		case EPartCat::Case:
			if (D.Tag3 == TEXT("Node")) { Badge = TEXT("Room for 8 graphics cards"); Line = TEXT("Takes the server motherboard. Goes in a rack."); break; }
			Badge = FString::Printf(TEXT("Room for %d graphics card%s"), D.Extra, D.Extra > 1 ? TEXT("s") : TEXT(""));
			Line = D.Tag1 == TEXT("Mining") ? TEXT("Fits any motherboard") : D.Tag1 == TEXT("mATX") ? TEXT("Fits the small motherboard") : TEXT("Fits the small and standard motherboards");
			break;
		case EPartCat::Motherboard:
			Badge = FString::Printf(TEXT("Takes %d graphics card%s"), N, N > 1 ? TEXT("s") : TEXT(""));
			Line = D.Tag1 == TEXT("Server") ? FString::Printf(TEXT("%d sticks of server RAM, server processors"), D.Extra) : FString::Printf(TEXT("%d sticks of RAM, any desktop processor"), D.Extra);
			break;
		case EPartCat::CPU:
			Badge = FString::Printf(TEXT("Performance %.0f"), D.Score);
			Line = FString::Printf(TEXT("%.0f W. Sets what hosting earns, and feeds the graphics cards when rendering. Mining doesn't care. %s"), D.Watts, D.Tag2 == TEXT("iGPU") ? TEXT("Works without a graphics card.") : TEXT("Needs a graphics card to start."));
			break;
		case EPartCat::Cooler:
			Badge = FString::Printf(TEXT("Cools up to %.0f W"), D.Watts);
			if (D.Tag1 == TEXT("Server")) Line = TEXT("For server processors");
			else
			{
				auto On = [&D](float Cpu) { return D.Watts < Cpu ? FString(TEXT("too small")) : FString::Printf(TEXT("+%.0f%% speed"), (CoolerBoost(D.Watts, Cpu) - 1.f) * 100.f); };
				Line = FString::Printf(TEXT("On a 65 W Ryzen 5 or 7: %s. On a 105 W Ryzen 9: %s."), *On(65.f), *On(105.f));
			}
			break;
		case EPartCat::RAM:
			Badge = FString::Printf(TEXT("%d GB"), D.Extra);
			Line = D.Tag1 == TEXT("Server") ? TEXT("Only for the server motherboard. Hosting and AI want lots of it.") : TEXT("Hosting earns more with lots of it, AI wants as much as the cards have. Mining doesn't care.");
			break;
		case EPartCat::Storage:
			Badge = FString::Printf(TEXT("%d GB"), D.Extra);
			Line = D.Tag1 == TEXT("HDD") ? TEXT("Lots of space for hosting. AI jobs earn 20% less without an SSD.") : TEXT("Fast, which AI jobs need. Hosting earns more with more space.");
			break;
		case EPartCat::GPU:
			Badge = FString::Printf(TEXT("%d GB VRAM"), D.Extra);
			Line = FString::Printf(TEXT("Draws %.0f W"), D.Watts);
			break;
		case EPartCat::PSU:
			Badge = FString::Printf(TEXT("Supplies %.0f W"), D.Watts);
			Line = D.Tag2 == TEXT("Server") ? FString(TEXT("Only for the server chassis")) : D.Tag1;
			break;
		default: break;
		}
	}
}

void UTycoonUI::Init(ATycoonPlayerController* InPC)
{
	PC = InPC;
	UGameViewportClient* VP = GEngine ? GEngine->GameViewport : nullptr;
	if (!VP || Root.IsValid()) return;
	const FString Base = TEXT("file:///") + FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/UI/index.html"));
	TWeakObjectPtr<UTycoonUI> Self(this);
	auto Make = [&](const TCHAR* Mode, bool UTycoonUI::* Flag)
	{
		return SNew(SWebBrowser)
			.InitialURL(Base + Mode)
			.ShowControls(false)
			.ShowAddressBar(false)
			.ShowErrorMessage(false)
			.ShowInitialThrobber(false)
			.SupportsTransparency(true)
			.BackgroundColor(FColor(0, 0, 0, 0))
			.BrowserFrameRate(60)
			.OnLoadCompleted(FSimpleDelegate::CreateLambda([Self, Flag]() { if (Self.IsValid()) Self.Get()->*Flag = true; }))
			.OnSuppressContextMenu(FOnSuppressContextMenu::CreateLambda([]() { return true; }))
			.OnConsoleMessage(FOnConsoleMessageDelegate::CreateLambda([](const FString& Msg, const FString& Src, int32 Line, EWebBrowserConsoleLogSeverity Sev)
			{
				if (Sev == EWebBrowserConsoleLogSeverity::Error || Sev == EWebBrowserConsoleLogSeverity::Fatal) UE_LOG(LogTemp, Warning, TEXT("[UI] %s (%s:%d)"), *Msg, *Src, Line);
			}));
	};
	Hud = Make(TEXT("#hud"), &UTycoonUI::bHudLoaded);
	Tray = Make(TEXT("#tray"), &UTycoonUI::bTrayLoaded);
	Laptop = Make(TEXT("#laptop"), &UTycoonUI::bLaptopLoaded);
	MenuPage = Make(TEXT("#menu"), &UTycoonUI::bMenuLoaded);
	MenuPage->BindUObject(TEXT("game"), this, true);
	MenuPage->SetVisibility(EVisibility::Hidden);
	Tray->BindUObject(TEXT("game"), this, true);
	Laptop->BindUObject(TEXT("game"), this, true);
	Hud->SetVisibility(EVisibility::HitTestInvisible);

	SAssignNew(TrayBox, SBox).WidthOverride(360.f)[Tray.ToSharedRef()];
	TrayBox->SetVisibility(EVisibility::Hidden);
	Laptop->SetVisibility(EVisibility::Hidden);
	Root = SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()[Hud.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Right)[TrayBox.ToSharedRef()]
		+ SOverlay::Slot()[Laptop.ToSharedRef()]
		+ SOverlay::Slot()[MenuPage.ToSharedRef()];
	VP->AddViewportWidgetContent(Root.ToSharedRef(), 10);
}

void UTycoonUI::TestEval(int32 Which, const FString& JS)
{
	TSharedPtr<SWebBrowser> B = Which == 0 ? Hud : Which == 1 ? Tray : Which == 2 ? Laptop : MenuPage;
	if (B.IsValid()) B->ExecuteJavascript(JS);
}

void UTycoonUI::Shutdown()
{
	if (Root.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	Root.Reset();
	TrayBox.Reset();
	Hud.Reset();
	Tray.Reset();
	Laptop.Reset();
	MenuPage.Reset();
}

void UTycoonUI::Update()
{
	TyProf::FScope Prof(TEXT("UI"));
	ATycoonPlayerController* C = PC.Get();
	if (!C || !Root.IsValid()) return;
	ATycoonGameMode* GM = C->GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!GM) return;

	if (C->Menu != MenuShown)
	{
		MenuShown = C->Menu;
		MenuPage->SetVisibility(MenuShown ? EVisibility::Visible : EVisibility::Hidden);
		Hud->SetVisibility(MenuShown ? EVisibility::Hidden : EVisibility::HitTestInvisible);
		if (MenuShown) FSlateApplication::Get().SetKeyboardFocus(MenuPage);
		else FSlateApplication::Get().SetAllUserFocusToGameViewport();
		NextPush = 0.0;
	}
	if (MenuShown)
	{
		if (FPlatformTime::Seconds() < NextPush) return;
		NextPush = FPlatformTime::Seconds() + 0.1;
		TyUI::FObj O = MakeShared<FJsonObject>();
		O->SetNumberField(TEXT("menu"), MenuShown);
		O->SetBoolField(TEXT("started"), GM->bBoughtAny);
		O->SetStringField(TEXT("place"), GM->StageName());
		O->SetNumberField(TEXT("stage"), GM->Stage);
		O->SetNumberField(TEXT("dip"), C->MenuDip);
		O->SetNumberField(TEXT("cash"), FMath::FloorToDouble(GM->Cash));
		O->SetNumberField(TEXT("volume"), FMath::RoundToInt(TySfx::Volume * 100.f));
		O->SetNumberField(TEXT("sens"), FMath::RoundToInt(C->Sens * 100.f));
		O->SetBoolField(TEXT("hints"), C->bHints);
		MenuPage->ExecuteJavascript(TEXT("window.G&&G(") + TyUI::ToString(O) + TEXT(");"));
		return;
	}

	// the page comes up once the camera has moved in on the screen
	const bool bLaptop = C->bUIOpen && C->UIZoom >= 1.f;
	const bool bTray = C->Build.PC.IsValid() && !C->bUIOpen;
	if (bLaptop != bLaptopShown)
	{
		bLaptopShown = bLaptop;
		Laptop->SetVisibility(bLaptop ? EVisibility::Visible : EVisibility::Hidden);
		Hud->SetVisibility(bLaptop ? EVisibility::Hidden : EVisibility::HitTestInvisible);
		UiFade = 0.f;
		Opens += bLaptop ? 1 : 0;
		if (bLaptop) FSlateApplication::Get().SetKeyboardFocus(Laptop);
		else FSlateApplication::Get().SetAllUserFocusToGameViewport();
		NextPush = 0.0;
	}
	if (bLaptop && UiFade < 1.f)
	{
		UiFade = FMath::Min(1.f, UiFade + (float)FApp::GetDeltaTime() * 8.f);
		Laptop->SetRenderOpacity(UiFade);
	}
	if (bTray != bTrayShown)
	{
		bTrayShown = bTray;
		TrayBox->SetVisibility(bTray ? EVisibility::Visible : EVisibility::Hidden);
		if (!bTray && !bLaptop) FSlateApplication::Get().SetAllUserFocusToGameViewport();
		NextPush = 0.0;
	}
	const float H = Root->GetCachedGeometry().GetLocalSize().Y;
	if (H > 10.f) TrayBox->SetWidthOverride(410.f * H / 1080.f);

	const double Now = FPlatformTime::Seconds();
	if (Now < NextPush) return;
	NextPush = Now + 0.08;
	auto Push = [](TSharedPtr<SWebBrowser>& B, const FString& Json) { B->ExecuteJavascript(TEXT("window.G&&G(") + Json + TEXT(");")); };
	if (bLaptop && GM->Stage == 2) NextPush = Now + 0.25;
	if (bLaptop) { if (bLaptopLoaded) Push(Laptop, LaptopState(GM)); }
	else
	{
		if (bHudLoaded) Push(Hud, HudState(GM));
		if (bTray && bTrayLoaded) Push(Tray, TrayState());
	}
}

FString UTycoonUI::HudState(ATycoonGameMode* GM) const
{
	ATycoonPlayerController* C = PC.Get();
	TyUI::FObj O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("cash"), GM->Cash);
	O->SetNumberField(TEXT("income"), GM->TotalIncome);
	O->SetNumberField(TEXT("cost"), GM->PowerCost);
	O->SetStringField(TEXT("place"), GM->StageName());
	O->SetNumberField(TEXT("watts"), GM->TotalWatts);
	O->SetNumberField(TEXT("cap"), GM->Capacity());
	O->SetBoolField(TEXT("tripped"), GM->bTripped);
	O->SetNumberField(TEXT("wallet"), GM->WalletUsd());	O->SetNumberField(TEXT("coins"), GM->Coins);
	O->SetNumberField(TEXT("price"), GM->CoinPrice());
	O->SetNumberField(TEXT("temp"), FMath::RoundToInt(GM->RoomTemp));
	O->SetNumberField(TEXT("slow"), FMath::RoundToInt((1.f - GM->HeatEarn) * 100.f));
	O->SetStringField(TEXT("tempLabel"), GM->Stage == 0 ? TEXT("Garage") : GM->Stage == 1 ? TEXT("Warehouse") : TEXT("Hall"));
	if (GM->Runs.Num() > 0)
	{
		const TyLab::FRun& T = GM->Runs[0];
		O->SetStringField(TEXT("training"), FString::Printf(TEXT("%s  %d%%%s"), *T.Name, (int32)(100.0 * T.Done / T.Work()), GM->Runs.Num() > 1 ? *FString::Printf(TEXT("  (+%d)"), GM->Runs.Num() - 1) : TEXT("")));
	}

	static const TCHAR* Titles[] = {TEXT("Order PC parts on the laptop"), TEXT("Open the package by the door"), TEXT("Put the case on the workbench"), TEXT("Build the PC"), TEXT("Plug in power and internet"), TEXT("Earn money and build more")};
	static const TCHAR* Goals[] = {
		TEXT("Open the laptop and order what you need for a PC."),
		TEXT("Your order lands by the door. Press E on the package and the parts put themselves on your storage shelves."),
		TEXT("Take the case from your storage shelves and put it on the workbench. The other parts can stay where they are."),
		TEXT("Look at the case and press E to start building. Press Finish build when everything is in."),
		TEXT("Hold a power cable, press E on the PC, walk the cable over to an outlet and press E again. Same with an ethernet cable to the network box."),
		TEXT("Pick jobs in the laptop terminal, then buy bigger and better hardware.")};
	const int32 Step = GM->bPlaced ? 5 : GM->bBooted ? 4 : GM->bCasePlaced ? 3 : GM->bUnboxed ? 2 : GM->bBoughtAny ? 1 : 0;
	FString Title = Titles[Step];
	FString Goal = Goals[Step];
	if (GM->Stage == 2)
	{
		// the datacenter has its own thread to follow: staff, racks, servers, and then the Lab
		int32 Racks = 0, Racked = 0;
		for (TActorIterator<ARackActor> It(C->GetWorld()); It; ++It) Racks++;
		for (APCBuildActor* M : GM->GetMachines()) Racked += M->Rack ? 1 : 0;
		const ATycoonGameMode::FCrewCount& W = GM->Crew;
		const int32 Busy = W.Coming + W.Boxes + W.Building + W.Waiting;
		if (GM->Techs == 0) { Title = TEXT("Hire your first engineer"); Goal = TEXT("Open CrewUp on the laptop. Engineers unpack deliveries, build servers, fill the racks and cable them up, all by themselves."); }
		else if (Racks == 0) { Title = TEXT("Order racks"); Goal = TEXT("Every rack needs a network switch, a rack power cable and a fiber cable. They are under Rack gear and Cables on PartHaus. Your engineers connect them."); }
		else if (!GM->StaffNeed.IsEmpty()) { Title = TEXT("Your engineers need you"); Goal = GM->StaffNeed; }
		else if (Busy > 0) { Title = FString::Printf(TEXT("%d server%s to go"), Busy, Busy == 1 ? TEXT("") : TEXT("s")); Goal = TEXT("Your engineers have what they need. Good time to trade on CoinBay or plan a model in the Lab."); }
		else if (Racked == 0) { Title = TEXT("Design a server"); Goal = TEXT("Open Servers on PartHaus, pick the cards, and order as many as you like. They arrive in parts at the loading docks."); }
		else if (GM->Runs.Num() > 0) { Title = TEXT("Train your model"); Goal = TEXT("Watch the run in the Lab on your laptop. More servers, cold air and fast switches all make it finish sooner."); }
		else if (GM->HasWon()) { Title = TEXT("You made it!"); Goal = TEXT("Superintelligence runs on machines you built. Keep going for as long as you like."); }
		else { Title = TEXT("Train your own AI in the Lab"); Goal = TEXT("Fill your racks, then open the Lab on your laptop. Start with a small language model and work your way down the map to superintelligence."); }
	}
	O->SetBoolField(TEXT("hints"), C->bHints);
	O->SetNumberField(TEXT("goalStep"), Step);
	O->SetStringField(TEXT("goalTitle"), Title);
	O->SetStringField(TEXT("goal"), Goal);

	FString L1, L2;
	if (!C->Prompt.Split(TEXT("\n"), &L1, &L2)) L1 = C->Prompt;
	O->SetStringField(TEXT("prompt"), L1);
	O->SetStringField(TEXT("prompt2"), L2);
	FString Held;
	if (APartActor* P = Cast<APartActor>(C->Held)) { if (const FPartDef* D = FCatalog::Find(P->PartId)) Held = D->Label(); }
	else if (ACardboardActor* K = Cast<ACardboardActor>(C->Held)) Held = FString::Printf(TEXT("%d flattened box%s"), K->Count, K->Count > 1 ? TEXT("es") : TEXT(""));
	else if (APCBuildActor* B = Cast<APCBuildActor>(C->Held)) Held = B->bFinished ? B->MachineName : B->IsNode() ? TEXT("Unfinished server") : TEXT("Unfinished PC");
	O->SetStringField(TEXT("held"), Held);
	O->SetBoolField(TEXT("help"), C->bHelp);

	TArray<TSharedPtr<FJsonValue>> Toasts;
	const double Now = C->GetWorld()->GetTimeSeconds();
	for (const FToast& M : GM->Msgs)
	{
		const double Age = Now - M.Time;
		if (Age > 8.0) continue;
		TyUI::FObj T = MakeShared<FJsonObject>();
		T->SetStringField(TEXT("id"), FString::Printf(TEXT("%.3f|%s"), M.Time, *M.Text));
		T->SetStringField(TEXT("text"), M.Text);
		T->SetNumberField(TEXT("alpha"), Age > 7.0 ? 8.0 - Age : 1.0);
		Toasts.Add(MakeShared<FJsonValueObject>(T));
	}
	O->SetArrayField(TEXT("toasts"), Toasts);

	if (C->Build.PC.IsValid())
	{
		const FBuildSession& S = C->Build;
		TyUI::FObj B = MakeShared<FJsonObject>();
		B->SetBoolField(TEXT("fitting"), S.bFitting());
		if (S.bFitting())
		{
			B->SetNumberField(TEXT("progress"), FMath::RoundToInt(S.P * 100.f));
			B->SetStringField(TEXT("text"), S.Doing);
		}
		else if (S.PC.IsValid())
		{
			// while parts are still missing, say what comes next; boot errors are for the power button
			const FBuildState& St = S.PC->State;
			const FString Err = St.CheckBoot();
			const FPartDef* CpuD = FCatalog::Find(St.Cpu);
			FString Text = Err.IsEmpty() ? FString(TEXT("Everything is in. Press Finish build.")) : Err;
			if (St.Board.IsNone()) Text = TEXT("Start with the motherboard.");
			else if (St.Cpu.IsNone()) Text = TEXT("Next: the processor.");
			else if (St.Cooler.IsNone()) Text = TEXT("Next: a cooler on top of the processor.");
			else if (St.Rams.Num() == 0) Text = TEXT("Next: memory.");
			else if (St.Storages.Num() == 0) Text = TEXT("Next: a drive.");
			else if (St.Gpus.Num() == 0 && CpuD && CpuD->Tag2 == TEXT("NoIGPU")) Text = TEXT("Next: a graphics card. This processor needs one.");
			else if (St.Psus.Num() == 0) Text = TEXT("Last thing: the power supply.");
			B->SetBoolField(TEXT("ok"), Err.IsEmpty());
			B->SetStringField(TEXT("text"), Text);
		}
		B->SetStringField(TEXT("flash"), S.FlashT > 0.f ? S.Flash : FString());
		O->SetObjectField(TEXT("build"), B);
	}
	return TyUI::ToString(O);
}

FString UTycoonUI::TrayState() const
{
	ATycoonPlayerController* C = PC.Get();
	TyUI::FObj O = MakeShared<FJsonObject>();
	TyUI::FObj T = MakeShared<FJsonObject>();
	APCBuildActor* Case = C->Build.PC.Get();
	TArray<TSharedPtr<FJsonValue>> Parts;
	if (Case)
	{
		for (APartActor* P : C->PartsNearby())
		{
			const FPartDef* D = FCatalog::Find(P->PartId);
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetNumberField(TEXT("key"), P->GetUniqueID());
			J->SetStringField(TEXT("id"), P->PartId.ToString());
			J->SetStringField(TEXT("name"), D->Label());
			J->SetStringField(TEXT("cat"), TyUI::Plain(D->Cat));
			J->SetBoolField(TEXT("boxed"), P->bBoxed);
			J->SetBoolField(TEXT("current"), C->Build.Src.Get() == P);
			J->SetStringField(TEXT("why"), Case->State.CanInstall(*D));
			Parts.Add(MakeShared<FJsonValueObject>(J));
		}
	}
	T->SetArrayField(TEXT("parts"), Parts);
	T->SetBoolField(TEXT("fitting"), C->Build.bFitting());
	T->SetBoolField(TEXT("hasParts"), Case && Case->State.HasParts());
	const ATycoonGameMode* GM = C->GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	T->SetBoolField(TEXT("known"), GM && GM->KnowsBuild(Case));
	T->SetNumberField(TEXT("techs"), GM ? GM->Techs : 0);
	O->SetObjectField(TEXT("tray"), T);
	return TyUI::ToString(O);
}

FString UTycoonUI::LaptopState(ATycoonGameMode* GM) const
{
	ATycoonPlayerController* C = PC.Get();
	TyUI::FObj O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("cash"), FMath::FloorToDouble(GM->Cash));
	O->SetNumberField(TEXT("income"), GM->TotalIncome);
	O->SetNumberField(TEXT("cost"), GM->PowerCost);
	O->SetStringField(TEXT("place"), GM->StageName());
	O->SetNumberField(TEXT("stage"), GM->Stage);
	O->SetNumberField(TEXT("watts"), GM->TotalWatts);
	O->SetNumberField(TEXT("cap"), GM->Capacity());
	O->SetBoolField(TEXT("tripped"), GM->bTripped);
	O->SetNumberField(TEXT("coins"), GM->Coins);
	O->SetNumberField(TEXT("price"), GM->CoinPrice());
	O->SetStringField(TEXT("news"), GM->News);
	O->SetNumberField(TEXT("opens"), Opens);
	O->SetNumberField(TEXT("pending"), GM->Pending.Num());
	O->SetNumberField(TEXT("techs"), GM->Techs);
	O->SetNumberField(TEXT("techCost"), ATycoonGameMode::TechCost);
	O->SetNumberField(TEXT("traderCost"), ATycoonGameMode::TraderCost);
	O->SetBoolField(TEXT("trader"), GM->bTrader);
	O->SetBoolField(TEXT("autoMine"), GM->bAutoMine);
	O->SetBoolField(TEXT("autoSell"), GM->bAutoSell);
	TArray<TSharedPtr<FJsonValue>> CoinList;
	for (int32 c = 0; c < TyCoin::Num; c++)
	{
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("name"), TyCoin::Def(c).Name);
		J->SetStringField(TEXT("sym"), TyCoin::Def(c).Sym);
		J->SetStringField(TEXT("blurb"), TyCoin::Def(c).Blurb);
		J->SetNumberField(TEXT("price"), GM->CoinPrice(c));
		J->SetNumberField(TEXT("held"), GM->Coin[c].Held);
		J->SetNumberField(TEXT("sellAt"), GM->SellAt[c]);
		J->SetNumberField(TEXT("pays"), FMath::RoundToInt(GM->Coin[c].Market * 100.f));
		J->SetNumberField(TEXT("vs"), FMath::RoundToInt((GM->CoinVsUsual(c) - 1.f) * 100.f));
		J->SetNumberField(TEXT("miners"), GM->MinersOn(c));
		J->SetBoolField(TEXT("mining"), GM->MinersOn(c) > 0);
		J->SetBoolField(TEXT("next"), c == GM->MineCoin);
		TArray<TSharedPtr<FJsonValue>> H;
		for (float V : GM->Coin[c].Hist) H.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V * 10.0) / 10.0));
		J->SetArrayField(TEXT("hist"), H);
		CoinList.Add(MakeShared<FJsonValueObject>(J));
	}
	O->SetArrayField(TEXT("coinList"), CoinList);
	O->SetNumberField(TEXT("miners"), GM->MinersOn(-1));
	O->SetNumberField(TEXT("elecCost"), ATycoonGameMode::ElecCost(GM->Stage, GM->ElecJobs[GM->Stage]));
	O->SetNumberField(TEXT("elecAdd"), ATycoonGameMode::SupplyAdd(GM->Stage, GM->ElecJobs[GM->Stage]));
	O->SetNumberField(TEXT("elecLeft"), ATycoonGameMode::MaxElecJobs(GM->Stage) - GM->ElecJobs[GM->Stage]);
	O->SetNumberField(TEXT("kevAt"), GM->KevAt);
	O->SetNumberField(TEXT("kevTotal"), GM->KevMonth);
	{
		TArray<TSharedPtr<FJsonValue>> Waiting;
		for (const auto& KV : GM->Truck)
			if (const FPartDef* D = FCatalog::Find(KV.Key))
			{
				TyUI::FObj J = MakeShared<FJsonObject>();
				J->SetStringField(TEXT("id"), KV.Key.ToString());
				J->SetStringField(TEXT("name"), D->Label());
				J->SetNumberField(TEXT("count"), KV.Value);
				J->SetNumberField(TEXT("price"), D->Price);
				Waiting.Add(MakeShared<FJsonValueObject>(J));
			}
		O->SetArrayField(TEXT("truck"), Waiting);
	}
	if (GM->Stage == 2)
	{
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetNumberField(TEXT("on"), GM->CrahOn);
		J->SetNumberField(TEXT("max"), ATycoonGameMode::MaxCrah);
		J->SetNumberField(TEXT("cost"), GM->CrahCost());
		J->SetNumberField(TEXT("add"), TyHeat::HallCapacity(GM->CrahOn + 1) - TyHeat::HallCapacity(GM->CrahOn));
		J->SetNumberField(TEXT("load"), GM->CoolLoad);
		J->SetNumberField(TEXT("cap"), GM->CoolCap);
		J->SetNumberField(TEXT("temp"), FMath::RoundToInt(GM->RoomTemp));
		O->SetObjectField(TEXT("cool"), J);
	}
	O->SetNumberField(TEXT("upCost"), GM->UpgradeCost());

	{
		TyUI::FObj N = MakeShared<FJsonObject>();
		N->SetNumberField(TEXT("mbps"), TyNet::PlanMbps(GM->Stage, GM->NetPlan[GM->Stage]));
		N->SetNumberField(TEXT("need"), FMath::RoundToInt(GM->PcNeed));
		const int32 Next = GM->NetPlan[GM->Stage] + 1;
		N->SetNumberField(TEXT("next"), Next < TyNet::Plans ? TyNet::PlanMbps(GM->Stage, Next) : 0);
		N->SetNumberField(TEXT("cost"), Next < TyNet::Plans ? TyNet::PlanCost(GM->Stage, Next) : 0);
		O->SetObjectField(TEXT("net"), N);
		TyUI::FObj L = MakeShared<FJsonObject>();
		L->SetBoolField(TEXT("won"), GM->HasWon());
		L->SetNumberField(TEXT("royalties"), GM->Royalties());
		L->SetNumberField(TEXT("fame"), FMath::RoundToInt(GM->Fame() * 100.f));
		L->SetNumberField(TEXT("help"), FMath::RoundToInt(GM->Helpers() * 100.f));
		L->SetNumberField(TEXT("ready"), GM->TrainReady());
		L->SetNumberField(TEXT("free"), GM->TrainFree());
		L->SetNumberField(TEXT("maxRuns"), TyLab::MaxRuns);
		L->SetStringField(TEXT("company"), GM->Company);
		L->SetStringField(TEXT("theme"), TyLab::Theme(GM->CompanyTheme).Id);
		const TArray<TyLab::FNode>& Nodes = TyLab::Nodes();
		if (GM->Company.IsEmpty())
		{
			TArray<TSharedPtr<FJsonValue>> Themes;
			for (int32 i = 0; i < TyLab::Themes; i++)
			{
				const TyLab::FTheme& T = TyLab::Theme(i);
				TyUI::FObj J = MakeShared<FJsonObject>();
				J->SetStringField(TEXT("id"), T.Id);
				J->SetStringField(TEXT("company"), T.Company);
				J->SetStringField(TEXT("text"), T.Text);
				TArray<TSharedPtr<FJsonValue>> Names;
				for (int32 n = 0; n < Nodes.Num(); n++)
				{
					TyUI::FObj Q = MakeShared<FJsonObject>();
					Q->SetStringField(TEXT("name"), T.Names[n]);
					Q->SetStringField(TEXT("key"), Nodes[n].Key);
					Q->SetStringField(TEXT("job"), Nodes[n].Job);
					Names.Add(MakeShared<FJsonValueObject>(Q));
				}
				J->SetArrayField(TEXT("names"), Names);
				Themes.Add(MakeShared<FJsonValueObject>(J));
			}
			L->SetArrayField(TEXT("themes"), Themes);
		}
		auto Common = [GM](const TyLab::FPlan& P)
		{
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetStringField(TEXT("name"), P.Name);
			J->SetNumberField(TEXT("node"), P.Node);
			J->SetStringField(TEXT("job"), P.N().Job);
			J->SetStringField(TEXT("size"), P.N().Label);
			J->SetStringField(TEXT("data"), P.D().Name);
			J->SetBoolField(TEXT("moe"), P.bMoe);
			return J;
		};
		TArray<TSharedPtr<FJsonValue>> Out, Going, Map;
		for (int32 i = 0; i < GM->Models.Num(); i++)
		{
			const TyLab::FOut& M = GM->Models[i];
			TyUI::FObj J = Common(M);
			J->SetNumberField(TEXT("quality"), FMath::RoundToInt(M.Quality * 100.f));
			J->SetBoolField(TEXT("open"), M.bOpen);
			J->SetBoolField(TEXT("undercut"), GM->Undercut(i));
			J->SetNumberField(TEXT("earns"), GM->ModelEarns(i));
			Out.Add(MakeShared<FJsonValueObject>(J));
		}
		for (int32 i = 0; i < GM->Runs.Num(); i++)
		{
			const TyLab::FRun& M = GM->Runs[i];
			TyUI::FObj J = Common(M);
			const double P = M.Done / M.Work();
			J->SetNumberField(TEXT("progress"), P);
			J->SetNumberField(TEXT("servers"), M.Got);
			J->SetNumberField(TEXT("min"), M.Servers());
			J->SetNumberField(TEXT("most"), GM->TrainFree(i));
			J->SetNumberField(TEXT("want"), M.Want);
			J->SetBoolField(TEXT("paused"), M.Rate <= 0.f);
			J->SetNumberField(TEXT("quality"), FMath::RoundToInt(M.Base * TyLab::Quality(P) * 100.f));
			J->SetNumberField(TEXT("ifNow"), M.Pays() * M.Base * TyLab::Quality(P) * (1.f + GM->Fame()));
			J->SetNumberField(TEXT("ifOpen"), M.Pays() * M.Base * TyLab::Quality(P) * TyLab::OpenPays * (1.f + GM->Fame()));
			J->SetNumberField(TEXT("eta"), M.Rate > 0.f ? FMath::Max(0.0, ((P < 1.0 ? 1.0 : 2.0) * M.Work() - M.Done) / M.Rate) : -1.0);
			Going.Add(MakeShared<FJsonValueObject>(J));
		}
		for (int32 i = 0; i < Nodes.Num(); i++)
		{
			const TyLab::FNode& Nd = Nodes[i];
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetStringField(TEXT("name"), GM->NodeName(i));
			J->SetStringField(TEXT("job"), Nd.Job);
			J->SetStringField(TEXT("label"), Nd.Label);
			J->SetStringField(TEXT("blurb"), Nd.Blurb);
			J->SetStringField(TEXT("kind"), TyLab::KindName(Nd.Kind));
			J->SetNumberField(TEXT("x"), Nd.X);
			J->SetNumberField(TEXT("y"), Nd.Y);
			J->SetBoolField(TEXT("end"), TyLab::IsEnd(i));
			J->SetBoolField(TEXT("done"), GM->HasNode(i));
			J->SetBoolField(TEXT("can"), GM->NodeOpen(i));
			J->SetNumberField(TEXT("servers"), Nd.Servers);
			TArray<TSharedPtr<FJsonValue>> Needs;
			for (const TCHAR* K : Nd.Needs) if (K) Needs.Add(MakeShared<FJsonValueNumber>(TyLab::Find(K)));
			J->SetArrayField(TEXT("needs"), Needs);
			Map.Add(MakeShared<FJsonValueObject>(J));
		}
		L->SetArrayField(TEXT("models"), Out);
		L->SetArrayField(TEXT("runs"), Going);
		L->SetArrayField(TEXT("map"), Map);
		{
			const TyLab::FPlan& P = GM->Plan;
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetNumberField(TEXT("node"), P.Node);
			J->SetNumberField(TEXT("data"), P.Data);
			TArray<TSharedPtr<FJsonValue>> Dt;
			for (int32 i = 0; i < TyLab::Datas; i++)
			{
				const TyLab::FData& Dd = TyLab::Data(P.N().Kind, i);
				TyUI::FObj Q = MakeShared<FJsonObject>();
				Q->SetStringField(TEXT("name"), Dd.Name);
				Q->SetStringField(TEXT("text"), Dd.Text);
				Q->SetNumberField(TEXT("cost"), P.N().Cost * Dd.Cost);
				const int32 Own = Dd.Needs ? TyLab::Find(Dd.Needs) : -1;
				Q->SetStringField(TEXT("lock"), Own >= 0 && !GM->HasNode(Own) ? GM->NodeName(Own) : FString());
				Dt.Add(MakeShared<FJsonValueObject>(Q));
			}
			J->SetArrayField(TEXT("datas"), Dt);
			J->SetBoolField(TEXT("canMoe"), P.N().bMoe);
			J->SetBoolField(TEXT("moe"), P.bMoe);
			J->SetStringField(TEXT("name"), P.Name);
			J->SetStringField(TEXT("auto"), GM->FreshModelName(P));
			J->SetNumberField(TEXT("cost"), P.Cost());
			J->SetNumberField(TEXT("servers"), P.Servers());
			J->SetNumberField(TEXT("want"), P.Want);
			J->SetNumberField(TEXT("pays"), P.Pays() * GM->StartQuality(P) * (1.f + GM->Fame()));
			J->SetNumberField(TEXT("quality"), FMath::RoundToInt(GM->StartQuality(P) * 100.f));
			J->SetStringField(TEXT("why"), GM->WhyNotTrain(P));
			// how long it takes with the servers it would get, or with just enough of them if there are too few
			float Speed = 0.f;
			int32 Have = 0;
			for (APCBuildActor* M : GM->GetMachines()) if (GM->TrainsOn(M)) { Speed += M->State.Stats().AiScore * GM->HeatEarn * M->LinkFactor; Have++; }
			const int32 Use = FMath::Max(P.Servers(), P.Want > 0 ? P.Want : GM->TrainFree());
			Speed = Have > 0 ? Speed / Have * Use * (1.f + GM->Helpers()) : 0.f;
			J->SetNumberField(TEXT("eta"), Speed > 0.f ? P.Work() / Speed : -1.0);
			L->SetObjectField(TEXT("plan"), J);
		}
		O->SetObjectField(TEXT("lab"), L);
	}

	if (GM->Stage == 2)
	{
		// the server on the drawing board, the saved ones, and what the engineers are up to
		TyUI::FObj J = MakeShared<FJsonObject>();
		const FServerDesign& D = GM->Draft;
		const FBuildState B = D.Make();
		const FMachineStats S = B.Stats();
		J->SetStringField(TEXT("name"), D.Name);
		J->SetStringField(TEXT("gpu"), D.Gpu.ToString());
		J->SetStringField(TEXT("ram"), D.Ram.ToString());
		J->SetStringField(TEXT("cpu"), D.Cpu.ToString());
		J->SetStringField(TEXT("cooler"), D.Cooler.ToString());
		J->SetStringField(TEXT("drive"), D.Drive.ToString());
		J->SetStringField(TEXT("psu"), D.Psu.ToString());
		J->SetStringField(TEXT("board"), D.Board.ToString());
		J->SetStringField(TEXT("chassis"), D.Chassis.ToString());
		J->SetStringField(TEXT("switch"), D.Switch.ToString());
		J->SetBoolField(TEXT("liquid"), D.bLiquid);
		J->SetNumberField(TEXT("perRack"), D.PerRack);
		J->SetNumberField(TEXT("gpus"), D.Gpus);
		J->SetNumberField(TEXT("rams"), D.Rams);
		J->SetNumberField(TEXT("drives"), D.Drives);
		J->SetNumberField(TEXT("psuPick"), D.Psus);
		J->SetNumberField(TEXT("psus"), B.Psus.Num());
		J->SetNumberField(TEXT("ramGb"), S.RamGB);
		J->SetNumberField(TEXT("diskGb"), S.StorageGB);
		J->SetNumberField(TEXT("spaces"), GM->FreeSpaces());
		J->SetNumberField(TEXT("rackParts"), (double)GM->RackPrice(D, false));
		J->SetNumberField(TEXT("rackBuilt"), (double)GM->RackPrice(D, true));
		J->SetNumberField(TEXT("rackWatts"), S.Watts * D.PerRack);
		J->SetNumberField(TEXT("rackAir"), S.Watts * D.PerRack * (D.bLiquid ? TyHeat::LiquidAir : 1.f));
		J->SetNumberField(TEXT("rackNeeds"), TyNet::TrainingNeeds * D.PerRack);
		J->SetNumberField(TEXT("fits"), B.Gpus.Num());
		J->SetNumberField(TEXT("watts"), S.Watts);
		J->SetNumberField(TEXT("vram"), S.MaxVramGB);
		J->SetNumberField(TEXT("ai"), S.AiScore);
		J->SetNumberField(TEXT("price"), GM->DesignPrice(B));
		J->SetStringField(TEXT("err"), B.CheckBoot());
		float BestRate = 0.f;
		int32 BestJob = -1;
		for (int32 i = 0; i < Workloads().Num(); i++) { float W = 0.f; const float R = GM->EvalWorkload(S, i, W); if (R > BestRate) { BestRate = R; BestJob = i; } }
		J->SetNumberField(TEXT("rate"), BestRate);
		J->SetStringField(TEXT("job"), BestJob >= 0 ? Workloads()[BestJob].Name : TEXT(""));
		TArray<TSharedPtr<FJsonValue>> Choices, Saved, Missing, Staff, Switches, Groups;
		{
			// everything that could go in each place, with the rest of the server as it is
			FBuildState Bare;
			TArray<EPartCat> Before;
			const TPair<EPartCat, FName> Order[] = {{EPartCat::Case, D.Chassis}, {EPartCat::Motherboard, D.Board}, {EPartCat::CPU, D.Cpu}, {EPartCat::Cooler, D.Cooler}, {EPartCat::RAM, D.Ram}, {EPartCat::Storage, D.Drive}, {EPartCat::GPU, D.Gpu}, {EPartCat::PSU, D.Psu}};
			for (const auto& Slot : Order)
			{
				for (const FPartDef& P : FCatalog::All())
				{
					if (P.Stage != 2 || P.Cat != Slot.Key || (P.Cat == EPartCat::Case ? P.Tag3 != TEXT("Node") : !Bare.CanInstall(P).IsEmpty())) continue;
					TyUI::FObj Q = MakeShared<FJsonObject>();
					Q->SetStringField(TEXT("id"), P.Id.ToString());
					static const TCHAR* Slots[] = {TEXT("chassis"), TEXT("board"), TEXT("cpu"), TEXT("cooler"), TEXT("ram"), TEXT("drive"), TEXT("gpu"), TEXT("psu")};
					Q->SetStringField(TEXT("cat"), Slots[&Slot - Order]);
					Q->SetStringField(TEXT("name"), P.Label());
					Q->SetNumberField(TEXT("price"), P.Price);
					Q->SetNumberField(TEXT("gb"), P.Extra);
					Q->SetNumberField(TEXT("score"), P.Score);
					Q->SetNumberField(TEXT("ai"), P.Ai);
					Q->SetNumberField(TEXT("watts"), P.Watts);
					Choices.Add(MakeShared<FJsonValueObject>(Q));
				}
				if (Slot.Key <= EPartCat::Cooler) if (const FPartDef* P = FCatalog::Find(Slot.Value)) Bare.Install(*P);
			}
		}
		for (const FPartDef& P : FCatalog::All())
			if (P.Cat == EPartCat::Rack && P.Tag3 == TEXT("Switch"))
			{
				TyUI::FObj Q = MakeShared<FJsonObject>();
				Q->SetStringField(TEXT("id"), P.Id.ToString());
				Q->SetStringField(TEXT("name"), P.Label());
				Q->SetNumberField(TEXT("price"), P.Price);
				Q->SetNumberField(TEXT("gbps"), TyNet::SwitchGbps(P.Id));
				Switches.Add(MakeShared<FJsonValueObject>(Q));
			}
		for (const ATycoonGameMode::FRackGroup& G : GM->RackGroups())
		{
			TyUI::FObj Q = MakeShared<FJsonObject>();
			const FPartDef* Sw = FCatalog::Find(G.Switch);
			Q->SetStringField(TEXT("key"), G.Key);
			Q->SetStringField(TEXT("plan"), G.Plan);
			Q->SetStringField(TEXT("holds"), G.Holds);
			Q->SetNumberField(TEXT("racks"), G.Racks.Num());
			Q->SetNumberField(TEXT("servers"), G.Servers);
			Q->SetNumberField(TEXT("planCount"), G.PlanCount);
			Q->SetStringField(TEXT("switch"), G.Switch.IsNone() ? FString() : G.Switch.ToString());
			Q->SetStringField(TEXT("switchName"), Sw ? Sw->Label() : FString());
			Q->SetNumberField(TEXT("switchBack"), Sw ? ATycoonGameMode::SellPrice(*Sw) : 0);
			Q->SetBoolField(TEXT("liquid"), G.bLiquid);
			Q->SetBoolField(TEXT("slow"), G.bSlow);
			Q->SetNumberField(TEXT("watts"), G.Watts);
			Groups.Add(MakeShared<FJsonValueObject>(Q));
		}
		{
			const FPartDef* Kit = FCatalog::Find(FName("rack_liquid"));
			J->SetNumberField(TEXT("liquidPrice"), Kit ? Kit->Price : 0);
			J->SetNumberField(TEXT("liquidOwn"), GM->Truck.FindRef(FName("rack_liquid")));
		}
		for (const FServerDesign& P : GM->Servers)
		{
			TyUI::FObj Q = MakeShared<FJsonObject>();
			const FPartDef* G = FCatalog::Find(P.Gpu);
			Q->SetStringField(TEXT("name"), P.Name);
			Q->SetStringField(TEXT("text"), FString::Printf(TEXT("%d x %s"), P.Gpus, G ? *G->Label() : TEXT("?")));
			Q->SetNumberField(TEXT("price"), GM->DesignPrice(P.Make()));
			Saved.Add(MakeShared<FJsonValueObject>(Q));
		}
		J->SetArrayField(TEXT("choices"), Choices);
		J->SetArrayField(TEXT("switches"), Switches);
		J->SetArrayField(TEXT("groups"), Groups);
		J->SetArrayField(TEXT("saved"), Saved);
		O->SetObjectField(TEXT("design"), J);
		TyUI::FObj W = MakeShared<FJsonObject>();
		const ATycoonGameMode::FCrewCount& N = GM->Crew;
		W->SetNumberField(TEXT("coming"), N.Coming);
		W->SetNumberField(TEXT("boxes"), N.Boxes);
		W->SetNumberField(TEXT("building"), N.Building);
		W->SetNumberField(TEXT("waiting"), N.Waiting);
		W->SetNumberField(TEXT("slots"), N.Slots);
		W->SetNumberField(TEXT("running"), N.Ready);
		W->SetStringField(TEXT("need"), GM->StaffNeed);
		for (const auto& KV : GM->RackKit(0))
		{
			TyUI::FObj Q = MakeShared<FJsonObject>();
			Q->SetStringField(TEXT("name"), FCatalog::Find(KV.Key)->Label());
			Q->SetNumberField(TEXT("count"), KV.Value);
			Q->SetNumberField(TEXT("price"), FCatalog::Find(KV.Key)->Price);
			Missing.Add(MakeShared<FJsonValueObject>(Q));
		}
		W->SetArrayField(TEXT("missing"), Missing);
		for (TActorIterator<AStaffActor> It(C->GetWorld()); It; ++It) if (!It->IsActorBeingDestroyed()) Staff.Add(MakeShared<FJsonValueString>(It->Says()));
		W->SetArrayField(TEXT("staff"), Staff);
		O->SetObjectField(TEXT("crew"), W);
	}

	TArray<TSharedPtr<FJsonValue>> Parts;
	for (const FPartDef& D : FCatalog::All())
	{
		if (TyHeat::IsCord(D) || D.Stage >= 99 || (D.Cat == EPartCat::Cooling && (GM->Stage == 2 || ((D.Id == TEXT("ac_window") || D.Id == TEXT("fan_window")) && GM->Stage != 0)))) continue;
		FString Badge, Line;
		TyUI::Describe(D, Badge, Line);
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("id"), D.Id.ToString());
		J->SetStringField(TEXT("cat"), CatLabel(D.Tag1 == TEXT("Strip") ? EPartCat::Cable : D.Cat));
		J->SetStringField(TEXT("name"), D.Label());
		J->SetNumberField(TEXT("price"), D.Price);
		J->SetNumberField(TEXT("stage"), D.Stage);
		J->SetStringField(TEXT("badge"), Badge);
		J->SetStringField(TEXT("line"), Line);
		{
			// how much each part does for each kind of work, out of 100
			TArray<FString> Names; TArray<int32> Vals;
			auto Pct = [](float V, float Max) { return FMath::RoundToInt(100.f * FMath::Clamp(V / Max, 0.f, 1.f)); };
			const bool bServer = D.Tag1 == TEXT("Server");
			switch (D.Cat)
			{
			case EPartCat::CPU: Names = {TEXT("Hosting"), TEXT("Rendering"), TEXT("Mining")}; Vals = {Pct(FMath::Sqrt(D.Score), FMath::Sqrt(bServer ? 170.f : 32.f)), Pct(D.Score, bServer ? 170.f : 32.f), 4}; break;
			case EPartCat::Cooler: Names = {TEXT("Cooling"), TEXT("CPU speed")}; Vals = {Pct(D.Watts, D.Tag1 == TEXT("Server") ? 700.f : 400.f), Pct(CoolerBoost(D.Watts, bServer ? 300.f : 65.f) - 0.95f, 0.3f)}; break;
			case EPartCat::RAM: Names = {TEXT("Hosting"), TEXT("AI"), TEXT("Mining")}; Vals = {Pct(D.Extra, 64.f), Pct(D.Extra, 64.f), 4}; break;
			case EPartCat::Storage: Names = {TEXT("Hosting"), TEXT("AI"), TEXT("Mining")}; Vals = {Pct(FMath::Sqrt((float)D.Extra), FMath::Sqrt(D.Tag2 == TEXT("Server") ? 30000.f : 2000.f)), D.Tag1 == TEXT("HDD") ? 25 : 100, 4}; break;
			default: break;
			}
			if (Names.Num() > 0)
			{
				TArray<TSharedPtr<FJsonValue>> N, B;
				for (const FString& X : Names) N.Add(MakeShared<FJsonValueString>(X));
				for (int32 X : Vals) B.Add(MakeShared<FJsonValueNumber>(X));
				J->SetArrayField(TEXT("barNames"), N);
				J->SetArrayField(TEXT("bars"), B);
			}
		}
		if (D.Cat == EPartCat::GPU)
		{
			// every card is drawn on the same scale, garage to datacenter. It is logarithmic, or the gaming cards would all be slivers.
			float M = 2.f, R = 2.f, A = 2.f;
			for (const FPartDef& Other : FCatalog::All())
				if (Other.Cat == EPartCat::GPU) { M = FMath::Max(M, Other.Mine); R = FMath::Max(R, Other.Render); A = FMath::Max(A, Other.Ai); }
			auto Bar = [](float V, float Max) { return FMath::RoundToInt(100.f * FMath::Loge(FMath::Max(V, 1.f)) / FMath::Loge(Max)); };
			TArray<TSharedPtr<FJsonValue>> Bars, Scores;
			for (int32 V : {Bar(D.Mine, M), Bar(D.Render, R), Bar(D.Ai, A)}) Bars.Add(MakeShared<FJsonValueNumber>(V));
			for (float V : {D.Mine, D.Render, D.Ai}) Scores.Add(MakeShared<FJsonValueNumber>(FMath::RoundToInt(V)));
			J->SetArrayField(TEXT("bars"), Bars);
			J->SetArrayField(TEXT("scores"), Scores);
		}
		Parts.Add(MakeShared<FJsonValueObject>(J));
	}
	O->SetArrayField(TEXT("parts"), Parts);
	{
		TArray<TSharedPtr<FJsonValue>> Lines;
		for (const auto& KV : GM->Cart)
		{
			const FPartDef* D = FCatalog::Find(KV.Key);
			if (!D) continue;
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetStringField(TEXT("id"), KV.Key.ToString());
			J->SetStringField(TEXT("name"), D->Label());
			J->SetNumberField(TEXT("count"), KV.Value);
			J->SetNumberField(TEXT("price"), D->Price);
			Lines.Add(MakeShared<FJsonValueObject>(J));
		}
		O->SetArrayField(TEXT("cart"), Lines);
		O->SetNumberField(TEXT("cartTotal"), (double)GM->CartTotal());
	}

	TMap<FName, int32> Loose;
	for (APartActor* P : GM->Sellable()) Loose.FindOrAdd(P->PartId)++;
	TMap<FName, int32> InUse;
	for (ACoolerActor* Fan : GM->Standing()) { Loose.FindOrAdd(Fan->PartId)++; InUse.FindOrAdd(Fan->PartId)++; }
	{
		TArray<TSharedPtr<FJsonValue>> Computers;
		for (APCBuildActor* M : GM->SellableMachines())
		{
			TyUI::FObj J = MakeShared<FJsonObject>();
			J->SetStringField(TEXT("id"), FString::Printf(TEXT("%u"), M->GetUniqueID()));
			const bool bEmpty = M->State.Board.IsNone() && M->State.Gpus.Num() == 0 && M->State.Psus.Num() == 0;
			J->SetStringField(TEXT("name"), !M->MachineName.IsEmpty() ? M->Handle() : bEmpty ? TEXT("Empty case") : TEXT("Unfinished PC"));
			J->SetStringField(TEXT("summary"), M->bFinished ? M->State.Summary() : FCatalog::Find(M->State.Case) ? FCatalog::Find(M->State.Case)->Label() : FString());
			J->SetNumberField(TEXT("price"), ATycoonGameMode::MachinePrice(M));
			Computers.Add(MakeShared<FJsonValueObject>(J));
		}
		O->SetArrayField(TEXT("computers"), Computers);
	}
	TArray<TSharedPtr<FJsonValue>> Selling;
	for (const auto& KV : Loose)
	{
		const FPartDef* D = FCatalog::Find(KV.Key);
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("id"), KV.Key.ToString());
		J->SetStringField(TEXT("name"), D->Label());
		J->SetNumberField(TEXT("count"), KV.Value);
		J->SetNumberField(TEXT("price"), ATycoonGameMode::SellPrice(*D));
		J->SetNumberField(TEXT("inUse"), InUse.FindRef(KV.Key));
		Selling.Add(MakeShared<FJsonValueObject>(J));
	}
	O->SetArrayField(TEXT("sell"), Selling);

	TArray<TSharedPtr<FJsonValue>> Designs;
	const auto& Tiers = ATycoonGameMode::PrebuiltTiers();
	for (int32 i = 0; GM->bBooted && i < Tiers.Num(); i++)
	{
		const FBuildState& B = Tiers[i].State;
		const FMachineStats St = B.Stats();
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetNumberField(TEXT("i"), i);
		J->SetStringField(TEXT("id"), B.Case.ToString());
		J->SetStringField(TEXT("name"), FString::Printf(TEXT("%s PC"), Tiers[i].Name));
		J->SetStringField(TEXT("badge"), B.Summary());
		J->SetStringField(TEXT("line"), FString::Printf(TEXT("%d GB memory, %d graphics card%s, %.0f W"), St.RamGB, St.GpuCount, St.GpuCount == 1 ? TEXT("") : TEXT("s"), St.Watts));
		J->SetNumberField(TEXT("price"), Tiers[i].Price);
		Designs.Add(MakeShared<FJsonValueObject>(J));
	}
	O->SetArrayField(TEXT("designs"), Designs);

	static const TCHAR* Places[] = {TEXT("Garage"), TEXT("Warehouse"), TEXT("Datacenter"), TEXT("Gigafactory")};
	TArray<TSharedPtr<FJsonValue>> Machines;
	for (APCBuildActor* M : GM->GetMachines())
	{
		const FMachineStats S = M->State.Stats();
		TyUI::FObj J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("name"), M->MachineName);
		J->SetStringField(TEXT("handle"), M->Handle());
		J->SetStringField(TEXT("summary"), M->State.Summary());
		J->SetNumberField(TEXT("income"), M->Income);
		J->SetNumberField(TEXT("watts"), M->Watts);
		J->SetNumberField(TEXT("job"), M->WorkloadIdx);
		J->SetStringField(TEXT("status"), !M->Outlet ? TEXT("no power") : M->Outlet->bTripped ? TEXT("breaker tripped") : !M->Net ? TEXT("no internet") : M->bRunning ? (GM->HeatEarn < 0.99f ? TEXT("running hot") : M->LinkFactor < 0.97f ? TEXT("internet too slow") : M->bTraining ? TEXT("training") : TEXT("running")) : TEXT("idle"));
		TArray<TSharedPtr<FJsonValue>> Jobs;
		for (int32 k = 0; k < Workloads().Num(); k++)
		{
			const FWorkloadDef& W = Workloads()[k];
			float Watts = 0.f;
			const float Rate = GM->EvalWorkload(S, k, Watts);
			FString Why;
			if (Rate < 0.f)
			{
				if (W.Stage > GM->Stage) Why = Places[FMath::Clamp(W.Stage, 0, 3)];
				else if (W.bNeedsGpu && S.GpuCount == 0) Why = TEXT("Needs a GPU");
				else if (S.MaxVramGB < W.MinVramGB) Why = FString::Printf(TEXT("Needs a %d GB card"), W.MinVramGB);
				else if (S.RamGB < W.MinRamGB) Why = FString::Printf(TEXT("Needs %d GB RAM"), W.MinRamGB);
				else if (S.StorageGB < W.MinStorageGB) Why = FString::Printf(TEXT("Needs %d GB disk"), W.MinStorageGB);
				else Why = TEXT("Can't run this");
			}
			TyUI::FObj JJ = MakeShared<FJsonObject>();
			JJ->SetBoolField(TEXT("ok"), Rate >= 0.f);
			JJ->SetNumberField(TEXT("rate"), FMath::Max(0.f, FMath::RoundToFloat(Rate * 10.f) / 10.f));
			JJ->SetStringField(TEXT("why"), Why);
			Jobs.Add(MakeShared<FJsonValueObject>(JJ));
		}
		J->SetArrayField(TEXT("jobs"), Jobs);
		Machines.Add(MakeShared<FJsonValueObject>(J));
	}
	O->SetArrayField(TEXT("machines"), Machines);

	TArray<TSharedPtr<FJsonValue>> Term;
	for (int32 i = FMath::Max(0, C->TermLog.Num() - 300); i < C->TermLog.Num(); i++) Term.Add(MakeShared<FJsonValueString>(C->TermLog[i]));
	O->SetArrayField(TEXT("term"), Term);
	return TyUI::ToString(O);
}

void UTycoonUI::Call(const FString& Cmd)
{
	ATycoonPlayerController* C = PC.Get();
	ATycoonGameMode* GM = C ? C->GetWorld()->GetAuthGameMode<ATycoonGameMode>() : nullptr;
	if (!GM) return;
	FString Verb = Cmd, Arg;
	Cmd.Split(TEXT(" "), &Verb, &Arg);
	NextPush = 0.0;

	if (Verb == TEXT("click")) { TySfx::Play(C->GetWorld(), TEXT("click"), 0.5f, 0.04f); return; }
	if (Verb == TEXT("menu")) { if (C->Menu != 0 || Arg == TEXT("open")) C->MenuCommand(Arg); return; }
	if (C->bUIOpen)
	{
		if (Verb == TEXT("close")) C->SetUI(false);
		else if (Verb == TEXT("buy")) GM->BuyPart(FName(*Arg));
		else if (Verb == TEXT("sellpart"))
		{
			FString Id = Arg, Count;
			if (Arg.Split(TEXT(" "), &Id, &Count)) GM->SellParts(FName(*Id), FMath::Clamp(FCString::Atoi(*Count), 1, 9999));
			else GM->SellPart(FName(*Id));
		}
		else if (Verb == TEXT("sellpc")) GM->SellMachine((uint32)FCString::Strtoui64(*Arg, nullptr, 10));
		else if (Verb == TEXT("cart"))
		{
			FString What = Arg, Id;
			Arg.Split(TEXT(" "), &What, &Id);
			if (What == TEXT("add")) GM->CartAdd(FName(*Id), 1);
			else if (What == TEXT("sub")) GM->CartAdd(FName(*Id), -1);
			else if (What == TEXT("set"))
			{
				FString Part = Id, Count;
				if (Id.Split(TEXT(" "), &Part, &Count)) GM->CartSet(FName(*Part), FCString::Atoi(*Count));
			}
			else if (What == TEXT("racks")) // everything another so many servers need to stand in
			{
				for (const auto& KV : GM->RackKit(FMath::Clamp(FCString::Atoi(*Id), 0, ATycoonGameMode::MaxCart))) GM->CartAdd(KV.Key, KV.Value);
			}
			else if (What == TEXT("clear")) GM->Cart.Reset();
			else if (What == TEXT("order")) GM->Checkout();
		}
		else if (Verb == TEXT("prebuilt"))
		{
			FString Which = Arg, Count;
			Arg.Split(TEXT(" "), &Which, &Count);
			for (int32 k = FMath::Clamp(FCString::Atoi(*Count), 1, 20); k > 0; k--)
				if (!GM->BuyPrebuilt(FCString::Atoi(*Which))) break;
		}
		else if (Verb == TEXT("coinbuy") || Verb == TEXT("coinsell"))
		{
			FString Amount = Arg, Which;
			Arg.Split(TEXT(" "), &Amount, &Which);
			const int32 c = FMath::Clamp(FCString::Atoi(*Which), 0, TyCoin::Num - 1);
			// 250 is dollars, 50% is a share of your cash or of the coins you hold
			const double V = FMath::Max(0.0, FCString::Atod(*Amount)), Worth = GM->Coin[c].Held * GM->CoinPrice(c);
			const bool bShare = Amount.EndsWith(TEXT("%"));
			if (Verb == TEXT("coinbuy")) GM->BuyCoins(FMath::Min(bShare ? GM->Cash * FMath::Min(V, 100.0) / 100.0 : V, GM->Cash), c);
			else if (Worth > 0.0) GM->SellCoins(bShare ? V / 100.0 : V / Worth, c);
		}
		else if (Verb == TEXT("mine")) GM->MineAll(FCString::Atoi(*Arg));
		else if (Verb == TEXT("kev"))
		{
			if (Arg == TEXT("mine")) GM->bAutoMine = !GM->bAutoMine;
			else if (Arg == TEXT("sell")) GM->bAutoSell = !GM->bAutoSell;
			else if (Arg.StartsWith(TEXT("above "))) { GM->KevAt = FMath::Clamp(FCString::Atof(*Arg.Mid(6)), 5.f, 100.f); GM->bAutoSell = true; }
			else if (Arg.StartsWith(TEXT("price ")))
			{
				FString Which, Usd;
				if (Arg.Mid(6).Split(TEXT(" "), &Which, &Usd)) GM->SellAt[FMath::Clamp(FCString::Atoi(*Which), 0, TyCoin::Num - 1)] = FMath::Max(0.0, FCString::Atod(*Usd));
			}
		}
		else if (Verb == TEXT("electrician")) GM->BuyBreaker();
		else if (Verb == TEXT("hire")) GM->HireTech(FCString::Atoi(*Arg) < 0 ? -1 : 1);
		else if (Verb == TEXT("trader")) GM->ToggleTrader();
		else if (Verb == TEXT("move")) { if (GM->Upgrade()) C->SetUI(false); }
		else if (Verb == TEXT("term")) C->TermExec(Arg);
		else if (Verb == TEXT("netplan")) GM->BuyNetPlan();
		else if (Verb == TEXT("train"))
		{
			FString What = Arg, Val;
			Arg.Split(TEXT(" "), &What, &Val);
			TyLab::FPlan& P = GM->Plan;
			const int32 N = FCString::Atoi(*Val);
			if (What == TEXT("node") && N >= 0 && N < TyLab::Nodes().Num() && N != P.Node)
			{
				P = TyLab::FPlan();
				P.Node = N;
				// half of what is free to start with, so the rest keeps earning
				P.Want = FMath::Max(P.Servers(), GM->TrainFree() / 2);
			}
			else if (What == TEXT("company")) // the theme, then the name
			{
				FString Theme = Val, Name;
				Val.Split(TEXT(" "), &Theme, &Name);
				GM->StartCompany(FCString::Atoi(*Theme), Name);
			}
			else if (What == TEXT("want")) P.Want = N <= 0 ? 0 : FMath::Max(N, P.Servers());
			else if (What == TEXT("servers"))
			{
				// a run can get more or fewer servers while it is going
				FString Which = Val, Count;
				Val.Split(TEXT(" "), &Which, &Count);
				const int32 i = FCString::Atoi(*Which), C2 = FCString::Atoi(*Count);
				if (GM->Runs.IsValidIndex(i)) GM->Runs[i].Want = C2 <= 0 ? 0 : FMath::Clamp(C2, GM->Runs[i].Servers(), FMath::Max(GM->Runs[i].Servers(), GM->TrainFree(i)));
			}
			else if (What == TEXT("open")) GM->OpenModel(N);
			else if (What == TEXT("data")) P.Data = FMath::Clamp(N, 0, TyLab::Datas - 1);
			else if (What == TEXT("moe")) { P.bMoe = N > 0 && P.N().bMoe; if (P.Want > 0) P.Want = FMath::Max(P.Want, P.Servers()); }
			else if (What == TEXT("name")) P.Name = Val.Left(24).TrimStartAndEnd();
			else if (What == TEXT("start")) { if (GM->StartTraining(P)) P.Name.Empty(); }
			else if (What == TEXT("release")) GM->ReleaseModel(N, Val.EndsWith(TEXT("open")));
			else if (What == TEXT("cancel")) GM->CancelRun(N);
		}
		else if (Verb == TEXT("truck")) { if (Arg.StartsWith(TEXT("back "))) GM->SendBack(FName(*Arg.Mid(5))); }
		else if (Verb == TEXT("crah")) GM->BuyCrah();
		else if (Verb == TEXT("racks"))
		{
			// what to do, with which group, and with what
			TArray<FString> W;
			Arg.ParseIntoArray(W, TEXT(" "));
			if (W.Num() >= 2) GM->RackAction(W[0], W[1], W.Num() > 2 ? W[2] : FString());
		}
		else if (Verb == TEXT("design"))
		{
			FString What = Arg, Val;
			Arg.Split(TEXT(" "), &What, &Val);
			FServerDesign& D = GM->Draft;
			const int32 N = FCString::Atoi(*Val);
			if (What == TEXT("gpu") && FCatalog::Find(FName(*Val))) D.Gpu = FName(*Val);
			else if (What == TEXT("ram") && FCatalog::Find(FName(*Val))) D.Ram = FName(*Val);
			else if (What == TEXT("cpu") && FCatalog::Find(FName(*Val))) D.Cpu = FName(*Val);
			else if (What == TEXT("cooler") && FCatalog::Find(FName(*Val))) D.Cooler = FName(*Val);
			else if (What == TEXT("drive") && FCatalog::Find(FName(*Val))) D.Drive = FName(*Val);
			else if (What == TEXT("switch") && FCatalog::Find(FName(*Val))) D.Switch = FName(*Val);
			else if (What == TEXT("drives")) D.Drives = FMath::Clamp(N, 1, 4);
			else if (What == TEXT("psus")) D.Psus = FMath::Clamp(N, 0, 4);
			else if (What == TEXT("perrack")) D.PerRack = FMath::Clamp(N, 1, 8);
			else if (What == TEXT("liquid")) D.bLiquid = N > 0;
			else if (What == TEXT("racks")) GM->OrderRacks(N, Val.EndsWith(TEXT("built")));
			else if (What == TEXT("new")) { D = FServerDesign(); }
			else if (What == TEXT("gpus")) D.Gpus = FMath::Clamp(N, 1, 8);
			else if (What == TEXT("rams")) D.Rams = FMath::Clamp(N, 1, 8);
			else if (What == TEXT("name")) D.Name = Val.Left(24).TrimStartAndEnd();
			else if (What == TEXT("save"))
			{
				GM->SaveDraft();
				GM->Notify(FString::Printf(TEXT("Saved %s."), *D.Name));
			}
			else if (What == TEXT("load") && GM->Servers.IsValidIndex(N)) D = GM->Servers[N];
			else if (What == TEXT("delete") && GM->Servers.IsValidIndex(N)) GM->Servers.RemoveAt(N);
			else if (What == TEXT("order")) { GM->SaveDraft(); GM->OrderServers(D, N); }
		}
		return;
	}
	if (!C->Build.bActive()) return;
	if (Verb == TEXT("fit"))
	{
		const uint32 Key = (uint32)FCString::Atoi64(*Arg);
		for (APartActor* P : C->PartsNearby()) if (P->GetUniqueID() == Key) { C->BeginFit(P); break; }
	}
	else if (Verb == TEXT("power")) { if (!C->Build.bFitting()) C->BuildPower(); }
	else if (Verb == TEXT("remove")) { if (!C->Build.bFitting()) C->BuildRemove(); }
	else if (Verb == TEXT("pickup")) { if (!C->Build.bFitting()) C->BuildPickUp(); }
	else if (Verb == TEXT("fitall"))
	{
		APCBuildActor* B = C->Build.PC.Get();
		if (B && !C->Build.bFitting() && GM->KnowsBuild(B))
		{
			if (GM->AutoAssemble(B, 99) > 0) TySfx::Play(C->GetWorld(), TEXT("install"));
			else GM->Notify(TEXT("Nothing lying around here fits this machine right now."));
		}
	}
	else if (Verb == TEXT("staffbuild"))
	{
		APCBuildActor* B = C->Build.PC.Get();
		if (B && !C->Build.bFitting() && GM->Techs > 0)
		{
			B->bStaffBuild = true;
			C->ExitBuild();
			GM->Notify(TEXT("An engineer will put this one together from the parts lying around it, then set it up."));
		}
	}
	else if (Verb == TEXT("done")) C->ExitBuild();
	else if (Verb == TEXT("back")) { if (C->Build.bFitting()) C->CancelFit(); else C->ExitBuild(); }
	// keys (Esc, mouse) belong to the game again after a tray click
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}
