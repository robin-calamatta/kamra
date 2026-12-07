// KAMRA — realistic figure replacement. See the header for the idea.

#include "Characters/KamraFigureVisuals.h"

#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogKamraFigures, Log, All);

namespace KamraFigures
{
	constexpr float SweepInterval = 0.5f;

	static FName MeshNameOf(const UStaticMeshComponent* Component)
	{
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		return Mesh ? Mesh->GetFName() : NAME_None;
	}

	static bool IsRenderedPlaceholderCandidate(const UStaticMeshComponent* Component)
	{
		// Skip our own replacement actors and anything already torn down.
		return IsValid(Component) && !Component->IsBeingDestroyed() && Component->GetOwner()
			&& !Component->GetOwner()->ActorHasTag(TEXT("KamraFigureReplacement"));
	}
}

bool UKamraFigureVisualsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE) && Super::ShouldCreateSubsystem(Outer);
}

void UKamraFigureVisualsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Optional: no asset yet means the game looks exactly as before.
	const FString Package = FPackageName::ObjectPathToPackageName(FString(DataPath));
	if (!FPackageName::DoesPackageExist(Package))
	{
		return;
	}
	Data = LoadObject<UKamraFigureVisualsData>(nullptr, DataPath);
	if (!Data || !Data->bEnabled || Data->Figures.IsEmpty())
	{
		Data = nullptr;
		return;
	}

	Random.Initialize(static_cast<int32>(GetTypeHash(InWorld.GetName())));
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UKamraFigureVisualsSubsystem::OnActorSpawned));
	Refresh();
	UE_LOG(LogKamraFigures, Log, TEXT("Figure visuals: %d mapped, %d live in %s."), Data->Figures.Num(), Applied.Num(), *InWorld.GetName());
}

void UKamraFigureVisualsSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FApplied>& Pair : Applied)
	{
		Remove(Pair.Key.Get(), Pair.Value, /*bRestorePlaceholder*/ false);
	}
	Applied.Reset();
	Data = nullptr;
	Super::Deinitialize();
}

TStatId UKamraFigureVisualsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKamraFigureVisualsSubsystem, STATGROUP_Tickables);
}

void UKamraFigureVisualsSubsystem::OnActorSpawned(AActor* Actor)
{
	if (!Data || !Actor || Actor->ActorHasTag(TEXT("KamraFigureReplacement")))
	{
		return;
	}
	TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
	for (UStaticMeshComponent* Component : Components)
	{
		ConsiderComponent(Component);
	}
}

void UKamraFigureVisualsSubsystem::Refresh()
{
	if (!Data)
	{
		return;
	}
	UWorld* World = GetWorld();

	// Drop entries whose placeholder died or now shows a different mesh.
	for (auto It = Applied.CreateIterator(); It; ++It)
	{
		UStaticMeshComponent* Component = It.Key().Get();
		if (!KamraFigures::IsRenderedPlaceholderCandidate(Component) || KamraFigures::MeshNameOf(Component) != It.Value().MeshName
			|| !It.Value().Replacement.IsValid())
		{
			Remove(Component, It.Value(), /*bRestorePlaceholder*/ true);
			It.RemoveCurrent();
		}
	}

	// Pick up new placeholders (meshes are often set after spawn, so the spawn hook alone isn't enough).
	for (TObjectIterator<UStaticMeshComponent> It(RF_ClassDefaultObject, /*bIncludeDerivedClasses*/ true, EInternalObjectFlags::Garbage); It; ++It)
	{
		if (It->GetWorld() == World)
		{
			ConsiderComponent(*It);
		}
	}
}

void UKamraFigureVisualsSubsystem::ConsiderComponent(UStaticMeshComponent* Component)
{
	if (!KamraFigures::IsRenderedPlaceholderCandidate(Component) || Applied.Contains(Component))
	{
		return;
	}
	const FName MeshName = KamraFigures::MeshNameOf(Component);
	if (MeshName.IsNone())
	{
		return;
	}
	if (const FKamraFigureVisual* Visual = Data->Figures.Find(MeshName))
	{
		if (Applied.Num() < Data->MaxLiveFigures)
		{
			Apply(Component, MeshName, *Visual);
		}
		else if (!bWarnedCap)
		{
			bWarnedCap = true;
			UE_LOG(LogKamraFigures, Log, TEXT("Figure cap (%d) reached; %s stays a placeholder."), Data->MaxLiveFigures, *MeshName.ToString());
		}
	}
}

