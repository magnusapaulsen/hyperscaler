// The laptop: a small desktop OS with a browser (shop, exchange, hiring, property) and a terminal.
#include "TycoonPlayer.h"
#include "TycoonGame.h"
#include "TycoonActors.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"

namespace Lap
{
	static FString Cash(double V)
	{
		return FString::Printf(TEXT("$%s"), *FText::AsNumber((int64)FMath::RoundToInt64(V)).ToString());
	}

	static FLinearColor Hex(uint32 C, float A = 1.f)
	{
		FLinearColor L = FLinearColor::FromSRGBColor(FColor((C >> 16) & 255, (C >> 8) & 255, C & 255));
		L.A = A;
		return L;
	}

	static const TCHAR* Cmd[] = {TEXT("host"), TEXT("render"), TEXT("mine"), TEXT("rent"), TEXT("ai"), TEXT("tune")};

	// One plain sentence that tells the player what the part is for.
	static void Describe(const FPartDef& D, FString& A, FString& B)
	{
		const int32 N = (int32)D.Score;
		switch (D.Cat)
		{
		case EPartCat::Case:
			A = D.Tag1 == TEXT("Mining") ? TEXT("Fits any motherboard") : D.Tag1 == TEXT("mATX") ? TEXT("Fits the small motherboard") : TEXT("Fits small + standard boards");
			B = FString::Printf(TEXT("Room for %d graphics card%s"), D.Extra, D.Extra > 1 ? TEXT("s") : TEXT(""));
			break;
		case EPartCat::Motherboard:
			A = FString::Printf(TEXT("Takes %d graphics card%s"), N, N > 1 ? TEXT("s") : TEXT(""));
			B = FString::Printf(TEXT("%d sticks of RAM"), D.Extra);
			break;
		case EPartCat::CPU:
			A = FString::Printf(TEXT("Power %.0f, draws %.0fW"), D.Score, D.Watts);
			B = D.Tag2 == TEXT("iGPU") ? TEXT("Works without a graphics card") : TEXT("Needs a graphics card to start");
			break;
		case EPartCat::Cooler:
			A = FString::Printf(TEXT("Cools processors up to %.0fW"), D.Watts);
			B = D.Tag1;
			break;
		case EPartCat::RAM:
			A = FString::Printf(TEXT("%dGB of memory"), D.Extra);
			B = D.Tag1;
			break;
		case EPartCat::Storage:
			A = FString::Printf(TEXT("%dGB of storage"), D.Extra);
			B = D.Tag1 == TEXT("HDD") ? TEXT("Big and cheap") : TEXT("Fast");
			break;
		case EPartCat::GPU:
			A = FString::Printf(TEXT("Mining %.0f, rendering %.0f, AI %.0f, %dGB VRAM"), D.Mine, D.Render, D.Ai, D.Extra);
			B = FString::Printf(TEXT("Draws %.0fW from your PSU"), D.Watts);
			break;
		case EPartCat::PSU:
			A = FString::Printf(TEXT("Feeds up to %.0fW of parts"), D.Watts);
			B = D.Tag1;
			break;
		default: break;
		}
	}

	static UTexture2D* Thumb(FName Id)
	{
		static TMap<FName, TWeakObjectPtr<UTexture2D>> Cache;
		static TSet<FName> Missing;
		if (Missing.Contains(Id)) return nullptr;
		if (TWeakObjectPtr<UTexture2D>* F = Cache.Find(Id)) if (F->IsValid()) return F->Get();
		const FString Path = FPaths::ProjectDir() / TEXT("Data/Thumbs") / (Id.ToString() + TEXT(".png"));
		UTexture2D* T = FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
		if (!T) { Missing.Add(Id); return nullptr; }
		T->AddToRoot();
		Cache.Add(Id, T);
		return T;
	}
}
using Lap::Hex;

// ---------------------------------------------------------------- terminal logic

