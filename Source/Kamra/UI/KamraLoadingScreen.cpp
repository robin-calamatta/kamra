// KAMRA — loading screens (see the header).

#include "UI/KamraLoadingScreen.h"

#include "Engine/GameInstance.h"
#include "Game/KamraRun.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SLeafWidget.h"

// ------------------------------------------------------------------ the plate and its blood

/** Paints the photograph (with a slow push-in), throws splatters across it one by one, and fades in and out. */
class SKamraLoadingWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SKamraLoadingWidget) {}
		SLATE_ARGUMENT(TSharedPtr<FSlateBrush>, Photo)
		SLATE_ARGUMENT(TArray<TSharedPtr<FSlateBrush>>, Splats)
		SLATE_ARGUMENT(double, StartTime)
		SLATE_ARGUMENT(int32, Seed)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Photo = InArgs._Photo;
		Splats = InArgs._Splats;
		StartTime = InArgs._StartTime;
		FRandomStream R(InArgs._Seed);
		// Where and when each splatter lands: a few big ones, more small ones, never all in one place.
		double T = 0.35;
		for (int32 Index = 0; Index < 18; ++Index)
		{
			FSplat S;
			S.Time = T;
			T += R.FRandRange(0.22f, 0.55f);
			S.Centre = FVector2f(R.FRandRange(0.06f, 0.94f), R.FRandRange(0.08f, 0.9f));
			S.Size = Index % 4 == 0 ? R.FRandRange(0.38f, 0.55f) : R.FRandRange(0.12f, 0.3f);
			S.Angle = R.FRandRange(-0.22f, 0.22f); // nearly upright: the drips in the splatters run down the photograph
			S.Brush = R.RandHelper(FMath::Max(1, Splats.Num()));
			S.Shade = R.FRandRange(0.82f, 1.08f);
			Placed.Add(S);
		}
	}

	void FadeOut(double At) { FadeOutAt = At; }

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const double Now = FPlatformTime::Seconds();
		const float T = static_cast<float>(Now - StartTime);
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		float Alpha = FMath::Clamp(T / 0.45f, 0.0f, 1.0f);
		if (FadeOutAt > 0.0)
		{
			Alpha *= FMath::Clamp(1.0f - static_cast<float>(Now - FadeOutAt) / 0.6f, 0.0f, 1.0f);
		}
		const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));

		// Black under everything, then the photograph filling the screen with a slow push-in.
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, Alpha));
		if (Photo.IsValid())
		{
			const float Push = 1.0f + 0.035f * FMath::Clamp(T / 10.0f, 0.0f, 1.0f);
			const float Scale = FMath::Max(Size.X / 1920.0f, Size.Y / 1080.0f) * Push;
			const FVector2f Draw(1920.0f * Scale, 1080.0f * Scale);
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(Draw, FSlateLayoutTransform((Size - Draw) * 0.5f)),
				Photo.Get(), ESlateDrawEffect::None, FLinearColor(1, 1, 1, Alpha));
		}

		// The blood: each splatter lands hard (a quick swell), then slowly darkens as it dries.
		for (const FSplat& S : Placed)
		{
			const float Since = T - static_cast<float>(S.Time);
			if (Since <= 0.0f || !Splats.IsValidIndex(S.Brush) || !Splats[S.Brush].IsValid())
			{
				continue;
			}
			const float Hit = FMath::Clamp(Since / 0.09f, 0.0f, 1.0f);
			const float Swell = 0.4f + 0.6f * (1.0f - FMath::Pow(1.0f - Hit, 3.0f));
			const float Dry = FMath::Lerp(1.0f, 0.62f, FMath::Clamp(Since / 7.0f, 0.0f, 1.0f));
			const float Px = S.Size * Size.Y * Swell;
			const FVector2f At(S.Centre.X * Size.X - Px * 0.5f, S.Centre.Y * Size.Y - Px * 0.5f);
			const FLinearColor Tint(S.Shade * Dry, Dry * FMath::Lerp(1.0f, 0.8f, 1.0f - Dry), Dry * FMath::Lerp(1.0f, 0.7f, 1.0f - Dry), 0.96f * FMath::Sqrt(Hit) * Alpha); // dries towards brown
			FSlateDrawElement::MakeRotatedBox(Out, Layer + 2, Geometry.ToPaintGeometry(FVector2f(Px, Px), FSlateLayoutTransform(At)),
				Splats[S.Brush].Get(), ESlateDrawEffect::None, S.Angle, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Tint);
		}

		// "LOADING" with a slow typewriter ellipsis, bottom right.
		const int32 Dots = static_cast<int32>(T * 2.0f) % 4;
		const FString Label = FString(TEXT("LOADING")) + FString::ChrN(Dots, TEXT('.')) + FString::ChrN(3 - Dots, TEXT(' '));
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18);
		const FVector2f TextAt(Size.X - 260.0f, Size.Y - 78.0f);
		FSlateDrawElement::MakeText(Out, Layer + 3, Geometry.ToPaintGeometry(FVector2f(240.0f, 40.0f), FSlateLayoutTransform(TextAt)),
			Label, Font, ESlateDrawEffect::None, FLinearColor(0.86f, 0.83f, 0.76f, 0.85f * Alpha));
		return Layer + 3;
	}

