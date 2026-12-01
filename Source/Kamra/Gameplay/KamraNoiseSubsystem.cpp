// KAMRA — world-wide noise events that creatures can hear.

#include "Gameplay/KamraNoiseSubsystem.h"

#include "Engine/World.h"

void UKamraNoiseSubsystem::ReportNoise(FVector Location, float Radius, AActor* Source, FName Kind)
{
	if (Radius <= 0.0f)
	{
		return;
	}
	LastNoise.Location = Location;
	LastNoise.Radius = Radius;
	LastNoise.Source = Source;
	LastNoise.Kind = Kind;
	++NoiseCount;
	OnNoise.Broadcast(LastNoise);
}

void UKamraNoiseSubsystem::Report(const UObject* WorldContext, const FVector& Location, float Radius, AActor* Source, FName Kind)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (UKamraNoiseSubsystem* Noise = World ? World->GetSubsystem<UKamraNoiseSubsystem>() : nullptr)
	{
		Noise->ReportNoise(Location, Radius, Source, Kind);
	}
}

bool UKamraNoiseSubsystem::CanHear(const FKamraNoiseEvent& Noise, const FVector& ListenerLocation, float Sensitivity)
{
	return FVector::DistSquared(Noise.Location, ListenerLocation) <= FMath::Square(Noise.Radius * Sensitivity);
}