void ATycoonPlayerController::TermExec(const FString& Line)
{
	ATycoonGameMode* GM = GetWorld()->GetAuthGameMode<ATycoonGameMode>();
	if (!GM) return;
	auto Say = [this](const FString& T) { TermLog.Add(T); };
	Say(TEXT("> ") + Line);
	TArray<FString> W;
	Line.ToLower().ParseIntoArrayWS(W);
	if (W.Num() == 0) return;
	TArray<APCBuildActor*> Ms = GM->GetMachines();
	static const TCHAR* Jobs[] = {TEXT("hosting"), TEXT("render"), TEXT("mine"), TEXT("rent"), TEXT("inference"), TEXT("training")};
	auto JobFor = [](const FString& S)
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(Jobs); i++) if (S == Jobs[i] || S == Lap::Cmd[i]) return i;
		return -1;
	};
	// a machine's name, "all", or "rack2" for everything in the second rack
	auto Select = [&](const FString& Who, TArray<APCBuildActor*>& Out)
	{
		if (Who == TEXT("all")) { Out = Ms; if (Out.Num() == 0) { Say(TEXT("  you have no machines yet")); return false; } return true; }
		for (APCBuildActor* M : Ms) if (M->Handle() == Who) { Out.Add(M); return true; }
		if (Who.StartsWith(TEXT("rack")) && Who.Mid(4).IsNumeric())
		{
			TArray<ARackActor*> Racks;
			for (TActorIterator<ARackActor> It(GetWorld()); It; ++It) Racks.Add(*It);
			Racks.Sort([](const ARackActor& A, const ARackActor& B)
			{
				const FVector P = A.GetActorLocation(), Q = B.GetActorLocation();
				return !FMath::IsNearlyEqual(P.Y, Q.Y, 50.0) ? P.Y < Q.Y : P.X < Q.X;
			});
			const int32 I = FCString::Atoi(*Who.Mid(4)) - 1;
			if (!Racks.IsValidIndex(I)) { Say(FString::Printf(TEXT("  you have %d rack%s"), Racks.Num(), Racks.Num() == 1 ? TEXT("") : TEXT("s"))); return false; }
			Out = Racks[I]->Nodes();
			if (Out.Num() == 0) { Say(TEXT("  that rack is empty")); return false; }
			return true;
		}
		Say(FString::Printf(TEXT("  there's no machine called %s. Type ls to see them"), *Who));
		return false;
	};
	const FString& C = W[0];
	if (C == TEXT("help"))
	{
		Say(TEXT("  ls                          your machines, what they do and what they earn"));
		Say(TEXT("  set pc1 hosting             give a machine a job"));
		Say(TEXT("      jobs: hosting  render  mine  rent  inference  training"));
		Say(TEXT("  set pc1 mine garagecoin     mine a certain coin: garagecoin  pizzatoken  moonrock"));
		Say(TEXT("  set all render              every machine at once"));
		Say(TEXT("  set rack2 inference         every server in a rack"));
		Say(TEXT("  stop pc1                    stop a machine (also: stop all)"));
		Say(TEXT("  name pc1 beast              rename a machine"));
		Say(TEXT("  wallet                      your coins"));
		Say(TEXT("  sell                        sell all your coins"));
		Say(TEXT("  clear                       clear the screen"));
		Say(TEXT("  newgame                     start over from the garage"));
		Say(TEXT("  Tab finishes a word for you. Arrow up brings back your last command."));
	}
	else if (C == TEXT("clear")) TermLog.Reset();
	else if (C == TEXT("newgame"))
	{
		if (W.Num() > 1 && W[1] == TEXT("yes")) { TermLog.Reset(); SetUI(false); GM->NewGame(); }
		else
		{
			Say(TEXT("  This starts over from the garage with $600."));
			Say(TEXT("  If you're sure, type: newgame yes"));
		}
	}
	else if (C == TEXT("ls"))
	{
		if (Ms.Num() == 0) { Say(TEXT("  no machines yet. Build a PC, power it on and cable it up.")); return; }
		Say(FString::Printf(TEXT("  %-12s %-20s %-11s %-16s %s"), TEXT("MACHINE"), TEXT("JOB"), TEXT("EARNS"), TEXT("STATUS"), TEXT("BEST")));
		for (APCBuildActor* M : Ms)
		{
			FString Job = M->WorkloadIdx >= 0 ? Jobs[M->WorkloadIdx] : TEXT("idle");
			if (M->WorkloadIdx == 2) Job += FString(TEXT(" ")) + FString(TyCoin::Def(GM->CoinFor(M)).Name).ToLower();
			int32 Best = -1; float BestRate = 0.f;
			for (int32 j = 0; j < UE_ARRAY_COUNT(Jobs); j++)
			{
				float X = 0.f;
				const float R = GM->EvalWorkload(M->State.Stats(), j, X, GM->CoinFor(M));
				if (R > BestRate) { BestRate = R; Best = j; }
			}
			const FString BestText = Best < 0 ? FString(TEXT("-")) : Best == M->WorkloadIdx ? FString(TEXT("already on it")) : FString::Printf(TEXT("%s +$%.2f/s"), Jobs[Best], BestRate);
			const TCHAR* Status = !M->Outlet ? TEXT("no power") : !M->Net ? TEXT("no internet") : M->bRunning ? TEXT("running") : TEXT("stopped");
			Say(FString::Printf(TEXT("  %-12s %-20s %-11s %-16s %s"), *M->Handle(), *Job, *FString::Printf(TEXT("$%.2f/s"), M->Income), Status, *BestText));
		}
	}
	else if (C == TEXT("wallet"))
		for (int32 c = 0; c < TyCoin::Num; c++)
			Say(FString::Printf(TEXT("  %.3f %-4s  x  $%.2f  =  %s"), GM->Coin[c].Held, TyCoin::Def(c).Sym, GM->CoinPrice(c), *Lap::Cash(GM->Coin[c].Held * GM->CoinPrice(c))));
	else if (C == TEXT("sell"))
	{
		const double V = GM->WalletUsd();
		if (V <= 0.01) { Say(TEXT("  nothing to sell")); return; }
		for (int32 c = 0; c < TyCoin::Num; c++) if (GM->Coin[c].Held > 0.0) GM->SellCoins(1.0, c);
		Say(FString::Printf(TEXT("  sold for %s"), *Lap::Cash(V)));
	}
	else if (C == TEXT("name"))
	{
		if (W.Num() != 3) { Say(TEXT("  like this: name pc1 beast   (one word)")); return; }
		APCBuildActor* M = nullptr;
		for (APCBuildActor* X : Ms) if (X->Handle() == W[1]) M = X;
		if (!M) { Say(FString::Printf(TEXT("  there's no machine called %s. Type ls to see them"), *W[1])); return; }
		const FString& N = W[2];
		if (N.Len() > 12 || N == TEXT("all") || N.StartsWith(TEXT("rack"))) { Say(TEXT("  pick another name: up to 12 letters, and not all or rack")); return; }
		for (APCBuildActor* X : Ms) if (X != M && X->Handle() == N) { Say(TEXT("  another machine is already called that")); return; }
		M->MachineName = N;
		Say(FString::Printf(TEXT("  %s is now called %s"), *W[1], *N));
	}
	else if (C == TEXT("stop"))
	{
		if (W.Num() != 2) { Say(TEXT("  like this: stop pc1   or: stop all")); return; }
		TArray<APCBuildActor*> Sel;
		if (!Select(W[1], Sel)) return;
		for (APCBuildActor* M : Sel) { M->WorkloadIdx = -1; Say(FString::Printf(TEXT("  %s stopped"), *M->Handle())); }
	}
	else if (C == TEXT("set") || C == TEXT("run"))
	{
		if (W.Num() < 3) { Say(TEXT("  like this: set pc1 hosting   (type help for the rest)")); return; }
		const int32 Job = JobFor(W[2]);
		if (Job < 0) { Say(TEXT("  no job called that. Jobs: hosting  render  mine  rent  inference  training")); return; }
		int32 Pick = -1;
		if (Job == 2 && W.Num() > 3)
		{
			Pick = -3;
			if (W[3] == TEXT("best")) { Say(TEXT("  pick a coin yourself. Finding the one that pays best is Kev's job (CrewUp)")); return; }
			for (int32 c = 0; c < TyCoin::Num; c++)
				if (W[3] == FString(TyCoin::Def(c).Name).ToLower() || W[3] == FString(TyCoin::Def(c).Sym).ToLower()) Pick = c;
			if (Pick == -3) { Say(TEXT("  no coin called that. Coins: garagecoin  pizzatoken  moonrock")); return; }
		}
		TArray<APCBuildActor*> Sel;
		if (!Select(W[1], Sel)) return;
		for (APCBuildActor* M : Sel)
		{
			float Watts = 0.f;
			const int32 WasPick = M->CoinPick;
			if (Job == 2) M->CoinPick = Pick;
			const float Rate = GM->EvalWorkload(M->State.Stats(), Job, Watts, GM->CoinFor(M));
			const FWorkloadDef& D = Workloads()[Job];
			if (Rate < 0.f)
			{
				M->CoinPick = WasPick;
				if (D.Stage > GM->Stage) Say(FString::Printf(TEXT("  %s unlocks in a bigger location"), Jobs[Job]));
				else Say(FString::Printf(TEXT("  %s can't do that. It needs%s %dGB RAM, %dGB disk, %dGB VRAM"), *M->Handle(), D.bNeedsGpu ? TEXT(" a graphics card,") : TEXT(""), D.MinRamGB, D.MinStorageGB, D.MinVramGB));
				continue;
			}
			M->WorkloadIdx = Job;
			const FString What = Job != 2 ? FString(Jobs[Job]) : FString(TEXT("mining ")) + TyCoin::Def(GM->CoinFor(M)).Name;
			Say(FString::Printf(TEXT("  %s: %s, about +$%.2f/s at %.0fW"), *M->Handle(), *What, Rate, Watts));
		}
	}
	else Say(TEXT("  command not found. Type help"));
}