protected:
	virtual bool ComputeVolatility() const override { return true; } // repaint every frame (it animates)

private:
	struct FSplat
	{
		double Time = 0.0;
		FVector2f Centre = FVector2f::ZeroVector;
		float Size = 0.2f;
		float Angle = 0.0f;
		int32 Brush = 0;
		float Shade = 1.0f;
	};
	TSharedPtr<FSlateBrush> Photo;
	TArray<TSharedPtr<FSlateBrush>> Splats;
	TArray<FSplat> Placed;
	double StartTime = 0.0;
	double FadeOutAt = 0.0;
};

// ------------------------------------------------------------------ the subsystem

namespace KamraLoadingLocal
{
	UTexture2D* LoadTexture(const FString& Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/Kamra/Textures/%s"), *Name);
		return FPackageName::DoesPackageExist(Package) ? LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name)) : nullptr;
	}

	TSharedPtr<FSlateBrush> MakeBrush(UTexture2D* Texture, const FVector2D& Size)
	{
		TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		Brush->ImageSize = Size;
		Brush->DrawAs = ESlateBrushDrawType::Image;
		return Brush;
	}
}

void UKamraLoadingScreen::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IsRunningCommandlet() || IsRunningDedicatedServer())
	{
		return;
	}
	for (int32 Index = 1; Index <= 12; ++Index)
	{
		if (UTexture2D* T = KamraLoadingLocal::LoadTexture(FString::Printf(TEXT("T_Loading_%02d"), Index)))
		{
			Photos.Add(T);
		}
	}
	for (int32 Index = 1; Index <= 6; ++Index)
	{
		if (UTexture2D* T = KamraLoadingLocal::LoadTexture(FString::Printf(TEXT("T_BloodSplat_%02d"), Index)))
		{
			Splats.Add(T);
			SplatBrushes.Add(KamraLoadingLocal::MakeBrush(T, FVector2D(1024.0, 1024.0)));
		}
	}
	Next = FMath::RandRange(0, FMath::Max(0, Photos.Num() - 1));
	FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UKamraLoadingScreen::BeginLoad);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UKamraLoadingScreen::EndLoad);
}

void UKamraLoadingScreen::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	DetachOverlay();
	Super::Deinitialize();
}

void UKamraLoadingScreen::OpenLevel(const UObject* WorldContext, FName Level, const FString& Options)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UKamraLoadingScreen* Self = GI ? GI->GetSubsystem<UKamraLoadingScreen>() : nullptr;
	if (UKamraRunSubsystem* Run = GI ? GI->GetSubsystem<UKamraRunSubsystem>() : nullptr)
	{
		Run->bStayChecked = true; // reached through the game, not a direct editor start
	}
	const bool bPlain = !Self || Self->Photos.Num() == 0 || !World->GetGameViewport() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi"));
	if (bPlain)
	{
		UGameplayStatics::OpenLevel(WorldContext, Level, true, Options);
		return;
	}
	Self->Begin(Level, Options);
}

void UKamraLoadingScreen::ShowPlate(const UObject* WorldContext, float Seconds)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UKamraLoadingScreen* Self = GI ? GI->GetSubsystem<UKamraLoadingScreen>() : nullptr;
	if (!Self || Self->Photos.Num() == 0 || !World->GetGameViewport() || !Self->PendingLevel.IsNone() || Self->Overlay.IsValid()
		|| FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	Self->ShowTime = Now;
	Self->HideAt = Now + FMath::Max(0.5f, Seconds);
	UTexture2D* Photo = Self->Photos[Self->Next++ % Self->Photos.Num()];
	Self->PhotoBrush = KamraLoadingLocal::MakeBrush(Photo, FVector2D(1920.0, 1080.0));
	Self->Overlay = SNew(SKamraLoadingWidget).Photo(Self->PhotoBrush).Splats(Self->SplatBrushes).StartTime(Now).Seed(FMath::Rand());
	Self->AttachOverlay(World);
	if (!Self->TickHandle.IsValid())
	{
		Self->TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(Self, &UKamraLoadingScreen::TickOverlay));
	}
}

