// KAMRA — loading screens (see the header).

#include "UI/KamraLoadingScreen.h"

#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

void UKamraLoadingScreen::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IsRunningCommandlet() || IsRunningDedicatedServer())
	{
		return;
	}
	for (int32 Index = 1; Index <= 12; ++Index)
	{
		const FString Name = FString::Printf(TEXT("T_Loading_%02d"), Index);
		const FString Package = FString::Printf(TEXT("/Game/Kamra/Textures/%s"), *Name);
		if (FPackageName::DoesPackageExist(Package))
		{
			if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name)))
			{
				Photos.Add(T);
			}
		}
	}
	Next = FMath::RandRange(0, FMath::Max(0, Photos.Num() - 1));
	FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UKamraLoadingScreen::BeginLoad);
}

void UKamraLoadingScreen::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
	Super::Deinitialize();
}

void UKamraLoadingScreen::BeginLoad(const FString& MapName)
{
	if (Photos.Num() == 0 || !GetMoviePlayer() || !GetMoviePlayer()->IsInitialized() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
	{
		return;
	}
	UTexture2D* Photo = Photos[Next++ % Photos.Num()];
	Brush = FSlateBrush();
	Brush.SetResourceObject(Photo);
	Brush.ImageSize = FVector2D(1920.0f, 1080.0f);

	FLoadingScreenAttributes Screen;
	Screen.bAutoCompleteWhenLoadingCompletes = true;
	Screen.MinimumLoadingScreenDisplayTime = 2.5f;
	Screen.bMoviesAreSkippable = false;
	Screen.WidgetLoadingScreen =
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage).Image(&Brush)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 48, 40))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0, 0, 14, 0))
			[
				SNew(STextBlock).Text(NSLOCTEXT("Kamra", "Loading", "LOADING")).ColorAndOpacity(FLinearColor(0.85f, 0.82f, 0.74f, 0.85f))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SThrobber).NumPieces(3)
			]
		];
	GetMoviePlayer()->SetupLoadingScreen(Screen);
}
