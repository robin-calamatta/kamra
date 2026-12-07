// KAMRA — loading screens: while a level loads, one of the police photographs of the hotel (black and white, chalk
// outlines where the bodies were), with a small loading indicator bottom right.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Styling/SlateBrush.h"
#include "KamraLoadingScreen.generated.h"

class UTexture2D;

UCLASS()
class KAMRA_API UKamraLoadingScreen : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void BeginLoad(const FString& MapName);
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Photos;
	FSlateBrush Brush;
	int32 Next = 0;
};