bool UKamraLoadingScreen::IsShowing(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	const UKamraLoadingScreen* Self = GI ? GI->GetSubsystem<UKamraLoadingScreen>() : nullptr;
	return Self && (Self->Overlay.IsValid() || !Self->PendingLevel.IsNone());
}

void UKamraLoadingScreen::Begin(FName Level, const FString& Options)
{
	if (!PendingLevel.IsNone())
	{
		return; // already on the way somewhere
	}
	const double Now = FPlatformTime::Seconds();
	PendingLevel = Level;
	PendingOptions = Options;
	bWaitingForMap = true;
	ShowTime = Now;
	OpenAt = Now + LeadIn;
	HideAt = 0.0;

	UTexture2D* Photo = Photos[Next++ % Photos.Num()];
	PhotoBrush = KamraLoadingLocal::MakeBrush(Photo, FVector2D(1920.0, 1080.0));
	Overlay = SNew(SKamraLoadingWidget).Photo(PhotoBrush).Splats(SplatBrushes).StartTime(Now).Seed(FMath::Rand());
	AttachOverlay(GetGameInstance()->GetWorld());
	if (!TickHandle.IsValid())
	{
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UKamraLoadingScreen::TickOverlay));
	}
}

bool UKamraLoadingScreen::TickOverlay(float DeltaSeconds)
{
	const double Now = FPlatformTime::Seconds();
	if (!PendingLevel.IsNone() && Now >= OpenAt)
	{
		const FName Level = PendingLevel;
		PendingLevel = NAME_None;
		if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
		{
			UGameplayStatics::OpenLevel(World, Level, true, PendingOptions);
		}
		return true;
	}
	if (HideAt > 0.0 && Now >= HideAt)
	{
		if (Overlay.IsValid())
		{
			Overlay->FadeOut(HideAt);
		}
		if (Now >= HideAt + 0.7)
		{
			DetachOverlay();
			HideAt = 0.0;
			TickHandle.Reset();
			return false;
		}
	}
	return true;
}

void UKamraLoadingScreen::AttachOverlay(UWorld* World)
{
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Overlay.IsValid() || !Viewport)
	{
		return;
	}
	// The same viewport survives a level change, but a map load may clear its widgets: take ours off, put it back on top.
	if (UGameViewportClient* Old = OverlayViewport.Get())
	{
		Old->RemoveViewportWidgetContent(Overlay.ToSharedRef());
	}
	Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 10000);
	OverlayViewport = Viewport;
}

void UKamraLoadingScreen::DetachOverlay()
{
	if (Overlay.IsValid())
	{
		if (UGameViewportClient* Viewport = OverlayViewport.Get())
		{
			Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
		}
	}
	Overlay.Reset();
	OverlayViewport.Reset();
}

void UKamraLoadingScreen::BeginLoad(const FString& MapName)
{
	// A packaged game: the movie player keeps the plate moving during the load itself (the editor has no movie player).
	if (GIsEditor || Photos.Num() == 0 || !GetMoviePlayer() || !GetMoviePlayer()->IsInitialized() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
	{
		return;
	}
	if (!PhotoBrush.IsValid())
	{
		PhotoBrush = KamraLoadingLocal::MakeBrush(Photos[Next++ % Photos.Num()], FVector2D(1920.0, 1080.0));
		ShowTime = FPlatformTime::Seconds();
	}
	FLoadingScreenAttributes Screen;
	Screen.bAutoCompleteWhenLoadingCompletes = true;
	Screen.MinimumLoadingScreenDisplayTime = 1.0f;
	Screen.bMoviesAreSkippable = false;
	Screen.WidgetLoadingScreen = SNew(SKamraLoadingWidget).Photo(PhotoBrush).Splats(SplatBrushes).StartTime(ShowTime).Seed(static_cast<int32>(ShowTime));
	GetMoviePlayer()->SetupLoadingScreen(Screen);
}

void UKamraLoadingScreen::EndLoad(UWorld* World)
{
	if (!bWaitingForMap || !World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	// The level is in: keep the plate up a moment longer (shaders, streaming, the first frames), then fade it away.
	bWaitingForMap = false;
	AttachOverlay(World);
	HideAt = FPlatformTime::Seconds() + Linger;
}