void ATycoonPlayerController::TickTerminal()
{
	static const FKey Letters[] = {EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M,
		EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z};
	static const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	if (TermLine.Len() < 60)
	{
		for (int32 i = 0; i < 26; i++) if (WasInputKeyJustPressed(Letters[i])) TermLine.AppendChar(TEXT('a') + i);
		for (int32 i = 0; i < 10; i++) if (WasInputKeyJustPressed(Digits[i])) TermLine.AppendChar(TEXT('0') + i);
		if (WasInputKeyJustPressed(EKeys::SpaceBar)) TermLine.AppendChar(TEXT(' '));
	}
	if (WasInputKeyJustPressed(EKeys::BackSpace)) TermLine.LeftChopInline(1);
	if (WasInputKeyJustPressed(EKeys::Enter))
	{
		const FString L = TermLine;
		TermLine.Empty();
		TermExec(L);
	}
}

// ---------------------------------------------------------------- drawing

void ATycoonHUD::Btn(const FString& Label, float X, float Y, float W, float H, FLinearColor C, FLinearColor TextC, TFunction<void()> Fn, bool bEnabled, float Scale)
{
	const bool bHover = bEnabled && Mouse.X >= X * S && Mouse.X <= (X + W) * S && Mouse.Y >= Y * S && Mouse.Y <= (Y + H) * S;
	if (!bEnabled) { C = FLinearColor(C.R * 0.4f + 0.15f, C.G * 0.4f + 0.15f, C.B * 0.4f + 0.15f, C.A); TextC.A *= 0.5f; }
	else if (bHover) { C = FMath::Lerp(C, FLinearColor::White, 0.16f); C.A = 1.f; }
	const float Grow = bHover ? 2.f : 0.f;
	Rect(X - Grow, Y - Grow, W + Grow * 2, H + Grow * 2, C);
	float TW = 0, TH = 0;
	GetTextSize(Label, TW, TH, Font, S * Scale);
	DrawText(Label, TextC, X * S + (W * S - TW) * 0.5f, Y * S + (H * S - TH) * 0.5f, Font, S * Scale, false);
	if (bEnabled && Fn) Btns.Add({X * S, Y * S, W * S, H * S, Fn});
}

