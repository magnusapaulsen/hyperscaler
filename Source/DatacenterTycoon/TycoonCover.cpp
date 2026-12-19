// The illustrated loading screen: a tilted picture on black with a cut-out character standing in front of it, both drifting.
// Art is picked up from Data/UI/loading as pairs: <name>_bg.png (the scene) and <name>_fg.png (the character, transparent; also _fg1, _fg2...).
// With no pairs there, MakeTycoonCover returns null and the plain title screen is used.
#include "CoreMinimal.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const double SceneTime = 3.0, FadeTime = 0.35;

	struct FCoverScene { TSharedPtr<FSlateDynamicImageBrush> Back, Front; };

	TSharedPtr<FSlateDynamicImageBrush> LoadBrush(const FString& Path)
	{
		// width and height sit at a fixed place in every PNG header
		TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path));
		uint8 H[24];
		if (!File || File->TotalSize() < 24) return nullptr;
		File->Serialize(H, 24);
		if (H[1] != 'P' || H[2] != 'N' || H[3] != 'G') return nullptr;
		const int32 W = H[16] << 24 | H[17] << 16 | H[18] << 8 | H[19], Ht = H[20] << 24 | H[21] << 16 | H[22] << 8 | H[23];
		if (W <= 0 || Ht <= 0) return nullptr;
		return MakeShared<FSlateDynamicImageBrush>(FName(*Path), FVector2D(W, Ht));
	}

	FSlateFontInfo CoverFont(const TCHAR* File, float Pixels)
	{
		const FString Path = FString(TEXT("C:/Windows/Fonts/")) + File;
		const int32 Points = FMath::Max(6, FMath::RoundToInt(Pixels * 0.75f));
		if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle("Bold", Points);
		static TMap<FString, TSharedPtr<const FCompositeFont>> Loaded; // a new font object every frame would defeat the glyph cache
		TSharedPtr<const FCompositeFont>& Face = Loaded.FindOrAdd(Path);
		if (!Face) Face = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return FSlateFontInfo(Face, Points);
	}
}

class STycoonCover : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STycoonCover) {}
		SLATE_ARGUMENT(TArray<FCoverScene>, Scenes)
		SLATE_ARGUMENT(FString, Status)
	SLATE_END_ARGS()

	void Construct(const FArguments& A)
	{
		Scenes = A._Scenes;
		Status = A._Status;
		Born = FPlatformTime::Seconds();
		FirstTip = FMath::Rand();
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
	{
		const FVector2D Size = Geo.GetLocalSize();
		const float S = Size.Y / 1080.f;
		const double T = FPlatformTime::Seconds() - Born;
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		auto Box = [&](float X, float Y, float W, float H, const FSlateBrush* Brush, const FLinearColor& Col)
		{
			FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), Brush, ESlateDrawEffect::None, Col);
		};
		auto Text = [&](float X, float Y, const FString& Str, const FSlateFontInfo& Font, const FLinearColor& Col)
		{
			FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2D(X, Y))), Str, Font, ESlateDrawEffect::None, Col);
		};

		Box(0, 0, Size.X, Size.Y, White, FLinearColor::Black);
		Layer++;

		const int32 Index = int32(T / SceneTime);
		const FCoverScene& Scene = Scenes[Index % Scenes.Num()];
		const float In = FMath::Fmod(T, SceneTime), A = In / SceneTime;
		const float Alpha = FMath::Clamp(FMath::Min(In, float(SceneTime) - In) / float(FadeTime), 0.f, 1.f);
		const float Side = Index % 2 ? 1.f : -1.f; // every other picture leans and drifts the other way

		DrawPanel(Geo, Out, Layer, Size, Scene.Back.Get(), Side, A, Alpha);
		Layer++;

		// the character moves the opposite way to the picture, which is what gives the depth
		const FVector2D Img = Scene.Front->ImageSize;
		const float H = Size.Y * 0.90f * (1.f + 0.035f * A), W = H * Img.X / Img.Y;
		Box(Size.X * 0.56f - W * 0.5f - Side * (A - 0.5f) * 70.f * S, Size.Y * 1.02f - H, W, H, Scene.Front.Get(), FLinearColor(1, 1, 1, Alpha));
		Layer++;

		const float Left = 110 * S;
		static const TCHAR* Tips[] = {
			TEXT("A PC won't boot without a cooler on the processor."),
			TEXT("Mining doesn't care about the processor. Rendering does."),
			TEXT("AI jobs earn 20% less without an SSD."),
			TEXT("Hot machines slow down. Cooling wins the speed back."),
			TEXT("The game saves by itself."),
			TEXT("Press M to turn the sound off."),
		};
		const FString Tip = Tips[(FirstTip + Index) % UE_ARRAY_COUNT(Tips)];
		const FSlateFontInfo TipFont = CoverFont(TEXT("segoeui.ttf"), 21 * S);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		Box(Left, Size.Y - 296 * S, Measure->Measure(Tip, TipFont).X + 32 * S, 50 * S, White, FLinearColor(0, 0, 0, 0.82f));
		const FSlateFontInfo Logo = CoverFont(TEXT("seguibl.ttf"), 92 * S);
		const float LogoY = Size.Y - 232 * S, ScalerX = Left + Measure->Measure(TEXT("HYPER"), Logo).X;
		const FSlateFontInfo StatusFont = CoverFont(TEXT("segoeui.ttf"), 22 * S);
		Layer++;
		Text(Left + 16 * S, Size.Y - 287 * S, Tip, TipFont, FLinearColor(0.88f, 0.88f, 0.88f));
		// black copies behind the logo make its outline
		for (int32 i = 0; i < 12; i++)
		{
			const float Ang = i * UE_TWO_PI / 12.f, OX = FMath::Cos(Ang) * 5 * S, OY = FMath::Sin(Ang) * 5 * S;
			Text(Left + OX, LogoY + OY, TEXT("HYPER"), Logo, FLinearColor::Black);
			Text(ScalerX + OX, LogoY + OY, TEXT("SCALER"), Logo, FLinearColor::Black);
		}
		const float StatusW = Measure->Measure(Status, StatusFont).X;
		Text(Size.X - 160 * S - StatusW, Size.Y - 90 * S, Status, StatusFont, FLinearColor(0.85f, 0.85f, 0.85f));
		Layer++;
		Text(Left, LogoY, TEXT("HYPER"), Logo, FLinearColor::White);
		Text(ScalerX, LogoY, TEXT("SCALER"), Logo, FLinearColor(0.69f, 0.37f, 0.05f));

		TArray<FVector2D> Arc;
		for (int32 i = 0; i <= 20; i++)
		{
			const float Ang = T * 5.f + i * (UE_PI * 1.5f / 20.f);
			Arc.Add(FVector2D(Size.X - 125 * S + FMath::Cos(Ang) * 13 * S, Size.Y - 74 * S + FMath::Sin(Ang) * 13 * S));
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Arc, ESlateDrawEffect::None, FLinearColor(0.85f, 0.85f, 0.85f), true, 4 * S);
		return Layer;
	}