void UKamraFigureVisualsSubsystem::Apply(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Visual)
{
	TSubclassOf<AActor> Class;
	if (const TSubclassOf<AActor>* Cached = LoadedClasses.Find(MeshName))
	{
		Class = *Cached;
	}
	else
	{
		Class = Visual.ActorClass.LoadSynchronous();
		LoadedClasses.Add(MeshName, Class);
		if (!Class)
		{
			UE_LOG(LogKamraFigures, Warning, TEXT("Figure %s: actor class %s did not load; keeping the placeholder."),
				*MeshName.ToString(), *Visual.ActorClass.ToString());
		}
	}
	if (!Class)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = Component->GetOwner();
	Params.ObjectFlags |= RF_Transient;
	AActor* Replacement = GetWorld()->SpawnActor<AActor>(Class, Component->GetComponentTransform(), Params);
	if (!Replacement)
	{
		UE_LOG(LogKamraFigures, Warning, TEXT("Figure %s: could not spawn %s."), *MeshName.ToString(), *Class->GetName());
		return;
	}
	Replacement->Tags.Add(TEXT("KamraFigureReplacement"));
	Replacement->SetActorEnableCollision(false);
	Replacement->AttachToComponent(Component, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	if (USceneComponent* Root = Replacement->GetRootComponent())
	{
		Root->SetRelativeLocationAndRotation(Visual.Offset.GetLocation(), Visual.Offset.GetRotation());
		if (Visual.bIgnorePlaceholderScale)
		{
			Root->SetUsingAbsoluteScale(true);
			Root->SetWorldScale3D(Visual.Offset.GetScale3D());
		}
		else
		{
			Root->SetRelativeScale3D(Visual.Offset.GetScale3D());
		}
	}

	TInlineComponentArray<USkeletalMeshComponent*> Skeletal(Replacement);
	USkeletalMeshComponent* Body = nullptr;
	for (USkeletalMeshComponent* Mesh : Skeletal)
	{
		if (Mesh->GetFName() == TEXT("Body")) { Body = Mesh; break; }
	}
	if (!Body && Skeletal.Num() > 0)
	{
		Body = Skeletal[0];
	}

	UAnimationAsset* Pose = Visual.Pose.LoadSynchronous();
	if (Pose && Body)
	{
		Body->PlayAnimation(Pose, Visual.bLoopPose);
		const UAnimSequenceBase* Sequence = Cast<UAnimSequenceBase>(Pose);
		if (Visual.bRandomisePoseStart && Sequence && Sequence->GetPlayLength() > 0.0f)
		{
			Body->SetPosition(Random.FRandRange(0.0f, Sequence->GetPlayLength()), /*bFireNotifies*/ false);
		}
	}

	for (const FKamraFigureAttachment& Attachment : Visual.Attachments)
	{
		UStaticMesh* PropMesh = Attachment.Mesh.LoadSynchronous();
		if (!PropMesh || !Body)
		{
			continue;
		}
		UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(Replacement, NAME_None, RF_Transient);
		Prop->SetStaticMesh(PropMesh);
		Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Prop->SetupAttachment(Body, Attachment.Socket);
		Prop->SetRelativeTransform(Attachment.Offset);
		Prop->RegisterComponent();
		Replacement->AddInstanceComponent(Prop);
	}

	// Stop the placeholder rendering, but leave its visibility flags alone: game code uses those to show/hide figures,
	// and we mirror them onto the replacement every frame.
	FApplied Entry;
	Entry.Replacement = Replacement;
	Entry.MeshName = MeshName;
	Entry.bCastShadow = Component->CastShadow;
	Entry.bRenderInMainPass = Component->bRenderInMainPass;
	Entry.bRenderInDepthPass = Component->bRenderInDepthPass;
	Entry.bVisibleInRayTracing = Component->bVisibleInRayTracing;
	Entry.bVisibleInReflectionCaptures = Component->bVisibleInReflectionCaptures;

	Component->SetCastShadow(false);
	Component->SetRenderInMainPass(false);
	Component->SetRenderInDepthPass(false);
	Component->SetVisibleInRayTracing(false);
	Component->bVisibleInReflectionCaptures = false;
	Component->MarkRenderStateDirty();

	SyncVisibility(Component, Replacement);
	Applied.Add(Component, Entry);
	UE_LOG(LogKamraFigures, Log, TEXT("Figure %s on %s -> %s at %s (%d live)."), *MeshName.ToString(), *GetNameSafe(Component->GetOwner()),
		*Class->GetName(), *Replacement->GetActorLocation().ToCompactString(), Applied.Num());
}

void UKamraFigureVisualsSubsystem::Remove(UStaticMeshComponent* Component, FApplied& Entry, bool bRestorePlaceholder)
{
	if (AActor* Replacement = Entry.Replacement.Get())
	{
		Replacement->Destroy();
	}
	Entry.Replacement.Reset();
	if (bRestorePlaceholder && IsValid(Component))
	{
		Component->SetCastShadow(Entry.bCastShadow);
		Component->SetRenderInMainPass(Entry.bRenderInMainPass);
		Component->SetRenderInDepthPass(Entry.bRenderInDepthPass);
		Component->SetVisibleInRayTracing(Entry.bVisibleInRayTracing);
		Component->bVisibleInReflectionCaptures = Entry.bVisibleInReflectionCaptures;
		Component->MarkRenderStateDirty();
	}
}

void UKamraFigureVisualsSubsystem::SyncVisibility(UStaticMeshComponent* Component, AActor* Replacement) const
{
	const bool bShown = Component->IsVisible() && !Component->bHiddenInGame && Component->GetOwner() && !Component->GetOwner()->IsHidden();
	if (Replacement->IsHidden() == bShown)
	{
		Replacement->SetActorHiddenInGame(!bShown);
	}
}

void UKamraFigureVisualsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Data)
	{
		return;
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FApplied>& Pair : Applied)
	{
		UStaticMeshComponent* Component = Pair.Key.Get();
		AActor* Replacement = Pair.Value.Replacement.Get();
		if (Component && Replacement)
		{
			SyncVisibility(Component, Replacement);
		}
	}
	SweepTimer -= DeltaTime;
	if (SweepTimer <= 0.0f)
	{
		SweepTimer = KamraFigures::SweepInterval;
		Refresh();
	}
}