void ATycoonHUD::DrawLaptop(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	float MX = -1, MY = -1;
	PC->GetMousePosition(MX, MY);
	Mouse = FVector2D(MX, MY);
	const float T = GetWorld()->GetTimeSeconds();

	// bezel + wallpaper
	Rect(60, 30, 1800, 1020, Hex(0x0b0c0e));
	for (int32 i = 0; i < 48; i++)
		Rect(84, 54 + i * 20.25f, 1752, 20.5f, FMath::Lerp(Hex(0x1b2a4a), Hex(0x6a3d6e), i / 47.f));
	// taskbar
	Rect(84, 974, 1752, 52, Hex(0x0d1018, 0.92f));
	Btn(TEXT("Desktop"), 96, 980, 140, 40, PC->App == 0 ? Hex(0x2d3b5e) : Hex(0x171c2b), FLinearColor::White, [PC]() { PC->App = 0; }, true, 0.9f);
	Btn(TEXT("Browser"), 244, 980, 140, 40, PC->App == 1 ? Hex(0x2d3b5e) : Hex(0x171c2b), FLinearColor::White, [PC]() { PC->App = 1; }, true, 0.9f);
	Btn(TEXT("Terminal"), 392, 980, 140, 40, PC->App == 2 ? Hex(0x2d3b5e) : Hex(0x171c2b), FLinearColor::White, [PC]() { PC->App = 2; }, true, 0.9f);
	Txt(Lap::Cash(GM->Cash), 1480, 984, Hex(0x6dffa0), 1.f);
	Btn(TEXT("Close"), 1716, 980, 110, 40, Hex(0x8c2f39), FLinearColor::White, [PC]() { PC->SetUI(false); }, true, 0.9f);

	if (PC->App == 0)
	{
		struct FIcon { const TCHAR* Name; const TCHAR* Glyph; uint32 Col; int32 App; int32 Site; };
		const FIcon Icons[] = {
			{TEXT("PartHaus"), TEXT("PH"), 0xf26a1b, 1, 0},
			{TEXT("CoinBay"), TEXT("CB"), 0x12b886, 1, 1},
			{TEXT("CrewUp"), TEXT("CU"), 0xf2c200, 1, 2},
			{TEXT("SpaceFinder"), TEXT("SF"), 0x3b6ef5, 1, 3},
			{TEXT("Terminal"), TEXT(">_"), 0x111318, 2, 0},
		};
		for (int32 i = 0; i < 5; i++)
		{
			const FIcon I = Icons[i];
			const float X = 140, Y = 100 + i * 170;
			Btn(I.Glyph, X, Y, 112, 112, Hex(I.Col), FLinearColor::White, [PC, I]() { PC->App = I.App; PC->Site = I.Site; PC->Scroll = 0; }, true, 2.1f);
			Txt(I.Name, X, Y + 120, FLinearColor::White, 0.8f);
		}
		Rect(1420, 100, 370, 230, Hex(0xfff3a3));
		Txt(TEXT("note to self"), 1442, 116, Hex(0x6b5b00), 1.f);
		Txt(TEXT("1. buy parts on PartHaus"), 1442, 170, Hex(0x3b3300), 0.82f);
		Txt(TEXT("2. build it, power it on"), 1442, 205, Hex(0x3b3300), 0.82f);
		Txt(TEXT("3. put it by an outlet"), 1442, 240, Hex(0x3b3300), 0.82f);
		Txt(TEXT("4. Terminal decides what it does"), 1442, 275, Hex(0x3b3300), 0.82f);
		return;
	}

	if (PC->App == 2) { DrawTerminal(GM, PC); return; }

	// browser chrome
	const TCHAR* Urls[] = {TEXT("parthaus.com"), TEXT("coinbay.io"), TEXT("crewup.work"), TEXT("spacefinder.estate")};
	const TCHAR* Names[] = {TEXT("PartHaus"), TEXT("CoinBay"), TEXT("CrewUp"), TEXT("SpaceFinder")};
	Rect(100, 66, 1720, 900, Hex(0xdfe3e8));
	for (int32 i = 0; i < 4; i++)
		Btn(Names[i], 112 + i * 232, 74, 224, 38, PC->Site == i ? Hex(0xffffff) : Hex(0xc3c9d2), Hex(0x222831), [PC, i]() { PC->Site = i; PC->Scroll = 0; }, true, 0.9f);
	Rect(100, 112, 1720, 46, Hex(0xffffff));
	Rect(116, 118, 1688, 34, Hex(0xeef0f3));
	Txt(FString::Printf(TEXT("https://%s"), Urls[PC->Site]), 136, 122, Hex(0x4a5260), 0.75f);
	switch (PC->Site)
	{
	case 0: DrawPartHaus(GM, PC); break;
	case 1: DrawCoinBay(GM, PC); break;
	case 2: DrawCrewUp(GM, PC); break;
	default: DrawSpaceFinder(GM, PC); break;
	}
	(void)T;
}