private:
	// A picture seen at an angle: one side is taller than the other. Split into a grid so it doesn't crease along the diagonal.
	void DrawPanel(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FVector2D& Size, const FSlateBrush* Brush, float Side, float A, float Alpha) const
	{
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
		if (!Handle.IsValid()) return;
		const float Near = 0.425f, Far = 0.335f, Shift = Side * (A - 0.5f) * 0.03f, Crop = 0.04f;
		const float HalfL = Side < 0 ? Far : Near, HalfR = Side < 0 ? Near : Far;
		const FVector2D TL(0.105 + Shift, 0.48 - HalfL), TR(0.895 + Shift, 0.48 - HalfR), BL(0.085 + Shift, 0.48 + HalfL), BR(0.925 + Shift, 0.48 + HalfR);
		const double WL = 1.0 / HalfL, WR = 1.0 / HalfR;
		const int32 N = 16;
		TArray<FSlateVertex> Verts;
		TArray<SlateIndex> Tris;
		const FColor Col(255, 255, 255, uint8(Alpha * 255.f));
		for (int32 y = 0; y <= N; y++) for (int32 x = 0; x <= N; x++)
		{
			const double U = double(x) / N, V = double(y) / N;
			const double Across = U * WR / (WL + U * (WR - WL)); // evenly spaced on the picture, bunched up on the far side
			const FVector2D P = FMath::Lerp(FMath::Lerp(TL, TR, Across), FMath::Lerp(BL, BR, Across), V) * Size;
			const float Zoom = 1.f - 2.f * Crop * A;
			const FVector2f UV((U - 0.5) * Zoom + 0.5, (V - 0.5) * Zoom + 0.5);
			Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(), FVector2f(P), UV, Col));
		}
		for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++)
		{
			const SlateIndex I = y * (N + 1) + x;
			Tris.Append({I, SlateIndex(I + 1), SlateIndex(I + N + 1), SlateIndex(I + 1), SlateIndex(I + N + 2), SlateIndex(I + N + 1)});
		}
		FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Verts, Tris, nullptr, 0, 0);
	}

	TArray<FCoverScene> Scenes;
	FString Status;
	double Born = 0;
	int32 FirstTip = 0;
};

// The people come in a new random order every time. MinShow is how long it takes to show the first three.
TSharedPtr<SWidget> MakeTycoonCover(const FString& Status, double& MinShow)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/UI/loading"));
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*_bg.png")), true, false);
	FRandomStream R(int32(FPlatformTime::Cycles64() & 0x7fffffff));
	TArray<FCoverScene> People;
	TArray<FString> Names;
	for (const FString& Back : Files)
	{
		TArray<FString> Fronts;
		IFileManager::Get().FindFiles(Fronts, *(Dir / Back.Replace(TEXT("_bg.png"), TEXT("_fg*.png"))), true, false);
		if (!Fronts.Num()) continue;
		FCoverScene S{LoadBrush(Dir / Back), LoadBrush(Dir / Fronts[R.RandRange(0, Fronts.Num() - 1)])};
		if (S.Back && S.Front) { People.Add(S); Names.Add(Back.Replace(TEXT("_bg.png"), TEXT(""))); }
	}
	MinShow = FMath::Min(3, People.Num()) * SceneTime;
	if (!People.Num()) return nullptr;
	// everyone once before anyone comes back, then shuffled again; enough rounds for the slowest load
	TArray<FCoverScene> Scenes;
	FString Order;
	int32 Last = -1;
	for (int32 Round = 0; Round < 8; Round++)
	{
		TArray<int32> Deck;
		for (int32 i = 0; i < People.Num(); i++) Deck.Add(i);
		for (int32 i = Deck.Num() - 1; i > 0; i--) Deck.Swap(i, R.RandRange(0, i));
		if (Deck.Num() > 1 && Deck[0] == Last) Deck.Swap(0, R.RandRange(1, Deck.Num() - 1)); // never the same one twice in a row
		for (int32 i : Deck) { Scenes.Add(People[i]); Order += Names[i] + TEXT(" "); }
		Last = Deck.Last();
	}
	UE_LOG(LogTemp, Display, TEXT("[Load] order: %s"), *Order);
	return SNew(STycoonCover).Scenes(Scenes).Status(Status);
}
