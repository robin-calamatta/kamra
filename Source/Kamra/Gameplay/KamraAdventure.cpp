// KAMRA — the seals of a guest-room nightmare (see the header).

#include "Gameplay/KamraAdventure.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Gameplay/KamraStoryActors.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"
#include "Gameplay/KamraRoomMechanics.h"

#define LOCTEXT_NAMESPACE "KamraAdventure"

namespace KamraAdventureLocal
{
	AKamraHUD* HUDOf(const UObject* Context)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
		return PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	}
	UKamraInventoryComponent* InventoryOf(const UObject* Context)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(Context, 0);
		return Pawn ? Pawn->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	}
	void Play2D(const UObject* Context, const TCHAR* Name, float Volume = 0.8f)
	{
		if (USoundBase* Sound = FKamraNightmare::Sound(Name))
		{
			UGameplayStatics::PlaySound2D(Context, Sound, Volume);
		}
	}
}
using namespace KamraAdventureLocal;

// ------------------------------------------------------------------ State

AKamraAdventureState::AKamraAdventureState()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AKamraAdventureState* AKamraAdventureState::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AKamraAdventureState> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AKamraAdventureState::IsBroken(EKamraSealKind Kind) const
{
	const int32 Index = Seals.IndexOfByKey(Kind);
	return Index != INDEX_NONE && Broken.IsValidIndex(Index) && Broken[Index];
}

int32 AKamraAdventureState::BrokenCount() const
{
	int32 Count = 0;
	for (const bool b : Broken) { Count += b ? 1 : 0; }
	return Count;
}

void AKamraAdventureState::BreakSeal(EKamraSealKind Kind)
{
	const int32 Index = Seals.IndexOfByKey(Kind);
	if (Index == INDEX_NONE || Broken[Index])
	{
		return;
	}
	Broken[Index] = true;
	const int32 Count = BrokenCount();
	UE_LOG(LogKamra, Display, TEXT("Adventure %d: seal %d broken (%d/%d)."), Room, (int32)Kind, Count, Seals.Num());
	Play2D(this, TEXT("SFX_Seal_Break"), 0.9f);
	FKamraFractureFX::Pulse(this, 0.6f);
	// The room tells you a little more of whose night this was.
	if (const FKamraAdventureDef* D = Def())
	{
		KamraReadDocument(this, D->Fragment(Count - 1));
	}
	if (Count >= Seals.Num())
	{
		GiveKey();
	}
}

void AKamraAdventureState::GiveKey()
{
	if (bEscaped)
	{
		return;
	}
	bEscaped = true;
	if (UKamraInventoryComponent* Inventory = InventoryOf(this))
	{
		FKamraInventoryItem Key;
		Key.ItemTag = KamraTags::Item_Key_Expedition;
		Key.DisplayName = LOCTEXT("SealKey", "A key with no number");
		Key.Description = LOCTEXT("SealKeyText", "It was in your pocket when the last seal broke. Warm, as if somebody had been holding it for you. It opens the way out.");
		Inventory->AddItem(Key);
	}
	// Wait until you have put the last page down, then let the room say goodbye.
	TWeakObjectPtr<AKamraAdventureState> Weak(this);
	GetWorldTimerManager().SetTimer(EscapeTimer, FTimerDelegate::CreateWeakLambda(this, [Weak]()
	{
		AKamraAdventureState* Self = Weak.Get();
		AKamraHUD* HUD = Self ? HUDOf(Self) : nullptr;
		if (!Self || (HUD && HUD->Menu.IsOpen()))
		{
			return;
		}
		Self->GetWorldTimerManager().ClearTimer(Self->EscapeTimer);
		if (const FKamraAdventureDef* D = Self->Def())
		{
			AKamraHUD::SpeakFor(Self, D->Escape);
			if (HUD) { HUD->ShowMessage(D->Escape, 9.0f); }
		}
		Play2D(Self, TEXT("SFX_Key_Handover"), 0.7f);
	}), 0.5f, true, 1.0f);
}

void AKamraAdventureState::DebugBreakAll()
{
	for (int32 Index = 0; Index < Seals.Num(); ++Index)
	{
		Broken[Index] = true;
	}
	GiveKey();
}