void ATycoonHUD::DrawPartHaus(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	Rect(100, 158, 1720, 808, Hex(0xfaf6ef));
	Rect(100, 158, 1720, 86, Hex(0xf26a1b));
	Txt(TEXT("PartHaus"), 130, 172, FLinearColor::White, 1.8f);
	Txt(TEXT("everything that goes beep"), 410, 194, Hex(0xffe0c7), 0.85f);
	Txt(FString::Printf(TEXT("%d on the way"), GM->Pending.Num()), 1590, 186, FLinearColor::White, 0.95f);

	const TCHAR* Cats[] = {TEXT("Cases"), TEXT("Motherboards"), TEXT("Processors"), TEXT("Coolers"), TEXT("Memory"), TEXT("Storage"), TEXT("Graphics cards"), TEXT("Power supplies")};
	for (int32 c = 0; c < (int32)EPartCat::Num && c < 8; c++)
	{
		FString Label = Cats[c];
		for (int32 k = 0; k < (int32)EPartCat::Num && k < 8; k++)
		{
			const FString Raw = FString(CatLabel((EPartCat)c)).ToLower();
			if (Raw.StartsWith(TEXT("case"))) Label = Cats[0];
			else if (Raw.StartsWith(TEXT("mo"))) Label = Cats[1];
			else if (Raw.StartsWith(TEXT("cpu"))) Label = Cats[2];
			else if (Raw.StartsWith(TEXT("cool"))) Label = Cats[3];
			else if (Raw.StartsWith(TEXT("ram"))) Label = Cats[4];
			else if (Raw.StartsWith(TEXT("sto"))) Label = Cats[5];
			else if (Raw.StartsWith(TEXT("gpu"))) Label = Cats[6];
			else if (Raw.StartsWith(TEXT("psu"))) Label = Cats[7];
			break;
		}
		const bool bOn = PC->ShopCat == c;
		Btn(Label, 120, 268 + c * 62, 270, 52, bOn ? Hex(0x2b2118) : Hex(0xefe6d8), bOn ? FLinearColor::White : Hex(0x2b2118), [PC, c]() { PC->ShopCat = c; PC->Scroll = 0; }, true, 0.95f);
	}

	TArray<const FPartDef*> List;
	for (const FPartDef& D : FCatalog::All()) if ((int32)D.Cat == PC->ShopCat) List.Add(&D);
	List.Sort([](const FPartDef& A, const FPartDef& B) { return A.Stage != B.Stage ? A.Stage < B.Stage : A.Price < B.Price; });
	const int32 Cols = 3, Rows = 2;
	const int32 MaxScroll = FMath::Max(0, (List.Num() + Cols - 1) / Cols - Rows);
	PC->Scroll = FMath::Clamp(PC->Scroll, 0, MaxScroll);
	if (MaxScroll > 0)
	{
		Btn(TEXT("Up"), 120, 800, 130, 48, Hex(0xefe6d8), Hex(0x2b2118), [PC]() { PC->Scroll--; }, PC->Scroll > 0, 0.9f);
		Btn(TEXT("More"), 260, 800, 130, 48, Hex(0xefe6d8), Hex(0x2b2118), [PC]() { PC->Scroll++; }, PC->Scroll < MaxScroll, 0.9f);
	}
	for (int32 k = 0; k < Cols * Rows; k++)
	{
		const int32 I = PC->Scroll * Cols + k;
		if (!List.IsValidIndex(I)) break;
		const FPartDef& D = *List[I];
		const float X = 420 + (k % Cols) * 465, Y = 268 + (k / Cols) * 345;
		const bool bLocked = D.Stage > GM->Stage;
		Rect(X + 6, Y + 6, 445, 325, Hex(0xe4dccd));
		Rect(X, Y, 445, 325, FLinearColor::White);
		Rect(X, Y, 445, 160, bLocked ? Hex(0xdedbd5) : Hex(0xf1ebe0));
		if (UTexture2D* Tex = Lap::Thumb(D.Id))
			DrawTexture(Tex, (X + 222 - 106) * S, (Y + 4) * S, 212 * S, 152 * S, 0, 0, 1, 1, bLocked ? FLinearColor(0.45f, 0.45f, 0.45f, 0.6f) : FLinearColor::White);
		Txt(D.Label(), X + 18, Y + 170, Hex(0x2b2118), 0.95f);
		FString A, B;
		Lap::Describe(D, A, B);
		Txt(A, X + 18, Y + 206, Hex(0xc2500b), 0.75f);
		Txt(B, X + 18, Y + 232, Hex(0x6d6255), 0.7f);
		Txt(Lap::Cash(D.Price), X + 18, Y + 276, Hex(0x2b2118), 1.2f);
		const FName Id = D.Id;
		if (bLocked) Btn(D.Stage == 1 ? TEXT("Warehouse") : TEXT("Datacenter"), X + 255, Y + 266, 172, 48, Hex(0x9a938a), FLinearColor::White, nullptr, false, 0.82f);
		else Btn(GM->Cash >= D.Price ? TEXT("Buy now") : TEXT("Too pricey"), X + 255, Y + 266, 172, 48, Hex(0xf26a1b), FLinearColor::White, [GM, Id]() { GM->BuyPart(Id); }, GM->Cash >= D.Price, 0.9f);
	}
}

