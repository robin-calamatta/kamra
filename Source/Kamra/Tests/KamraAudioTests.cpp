// KAMRA — automation tests for footsteps and the imported asset set.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Audio/KamraFootstepComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Sound/SoundWave.h"

namespace
{
	constexpr EAutomationTestFlags KamraAudioTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraFootstepStride, "Kamra.Audio.Footsteps.StepEveryStride", KamraAudioTestFlags)
bool FKamraFootstepStride::RunTest(const FString& Parameters)
{
	float Accumulated = 0.0f;
	int32 Steps = 0;
	// 10 m at 25 cm per frame with a 160 cm stride: 6 steps, remainder carried.
	for (int32 Frame = 0; Frame < 40; ++Frame)
	{
		Steps += UKamraFootstepComponent::AccumulateStride(Accumulated, 25.0f, 160.0f) ? 1 : 0;
	}
	TestEqual(TEXT("Steps over 10 m"), Steps, 6);
	TestTrue(TEXT("Remainder below one stride"), Accumulated < 160.0f);
	TestFalse(TEXT("Negative distance never steps"), UKamraFootstepComponent::AccumulateStride(Accumulated, -1000.0f, 160.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraFootstepNoRepeat, "Kamra.Audio.Footsteps.NeverRepeatsVariation", KamraAudioTestFlags)
bool FKamraFootstepNoRepeat::RunTest(const FString& Parameters)
{
	FRandomStream Stream(1234);
	int32 Previous = INDEX_NONE;
	TSet<int32> Seen;
	for (int32 Index = 0; Index < 200; ++Index)
	{
		const int32 Next = UKamraFootstepComponent::PickVariation(4, Previous, Stream);
		if (!TestTrue(TEXT("Index in range"), Next >= 0 && Next < 4) || !TestNotEqual(TEXT("Differs from previous"), Next, Previous))
		{
			return false;
		}
		Seen.Add(Next);
		Previous = Next;
	}
	TestEqual(TEXT("All variations used"), Seen.Num(), 4);
	TestEqual(TEXT("Single sound"), UKamraFootstepComponent::PickVariation(1, 0, Stream), 0);
	TestEqual(TEXT("No sounds"), UKamraFootstepComponent::PickVariation(0, INDEX_NONE, Stream), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraImportedSlice, "Kamra.Assets.SliceSetImported", KamraAudioTestFlags)
bool FKamraImportedSlice::RunTest(const FString& Parameters)
{
	// Assets the gameplay code and the dev map reference by path.
	const TCHAR* Sounds[] = {
		TEXT("/Game/Kamra/Audio/SFX/SFX_Footstep_Carpet_01.SFX_Footstep_Carpet_01"),
		TEXT("/Game/Kamra/Audio/SFX/SFX_Door_Open.SFX_Door_Open"),
		TEXT("/Game/Kamra/Audio/SFX/SFX_Door_Close.SFX_Door_Close"),
		TEXT("/Game/Kamra/Audio/SFX/SFX_Door_Locked_Rattle.SFX_Door_Locked_Rattle"),
		TEXT("/Game/Kamra/Audio/SFX/SFX_Pickup.SFX_Pickup"),
	};
	for (const TCHAR* Path : Sounds)
	{
		TestNotNull(Path, LoadObject<USoundWave>(nullptr, Path));
	}
	const USoundWave* Loop = LoadObject<USoundWave>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_RoomTone_Lobby_Loop.SFX_RoomTone_Lobby_Loop"));
	if (TestNotNull(TEXT("Lobby room tone"), Loop))
	{
		TestTrue(TEXT("Room tone loops"), Loop->bLooping);
	}

	const UStaticMesh* Leaf = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Kamra/Meshes/Greybox/SM_Door_Leaf.SM_Door_Leaf"));
	if (TestNotNull(TEXT("Door leaf mesh"), Leaf))
	{
		TestTrue(TEXT("Door leaf has simple collision"), Leaf->GetBodySetup() && Leaf->GetBodySetup()->AggGeom.GetElementCount() > 0);
		TestTrue(TEXT("Door leaf is door-sized"), FMath::IsNearlyEqual(Leaf->GetBoundingBox().GetSize().Z, 217.0f, 5.0f));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