FText AKamraAdventureState::Objective() const
{
	if (const AKamraRoomChain* Chain = AKamraRoomChain::Get(this))
	{
		if (!bEscaped || !Chain->IsComplete()) { return Chain->Objective(); }
		return LOCTEXT("ObjChainOut", "You have the memory, and the key. Get to the door with light under it. Hide if it finds you.");
	}
	const int32 Count = BrokenCount();
	if (Count >= Seals.Num())
	{
		return LOCTEXT("ObjEscape", "The seals are broken. You have the key. Find the door with light under it.");
	}
	TArray<FText> Left;
	for (int32 Index = 0; Index < Seals.Num(); ++Index)
	{
		if (Broken[Index]) { continue; }
		switch (Seals[Index])
		{
		case EKamraSealKind::Code: Left.Add(LOCTEXT("LeftCode", "open the lock (its numbers are written in blood on a wall, under a red light)")); break;
		case EKamraSealKind::Portrait: Left.Add(LOCTEXT("LeftPortrait", "find the portrait that is not watching you")); break;
		case EKamraSealKind::Offering:
			Left.Add(FText::Format(LOCTEXT("LeftOffering", "give back what was taken ({0}/{1})"), FText::AsNumber(TokensHeld + TokensPlaced), FText::AsNumber(TokensNeeded)));
			break;
		case EKamraSealKind::Candles: Left.Add(FText::Format(LOCTEXT("LeftCandles", "light the candles in the order written in blood ({0}/4)"), FText::AsNumber(CandleProgress))); break;
		case EKamraSealKind::Signature:
			if (const FKamraAdventureDef* D = Def()) { Left.Add(D->RiddleNeeded > 1 ? FText::Format(LOCTEXT("LeftRiddleN", "{0} ({1}/{2})"), D->RiddleObjective, FText::AsNumber(RiddleFound), FText::AsNumber(D->RiddleNeeded)) : D->RiddleObjective); }
			break;
		}
	}
	return FText::Format(LOCTEXT("ObjSeals", "Seals broken: {0} of {1}. Still to do: {2}."), FText::AsNumber(Count), FText::AsNumber(Seals.Num()), FText::Join(FText::FromString(TEXT("; ")), Left));
}

// ------------------------------------------------------------------ Portrait (the seal)

void AKamraWatchingPortrait::Interact_Implementation(AActor* Interactor)
{
	AKamraAdventureState* State = AKamraAdventureState::Get(this);
	if (State && State->Has(EKamraSealKind::Portrait) && !State->IsBroken(EKamraSealKind::Portrait))
	{
		if (bClosedEyes)
		{
			AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("PortraitRight", "You touch the painted eyelids. They are wet. Somewhere behind the canvas, something lets go."), 5.0f);
			State->BreakSeal(EKamraSealKind::Portrait);
			return;
		}
		// The wrong one. It blinks.
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("PortraitWrong", "Under your fingers, the painted eyes move. They were watching you the whole time. Something in the rooms heard that."), 5.0f);
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Scare_Sting_01")), 0.6f);
		FKamraFractureFX::Pulse(this, 0.8f);
		UKamraNoiseSubsystem::Report(this, GetActorLocation(), 1600.0f, Interactor, TEXT("Portrait"));
		return;
	}
	AKamraHUD::ShowMessageFor(Interactor, bClosedEyes ? LOCTEXT("PortraitShut", "Its eyes are painted shut, and weeping.")
		: LOCTEXT("PortraitLook", "The eyes are painted with great care. Wherever you stand, they are looking at you."), 4.0f);
}

// ------------------------------------------------------------------ Seal pieces