void ATycoonHUD::DrawCoinBay(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	Rect(100, 158, 1720, 808, Hex(0x0b1210));
	Txt(TEXT("CoinBay"), 140, 176, Hex(0x12b886), 1.8f);
	Txt(TEXT("GRG / USD   GarageCoin"), 390, 198, Hex(0x7d8f89), 0.9f);
	const TArray<float>& Hs = GM->PriceHist;
	const float Price = GM->CoinPrice();
	const float Prev = Hs.Num() > 10 ? Hs[Hs.Num() - 10] : Price;
	const bool bUp = Price >= Prev;
	Txt(FString::Printf(TEXT("$%.2f"), Price), 140, 248, FLinearColor::White, 2.6f);
	Txt(FString::Printf(TEXT("%s%.1f%%  last 10s"), bUp ? TEXT("+") : TEXT(""), (Price / FMath::Max(Prev, 0.01f) - 1.f) * 100.f), 450, 290, bUp ? Hex(0x12b886) : Hex(0xff4d4f), 1.05f);

	const float GX = 140, GY = 360, GW = 1090, GH = 470;
	Rect(GX, GY, GW, GH, Hex(0x0f1a17));
	float Lo = Price * 0.9f, Hi = Price * 1.1f;
	for (float V : Hs) { Lo = FMath::Min(Lo, V); Hi = FMath::Max(Hi, V); }
	for (int32 g = 0; g <= 4; g++)
	{
		const float Y = GY + GH * g / 4.f;
		DrawLine(GX * S, Y * S, (GX + GW) * S, Y * S, Hex(0x1d2c28), 1.f);
		Txt(FString::Printf(TEXT("%.0f"), FMath::Lerp(Hi, Lo, g / 4.f)), GX + GW + 10, Y - 12, Hex(0x5c6e68), 0.65f);
	}
	const FLinearColor LC = bUp ? Hex(0x12b886) : Hex(0xff4d4f);
	for (int32 i = 1; i < Hs.Num(); i++)
	{
		const float X0 = GX + GW * (i - 1) / 119.f, X1 = GX + GW * i / 119.f;
		const float Y0 = GY + GH * (Hi - Hs[i - 1]) / (Hi - Lo), Y1 = GY + GH * (Hi - Hs[i]) / (Hi - Lo);
		Rect(X0, Y1, X1 - X0, GY + GH - Y1, FLinearColor(LC.R, LC.G, LC.B, 0.12f));
		DrawLine(X0 * S, Y0 * S, X1 * S, Y1 * S, LC, 3.f);
	}
	if (!GM->News.IsEmpty())
	{
		Rect(GX, 850, GW, 60, Hex(0x16231f));
		Txt(TEXT("NEWS   ") + GM->News, GX + 20, 866, Hex(0xf2c200), 0.82f);
	}

	const float PX = 1330;
	Rect(PX, 200, 460, 710, Hex(0x121d1a));
	Txt(TEXT("Your wallet"), PX + 30, 226, Hex(0x7d8f89), 0.95f);
	Txt(FString::Printf(TEXT("%.3f GRG"), GM->Coins), PX + 30, 272, FLinearColor::White, 1.5f);
	Txt(FString::Printf(TEXT("worth %s"), *Lap::Cash(GM->Coins * Price)), PX + 30, 332, Hex(0x12b886), 1.f);
	Txt(TEXT("Buy"), PX + 30, 405, FLinearColor::White, 1.f);
	const int32 Amounts[] = {100, 1000, 10000};
	for (int32 i = 0; i < 3; i++)
	{
		const int32 A = Amounts[i];
		Btn(Lap::Cash(A), PX + 30 + i * 137, 448, 126, 58, Hex(0x0e7a5b), FLinearColor::White, [GM, A]() { GM->BuyCoins(A); }, GM->Cash >= A, 0.9f);
	}
	Txt(TEXT("Sell"), PX + 30, 550, FLinearColor::White, 1.f);
	Btn(TEXT("Sell a quarter"), PX + 30, 593, 400, 58, Hex(0x9c2f31), FLinearColor::White, [GM]() { GM->SellCoins(0.25); }, GM->Coins > 0.0001, 0.9f);
	Btn(TEXT("Sell half"), PX + 30, 663, 400, 58, Hex(0x9c2f31), FLinearColor::White, [GM]() { GM->SellCoins(0.5); }, GM->Coins > 0.0001, 0.9f);
	Btn(TEXT("Sell everything"), PX + 30, 733, 400, 58, Hex(0xc92a2a), FLinearColor::White, [GM]() { GM->SellCoins(1.0); }, GM->Coins > 0.0001, 0.9f);
	Txt(TEXT("Machines set to 'mine' pay into this wallet."), PX + 30, 828, Hex(0x7d8f89), 0.62f);
	Txt(TEXT("It is only cash once you sell."), PX + 30, 856, Hex(0x7d8f89), 0.62f);
}

