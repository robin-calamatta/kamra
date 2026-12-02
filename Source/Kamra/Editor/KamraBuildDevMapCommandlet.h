// KAMRA — builds the greybox dev map used to test interaction systems.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "KamraBuildDevMapCommandlet.generated.h"

/**
 * Generates /Game/Kamra/Maps/L_Dev_Interaction: a greybox lobby, a corridor with three doors,
 * three small rooms (Room 312 locked), a key, the 1974 photograph, a noisemaker and a checkpoint.
 * Also creates palette material instances under /Game/Kamra/Materials/Greybox.
 *
 * Run (editor closed):
 *   UnrealEditor-Cmd.exe "<project>.uproject" -run=KamraBuildDevMap -unattended -nopause -nullrhi
 *
 * Re-running overwrites the map, so don't hand-edit L_Dev_Interaction; copy it first.
 */
UCLASS()
class UKamraBuildDevMapCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UKamraBuildDevMapCommandlet();

	virtual int32 Main(const FString& Params) override;
};