AKamraSealPiece::AKamraSealPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(30.0f, 30.0f, 30.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AKamraSealPiece::Setup()
{
	using N = FKamraNightmare;
	USceneComponent* Root = GetRootComponent();
	const float Floor = -Volume->GetUnscaledBoxExtent().Z; // the actor sits with its box resting on the floor
	if (Role == EKamraSealPieceRole::Candle)
	{
		Volume->SetBoxExtent(FVector(35.0f, 35.0f, 30.0f));
		const float Base = -30.0f;
		// A candlestick: brass foot, wax, a wick; and beside it the thing it is named for.
		N::Part(this, Root, N::Shape(TEXT("Cylinder")), N::Mat(TEXT("MI_Brass")), FVector(0, 0, Base + 1.5f), FVector(0.14f, 0.14f, 0.03f));
		N::Part(this, Root, N::Shape(TEXT("Cylinder")), N::Mat(TEXT("MI_Wax")) ? N::Mat(TEXT("MI_Wax")) : N::Mat(TEXT("MI_Linen_Ivory")), FVector(0, 0, Base + 15.0f), FVector(0.05f, 0.05f, 0.25f));
		Flame = N::Part(this, Root, N::Shape(TEXT("Sphere")), N::Mat(TEXT("MI_Candle_Flame")) ? N::Mat(TEXT("MI_Candle_Flame")) : N::Mat(TEXT("MI_Emissive_Bulb")), FVector(0, 0, Base + 30.0f), FVector(0.015f, 0.015f, 0.035f));
		if (Flame) { Flame->SetVisibility(false); }
		Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Root);
		Light->SetRelativeLocation(FVector(0, 0, Base + 34.0f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetAttenuationRadius(420.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
		Light->RegisterComponent();
		AddInstanceComponent(Light);
		if (UStaticMesh* Companion = N::KitMesh(*CompanionMesh.ToString()))
		{
			N::Part(this, Root, Companion, nullptr, FVector(0, 26.0f, Base), FVector::OneVector, FRotator(0, 200.0f, 0));
		}
	}
	else if (Role == EKamraSealPieceRole::Token)
	{
		Volume->SetBoxExtent(FVector(22.0f, 22.0f, 15.0f));
		// The token glints: a small cold light, so you can find it with the torch off if you are patient.
		UStaticMesh* Mesh = N::KitMesh(*CompanionMesh.ToString());
		N::Part(this, Root, Mesh ? Mesh : N::Shape(TEXT("Sphere")), Mesh ? nullptr : N::Mat(TEXT("MI_Brass")), FVector(0, 0, -15.0f),
			Mesh ? FVector::OneVector : FVector(0.06f));
		Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Root);
		Light->SetRelativeLocation(FVector(0, 0, 10.0f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(1.2f);
		Light->SetAttenuationRadius(120.0f);
		Light->SetLightColor(FLinearColor(0.7f, 0.8f, 1.0f));
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		AddInstanceComponent(Light);
	}
	(void)Floor;
}

void AKamraSealPiece::SetLit(bool bOn)
{
	bLit = bOn;
	if (Flame) { Flame->SetVisibility(bOn); }
	if (Light) { Light->SetIntensity(bOn ? 14.0f : 0.0f); }
}

bool AKamraSealPiece::CanInteract_Implementation(AActor* Interactor) const
{
	return !bTaken;
}

FText AKamraSealPiece::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	const AKamraAdventureState* State = AKamraAdventureState::Get(this);
	const FKamraAdventureDef* D = State ? State->Def() : nullptr;
	switch (Role)
	{
	case EKamraSealPieceRole::Token:
		return FText::Format(LOCTEXT("TakeToken", "Take {0}"), D ? D->TokenName : FText::GetEmpty());
	case EKamraSealPieceRole::Altar:
		return FText::Format(LOCTEXT("UseAltar", "Look at {0}"), D ? D->AltarName : FText::GetEmpty());
	default:
		return bLit ? FText::Format(LOCTEXT("CandleLit", "The candle by {0} is burning"), CandleName)
			: FText::Format(LOCTEXT("LightCandle", "Light the candle by {0}"), CandleName);
	}
}

void AKamraSealPiece::Interact_Implementation(AActor* Interactor)
{
	AKamraAdventureState* State = AKamraAdventureState::Get(this);
	if (!State)
	{
		return;
	}
	const FKamraAdventureDef* D = State->Def();
	switch (Role)
	{
	case EKamraSealPieceRole::Token:
	{
		bTaken = true;
		++State->TokensHeld;
		if (UKamraInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UKamraInventoryComponent>() : nullptr)
		{
			FKamraInventoryItem Item;
			Item.ItemTag = KamraTags::Item_Relic;
			Item.DisplayName = D ? D->TokenName : LOCTEXT("Relic", "A keepsake");
			Item.Description = D ? FText::Format(LOCTEXT("RelicText", "It belongs at {0}."), D->AltarName) : FText::GetEmpty();
			Item.bStackable = true;
			Item.Quantity = 1;
			Item.Data = nullptr;
			Inventory->AddItem(Item);
		}
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Pickup")), 0.6f);
		AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("TokenTaken", "You take {0}. ({1} of {2})"), D ? D->TokenName : FText::GetEmpty(),
			FText::AsNumber(State->TokensHeld + State->TokensPlaced), FText::AsNumber(AKamraAdventureState::TokensNeeded)), 4.0f);
		Destroy();
		return;
	}
	case EKamraSealPieceRole::Altar:
	{
		if (State->IsBroken(EKamraSealKind::Offering))
		{
			AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("AltarDone", "Everything is back where it belongs."), 3.0f);
			return;
		}
		if (State->TokensHeld > 0)
		{
			if (UKamraInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UKamraInventoryComponent>() : nullptr)
			{
				Inventory->RemoveItemByTag(KamraTags::Item_Relic, State->TokensHeld);
			}
			for (int32 Index = 0; Index < State->TokensHeld; ++Index)
			{
				const float Angle = (State->TokensPlaced + Index) * 2.1f;
				Placed.Add(FKamraNightmare::Part(this, GetRootComponent(), FKamraNightmare::Shape(TEXT("Sphere")), FKamraNightmare::Mat(TEXT("MI_Brass")),
					FVector(FMath::Cos(Angle) * 12.0f, FMath::Sin(Angle) * 12.0f, 32.0f), FVector(0.05f)));
			}
			State->TokensPlaced += State->TokensHeld;
			State->TokensHeld = 0;
			UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_EvidenceBoard_Pin")), 0.7f);
		}
		if (State->TokensPlaced >= AKamraAdventureState::TokensNeeded)
		{
			AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("AltarFull", "You put them back on {0}. All of them. The room is very still."), D ? D->AltarName : FText::GetEmpty()), 4.0f);
			State->BreakSeal(EKamraSealKind::Offering);
		}
		else
		{
			AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("AltarNeed", "{0}\n\nIt is waiting for {1}: {2} of {3} given back."), D ? D->AltarIntro : FText::GetEmpty(),
				D ? D->TokenName : FText::GetEmpty(), FText::AsNumber(State->TokensPlaced), FText::AsNumber(AKamraAdventureState::TokensNeeded)), 7.0f);
			if (D) { AKamraHUD::SpeakFor(this, D->AltarIntro); }
		}
		return;
	}
	case EKamraSealPieceRole::Candle:
	{
		if (bLit || State->IsBroken(EKamraSealKind::Candles))
		{
			return;
		}
		const bool bRight = State->CandleOrder.IsValidIndex(State->CandleProgress) && State->CandleOrder[State->CandleProgress] == CandleIndex;
		if (bRight)
		{
			SetLit(true);
			++State->CandleProgress;
			UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(TEXT("SFX_Candle_Light")), GetActorLocation(), 0.8f);
			if (State->CandleProgress >= State->CandleOrder.Num())
			{
				AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("CandlesDone", "The fourth flame catches. All four burn straight up, very still, as if the rooms had stopped breathing."), 5.0f);
				State->BreakSeal(EKamraSealKind::Candles);
			}
			else
			{
				AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("CandleOk", "The wick catches. ({0} of 4)"), FText::AsNumber(State->CandleProgress)), 3.0f);
			}
			return;
		}
		// Wrong: every candle in the rooms goes out at once, and something hears it.
		for (TActorIterator<AKamraSealPiece> It(GetWorld()); It; ++It)
		{
			if (It->Role == EKamraSealPieceRole::Candle) { It->SetLit(false); }
		}
		State->CandleProgress = 0;
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Candle_Snuff")), 0.9f);
		FKamraFractureFX::Pulse(this, 0.5f);
		UKamraNoiseSubsystem::Report(this, GetActorLocation(), 1400.0f, Interactor, TEXT("Candles"));
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("CandleWrong", "Not that one. Someone blows, very close to your ear, and every candle in the rooms goes out. The order is written on a wall somewhere."), 5.0f);
		return;
	}
	}
}