void ATycoonHUD::DrawCrewUp(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	Rect(100, 158, 1720, 808, Hex(0x1c1c1c));
	Rect(100, 158, 1720, 100, Hex(0xf2c200));
	for (int32 i = 0; i < 29; i++) Rect(100 + i * 60, 248, 30, 10, Hex(0x111111));
	Txt(TEXT("CrewUp"), 135, 176, Hex(0x111111), 1.8f);
	Txt(TEXT("people who know which end of a screwdriver to hold"), 390, 200, Hex(0x3b3000), 0.85f);

	static const int32 ElecCost[3] = {400, 2500, 15000};
	struct FCard { FString Name, Role, L1, L2, Price, Action; bool bCan; TFunction<void()> Fn; };
	TArray<FCard> Cards;
	Cards.Add({TEXT("Sparky Dale"), TEXT("Electrician"), FString::Printf(TEXT("Brings in %.0f W more power."), ATycoonGameMode::SupplyAdd(GM->Stage)), TEXT("Stops your breakers from tripping."),
		Lap::Cash(ElecCost[GM->Stage]) + TEXT(" per job"), TEXT("Book a job"), GM->Cash >= ElecCost[GM->Stage], [GM]() { GM->BuyBreaker(); }});
	Cards.Add({TEXT("Priya N."), TEXT("Engineer"), TEXT("Every running machine earns 15% more."), FString::Printf(TEXT("On your team now: %d / 5"), GM->Techs),
		TEXT("$500 + $0.15/s wage"), TEXT("Hire"), GM->Cash >= 500 && GM->Techs < 5, [GM]() { GM->HireTech(1); }});
	Cards.Add({TEXT("\"Diamond\" Kev"), TEXT("Trader"), TEXT("Sells your coins for you when the price spikes."), GM->bTrader ? TEXT("Working for you now.") : TEXT("Not on your team."),
		TEXT("$10,000 one time"), GM->bTrader ? TEXT("Let go") : TEXT("Hire"), GM->bTrader || (GM->Stage > 0 && GM->Cash >= ATycoonGameMode::TraderCost), [GM]() { GM->ToggleTrader(); }});
	const uint32 Av[] = {0xe8590c, 0x1c7ed6, 0x2f9e44};
	for (int32 i = 0; i < Cards.Num(); i++)
	{
		const FCard& C = Cards[i];
		const float X = 150 + i * 555, Y = 310;
		Rect(X, Y, 520, 590, Hex(0x2a2a2a));
		Rect(X, Y, 520, 8, Hex(0xf2c200));
		// badge portrait
		Rect(X + 180, Y + 50, 160, 160, Hex(Av[i]));
		for (int32 r = 0; r < 44; r++)
		{
			const float HW = FMath::Sqrt(FMath::Max(0.f, 44.f * 44.f - (r - 22.f) * (r - 22.f) * 4.f));
			Rect(X + 260 - HW, Y + 80 + r, HW * 2, 1.2f, Hex(0xffffff, 0.9f));
		}
		Rect(X + 205, Y + 140, 110, 70, Hex(0xffffff, 0.9f));
		Txt(C.Name, X + 40, Y + 245, FLinearColor::White, 1.25f);
		Txt(C.Role, X + 40, Y + 297, Hex(0xf2c200), 0.95f);
		Txt(C.L1, X + 40, Y + 355, Hex(0xc9c9c9), 0.72f);
		Txt(C.L2, X + 40, Y + 387, Hex(0xc9c9c9), 0.72f);
		Txt(C.Price, X + 40, Y + 438, FLinearColor::White, 0.9f);
		Btn(C.Action, X + 40, Y + 495, 440, 64, Hex(0xf2c200), Hex(0x111111), C.Fn, C.bCan, 1.f);
	}
	if (GM->Techs > 0)
		Btn(TEXT("Let one engineer go"), 705, 912, 520, 42, Hex(0x3a3a3a), FLinearColor::White, [GM]() { GM->HireTech(-1); }, true, 0.75f);
}

void ATycoonHUD::DrawSpaceFinder(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	Rect(100, 158, 1720, 808, Hex(0xf4f7ff));
	Rect(100, 158, 1720, 86, Hex(0x3b6ef5));
	Txt(TEXT("SpaceFinder"), 130, 172, FLinearColor::White, 1.8f);
	Txt(TEXT("room to grow"), 490, 194, Hex(0xcfdcff), 0.9f);
	const TCHAR* Names[] = {TEXT("Mum and dad's garage"), TEXT("Unit 7, Harbour Industrial"), TEXT("Lumen Data Campus, Floor B3")};
	const TCHAR* L1[] = {TEXT("Household wiring. A few outlets."), TEXT("Open floor and a loading dock."), TEXT("White halls. Power on every aisle.")};
	const TCHAR* L2[] = {TEXT("Good for: tower PCs"), TEXT("Good for: open rigs, up to 8 cards each"), TEXT("Good for: servers and AI cards")};
	for (int32 i = 0; i < 3; i++)
	{
		const float X = 150 + i * 555, Y = 290;
		Rect(X + 6, Y + 6, 520, 620, Hex(0xdde5f7));
		Rect(X, Y, 520, 620, FLinearColor::White);
		Rect(X, Y, 520, 270, Hex(i == 0 ? 0xbfe3ff : i == 1 ? 0xffe3bf : 0xe4e9f2));
		// little building illustration
		Rect(X, Y + 230, 520, 40, Hex(0xc7ccd4));
		if (i == 0)
		{
			for (int32 r = 0; r < 60; r++) Rect(X + 260 - r * 2.4f, Y + 55 + r, r * 4.8f, 1.2f, Hex(0xa33b2b));
			Rect(X + 140, Y + 115, 240, 115, Hex(0xf2e6d0));
			Rect(X + 190, Y + 150, 140, 80, Hex(0x6d7785));
		}
		else if (i == 1)
		{
			Rect(X + 70, Y + 80, 380, 150, Hex(0x8d99a8));
			Rect(X + 60, Y + 66, 400, 16, Hex(0x5d6875));
			for (int32 d = 0; d < 3; d++) Rect(X + 100 + d * 115, Y + 135, 90, 95, Hex(0x3e4753));
		}
		else
		{
			Rect(X + 50, Y + 45, 420, 185, Hex(0xffffff));
			for (int32 r = 0; r < 3; r++) for (int32 c = 0; c < 8; c++) Rect(X + 75 + c * 48, Y + 75 + r * 48, 32, 26, Hex(0x9db8e8));
		}
		Txt(Names[i], X + 30, Y + 300, Hex(0x1b2640), 0.98f);
		Txt(L1[i], X + 30, Y + 360, Hex(0x5a6681), 0.75f);
		Txt(L2[i], X + 30, Y + 396, Hex(0x5a6681), 0.75f);
		if (i < GM->Stage) Btn(TEXT("You outgrew this"), X + 30, Y + 520, 460, 66, Hex(0x9aa3b5), FLinearColor::White, nullptr, false, 0.95f);
		else if (i == GM->Stage) Btn(TEXT("You are here"), X + 30, Y + 520, 460, 66, Hex(0x2f9e44), FLinearColor::White, nullptr, true, 0.95f);
		else if (i == GM->Stage + 1)
		{
			Txt(Lap::Cash(GM->UpgradeCost()), X + 30, Y + 450, Hex(0x1b2640), 1.2f);
			Btn(TEXT("Move in"), X + 30, Y + 520, 460, 66, Hex(0x3b6ef5), FLinearColor::White, [GM, PC]() { if (GM->Upgrade()) PC->SetUI(false); }, GM->Cash >= GM->UpgradeCost(), 1.f);
		}
		else Btn(TEXT("Not yet"), X + 30, Y + 520, 460, 66, Hex(0x9aa3b5), FLinearColor::White, nullptr, false, 0.95f);
	}
}