// ------------------------------------------------------------------ Signature puzzles

AKamraRiddlePiece::AKamraRiddlePiece()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(40.0f, 40.0f, 60.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Volume);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool AKamraRiddlePiece::CanInteract_Implementation(AActor* Interactor) const
{
	const AKamraAdventureState* State = AKamraAdventureState::Get(this);
	return !bDone && !(State && State->IsBroken(EKamraSealKind::Signature));
}

FText AKamraRiddlePiece::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	const AKamraAdventureState* State = AKamraAdventureState::Get(this);
	const FKamraAdventureDef* D = State ? State->Def() : nullptr;
	if (bKnockDoor)
	{
		return bHeard ? LOCTEXT("KnockBack", "Knock on the door (answer the knocking)") : LOCTEXT("KnockListen", "Put your ear to the door");
	}
	return D ? FText::Format(D->RiddlePrompt, Label) : Label;
}

void AKamraRiddlePiece::Interact_Implementation(AActor* Interactor)
{
	AKamraAdventureState* State = AKamraAdventureState::Get(this);
	const FKamraAdventureDef* D = State ? State->Def() : nullptr;
	if (!State || !D)
	{
		return;
	}
	if (bKnockDoor)
	{
		if (!bHeard)
		{
			PlayPattern();
			return;
		}
		UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(TEXT("SFX_Wall_Knock_Solid")), GetActorLocation(), 0.9f);
		if (Answer.Num() == 0 || SinceKnock > 0.9f) { Answer.Add(1); } else { ++Answer.Last(); }
		SinceKnock = 0.0f;
		SetActorTickEnabled(true);
		return;
	}
	if (bRight)
	{
		bDone = true;
		++State->RiddleFound;
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Pickup")), 0.7f);
		AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("RiddleRight", "{0}  ({1} of {2})"), D->RiddleRight, FText::AsNumber(State->RiddleFound), FText::AsNumber(D->RiddleNeeded)), 5.0f);
		Body->SetVisibility(false);
		if (State->RiddleFound >= D->RiddleNeeded)
		{
			State->BreakSeal(EKamraSealKind::Signature);
		}
		return;
	}
	// The wrong one. It is not empty.
	bDone = true;
	const FString Name = FString::Printf(TEXT("SFX_Shriek_%02d"), FMath::RandRange(1, 4));
	UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(*Name), GetActorLocation() + FVector(0, 0, 60), 0.9f, FMath::FRandRange(0.9f, 1.2f));
	FKamraFractureFX::Pulse(this, 0.7f);
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 1500.0f, Interactor, TEXT("Riddle"));
	AKamraHUD::ShowMessageFor(Interactor, FText::Format(D->RiddleWrong, Label), 5.0f);
}

void AKamraRiddlePiece::PlayPattern()
{
	bHeard = true;
	Answer.Reset();
	float T = 0.3f;
	for (int32 Group = 0; Group < KnockPattern.Num(); ++Group)
	{
		for (int32 K = 0; K < KnockPattern[Group]; ++K)
		{
			FTimerHandle H;
			TWeakObjectPtr<AKamraRiddlePiece> Weak(this);
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [Weak]()
			{
				if (Weak.IsValid()) { UGameplayStatics::PlaySoundAtLocation(Weak.Get(), FKamraNightmare::Sound(TEXT("SFX_Wall_Knock_Hollow")), Weak->GetActorLocation() - FVector(0, 0, 60), 1.0f); }
			}), T, false);
			T += 0.4f;
		}
		T += 1.2f;
	}
	FString Heard;
	for (int32 Group = 0; Group < KnockPattern.Num(); ++Group)
	{
		for (int32 K = 0; K < KnockPattern[Group]; ++K) { Heard += TEXT("knock "); }
		if (Group + 1 < KnockPattern.Num()) { Heard += TEXT("...  "); }
	}
	AKamraHUD::ShowCaptionFor(this, FText::Format(LOCTEXT("KnockHeard", "very low down, on the other side: {0}"), FText::FromString(Heard.TrimEnd())));
}

void AKamraRiddlePiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SinceKnock < 0.0f)
	{
		SetActorTickEnabled(false);
		return;
	}
	SinceKnock += DeltaSeconds;
	if (SinceKnock > 2.5f)
	{
		SinceKnock = -1.0f;
		SetActorTickEnabled(false);
		Judge();
	}
}

void AKamraRiddlePiece::Judge()
{
	AKamraAdventureState* State = AKamraAdventureState::Get(this);
	const FKamraAdventureDef* D = State ? State->Def() : nullptr;
	if (!State || !D)
	{
		return;
	}
	if (Answer == KnockPattern)
	{
		bDone = true;
		AKamraHUD::ShowMessageFor(UGameplayStatics::GetPlayerPawn(this, 0), D->RiddleRight, 6.0f);
		State->BreakSeal(EKamraSealKind::Signature);
		return;
	}
	bHeard = false; // listen again
	Answer.Reset();
	UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Scare_Sting_01")), 0.5f);
	FKamraFractureFX::Pulse(this, 0.6f);
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 1200.0f, UGameplayStatics::GetPlayerPawn(this, 0), TEXT("Knock"));
	AKamraHUD::ShowMessageFor(UGameplayStatics::GetPlayerPawn(this, 0), FText::Format(D->RiddleWrong, Label), 6.0f);
}

void AKamraRiddlePiece::DebugSolve()
{
	if (bKnockDoor)
	{
		Answer = KnockPattern;
		bHeard = true;
		Judge();
	}
	else if (bRight && !bDone)
	{
		Interact_Implementation(UGameplayStatics::GetPlayerPawn(this, 0));
	}
}

#undef LOCTEXT_NAMESPACE