void ATycoonHUD::DrawTerminal(ATycoonGameMode* GM, ATycoonPlayerController* PC)
{
	const FLinearColor G = Hex(0x4dff88), Dim = Hex(0x2a9c55);
	Rect(100, 66, 1720, 900, Hex(0x05080a, 0.97f));
	Rect(100, 66, 1720, 38, Hex(0x1a2026));
	Txt(TEXT("garage-os  ~  terminal"), 124, 72, Hex(0x8b98a3), 0.75f);
	if (PC->TermLog.Num() == 0)
	{
		PC->TermLog.Add(TEXT("garage-os 1.0   type a command and press Enter"));
		PC->TermLog.Add(TEXT("try:  help   ls   run all host   run 1 mine"));
		PC->TermLog.Add(TEXT(""));
	}
	const int32 Max = 25;
	const int32 First = FMath::Max(0, PC->TermLog.Num() - Max);
	float Y = 126;
	for (int32 i = First; i < PC->TermLog.Num(); i++, Y += 31)
		Txt(PC->TermLog[i], 130, Y, PC->TermLog[i].StartsWith(TEXT(">")) ? G : Dim, 0.72f);
	const bool bBlink = FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.0) < 0.6;
	Rect(120, 910, 1100, 42, Hex(0x0c1410));
	Txt(FString::Printf(TEXT("> %s%s"), *PC->TermLine, bBlink ? TEXT("_") : TEXT("")), 134, 917, G, 0.8f);

	// clickable side panel: every click types the real command, so it teaches the terminal
	const float PX = 1250;
	Rect(PX, 120, 550, 830, Hex(0x0a100d));
	Txt(TEXT("YOUR MACHINES"), PX + 22, 138, G, 0.9f);
	TArray<APCBuildActor*> Ms = GM->GetMachines();
	if (Ms.Num() == 0) Txt(TEXT("none yet"), PX + 22, 190, Dim, 0.75f);
	for (int32 i = 0; i < Ms.Num() && i < 4; i++)
	{
		APCBuildActor* M = Ms[i];
		const float BY = 186 + i * 175;
		Txt(FString::Printf(TEXT("[%d] %s   +$%.2f/s   %.0fW"), i + 1, *M->MachineName, M->Income, M->Watts), PX + 22, BY, G, 0.7f);
		Txt(!M->Outlet ? TEXT("no power: run a power cable to an outlet") : M->Outlet->bTripped ? TEXT("breaker tripped") : !M->Net ? TEXT("no internet: run an ethernet cable to the network box") : M->WorkloadIdx >= 0 ? Workloads()[M->WorkloadIdx].Name : TEXT("stopped"), PX + 22, BY + 28, Dim, 0.65f);
		for (int32 j = 0; j < 6; j++)
		{
			float Watts = 0.f;
			const bool bCan = GM->EvalWorkload(M->State.Stats(), j, Watts) >= 0.f;
			const bool bOn = M->WorkloadIdx == j;
			const FString C = FString::Printf(TEXT("run %d %s"), i + 1, Lap::Cmd[j]);
			Btn(Lap::Cmd[j], PX + 22 + (j % 3) * 172, BY + 62 + (j / 3) * 48, 162, 40, bOn ? Hex(0x1f7a43) : Hex(0x15211b), bCan ? G : Hex(0x40594a),
				[PC, C]() { PC->TermExec(C); }, true, 0.75f);
		}
	}
	Btn(TEXT("sell all coins"), PX + 22, 890, 506, 44, Hex(0x15211b), G, [PC]() { PC->TermExec(TEXT("sell")); }, GM->Coins > 0.0001, 0.75f);
}
