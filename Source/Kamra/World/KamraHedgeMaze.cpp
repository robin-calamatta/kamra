// KAMRA — the Memory Walk: the hedge labyrinth north of the hotel. See KamraHedgeMaze.h and Docs/HEDGE_MAZE.md.

#include "World/KamraHedgeMaze.h"
#include "Kamra.h"
#include "KamraGameMode.h"
#include "AI/KamraCreatures.h"
#include "AI/KamraStiltwalker.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Game/KamraStory.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Gameplay/KamraPuzzles.h"
#include "Gameplay/KamraSnowfall.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraCheckpointTrigger.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"
#include "World/KamraRuntimeBuilder.h"
#include "World/KamraTower.h"

#define LOCTEXT_NAMESPACE "KamraHedgeMaze"

namespace KamraMaze
{
	const FLinearColor TorchColour(1.0f, 0.46f, 0.16f);
	const FLinearColor CandleColour(1.0f, 0.6f, 0.3f);

	APawn* Player(const UObject* Context)
	{
		const APlayerController* PC = Context ? UGameplayStatics::GetPlayerController(Context, 0) : nullptr;
		return PC ? PC->GetPawn() : nullptr;
	}

	float Wrap(float Angle)
	{
		Angle = FMath::Fmod(Angle, 2.0f * PI);
		return Angle < 0.0f ? Angle + 2.0f * PI : Angle;
	}

	void Play(const UObject* Context, const TCHAR* Name, const FVector& At, float Volume)
	{
		if (USoundBase* Sound = FKamraNightmare::Sound(Name))
		{
			UGameplayStatics::PlaySoundAtLocation(Context, Sound, At, Volume, FMath::FRandRange(0.94f, 1.06f));
		}
	}
}

// ================================================================ The plan

int32 FKamraPolarMaze::RingOf(int32 CellIndex) const
{
	for (int32 Ring = Rings - 1; Ring >= 0; --Ring)
	{
		if (CellIndex >= FirstCell[Ring]) { return Ring; }
	}
	return 0;
}

int32 FKamraPolarMaze::Parent(int32 CellIndex) const
{
	const int32 Ring = RingOf(CellIndex);
	if (Ring == 0) { return INDEX_NONE; }
	const int32 Ratio = Sectors[Ring] / Sectors[Ring - 1];
	return Cell(Ring - 1, SectorOf(CellIndex) / Ratio);
}

void FKamraPolarMaze::Span(int32 CellIndex, float& A0, float& A1) const
{
	const int32 Ring = RingOf(CellIndex);
	const float Step = 2.0f * PI / Sectors[Ring];
	A0 = SectorOf(CellIndex) * Step;
	A1 = A0 + Step;
}

FVector2D FKamraPolarMaze::Centre(int32 CellIndex) const
{
	float A0, A1;
	Span(CellIndex, A0, A1);
	const float Mid = (A0 + A1) * 0.5f;
	const float R = InnerRadius(RingOf(CellIndex)) + RingWidth * 0.5f;
	return FVector2D(FMath::Cos(Mid), FMath::Sin(Mid)) * R;
}

int32 FKamraPolarMaze::CellAtAngle(int32 Ring, float Angle) const
{
	const float Step = 2.0f * PI / Sectors[Ring];
	return Cell(Ring, FMath::Clamp(FMath::FloorToInt(KamraMaze::Wrap(Angle) / Step), 0, Sectors[Ring] - 1));
}

TArray<int32> FKamraPolarMaze::Open(int32 CellIndex) const
{
	TArray<int32> Out;
	const int32 Ring = RingOf(CellIndex), Sector = SectorOf(CellIndex);
	const int32 Next = Cell(Ring, Sector + 1), Prev = Cell(Ring, Sector - 1);
	if (OpenCW[CellIndex]) { Out.AddUnique(Next); }
	if (OpenCW[Prev]) { Out.AddUnique(Prev); }
	if (Ring > 0 && OpenIn[CellIndex]) { Out.Add(Parent(CellIndex)); }
	if (Ring < Rings - 1)
	{
		const int32 Ratio = Sectors[Ring + 1] / Sectors[Ring];
		for (int32 K = 0; K < Ratio; ++K)
		{
			const int32 Child = Cell(Ring + 1, Sector * Ratio + K);
			if (OpenIn[Child]) { Out.Add(Child); }
		}
	}
	return Out;
}

TArray<int32> FKamraPolarMaze::Distances(int32 Start) const
{
	TArray<int32> Dist;
	Dist.Init(-1, Num());
	if (!Dist.IsValidIndex(Start)) { return Dist; }
	TArray<int32> Queue = { Start };
	Dist[Start] = 0;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const int32 N : Open(Queue[Head]))
		{
			if (Dist[N] < 0) { Dist[N] = Dist[Queue[Head]] + 1; Queue.Add(N); }
		}
	}
	return Dist;
}

void FKamraPolarMaze::Generate(int32 Seed, float Loops, const TArray<float>& ExitAngles, const TArray<float>& HeartAngles)
{
	FRandomStream R(Seed);
	Sectors.Reset();
	FirstCell.Reset();
	int32 S = 16, Total = 0;
	for (int32 Ring = 0; Ring < Rings; ++Ring)
	{
		// keep the cells about as wide as the rows are deep: split the ring when its cells get too long
		const float Mid = HeartRadius + (Ring + 0.5f) * RingWidth;
		if (Ring > 0 && 2.0f * PI * Mid / (2 * S) >= RingWidth * 0.95f) { S *= 2; }
		Sectors.Add(S);
		FirstCell.Add(Total);
		Total += S;
	}
	OpenCW.Init(0, Total);
	OpenIn.Init(0, Total);
	OpenOut.Init(0, Total);

	auto Around = [this](int32 C)
	{
		TArray<int32> Out;
		const int32 Ring = RingOf(C), Sector = SectorOf(C);
		Out.Add(Cell(Ring, Sector + 1));
		Out.Add(Cell(Ring, Sector - 1));
		if (Ring > 0) { Out.Add(Parent(C)); }
		if (Ring < Rings - 1)
		{
			const int32 Ratio = Sectors[Ring + 1] / Sectors[Ring];
			for (int32 K = 0; K < Ratio; ++K) { Out.Add(Cell(Ring + 1, Sector * Ratio + K)); }
		}
		return Out;
	};
	auto Connect = [this](int32 A, int32 B)
	{
		const int32 RA = RingOf(A), RB = RingOf(B);
		if (RA == RB)
		{
			if (Cell(RA, SectorOf(A) + 1) == B) { OpenCW[A] = 1; } else { OpenCW[B] = 1; }
		}
		else
		{
			OpenIn[RA > RB ? A : B] = 1;
		}
	};

	// One long random walk from the inner ring: every cell reachable, mostly one way to anywhere...
	TArray<uint8> Seen;
	Seen.Init(0, Total);
	const int32 Start = Cell(0, R.RandRange(0, Sectors[0] - 1));
	TArray<int32> Stack = { Start };
	Seen[Start] = 1;
	while (Stack.Num() > 0)
	{
		const int32 C = Stack.Last();
		TArray<int32> Next;
		for (const int32 N : Around(C)) { if (!Seen[N]) { Next.Add(N); } }
		if (Next.Num() == 0) { Stack.Pop(); continue; }
		const int32 N = Next[R.RandRange(0, Next.Num() - 1)];
		Connect(C, N);
		Seen[N] = 1;
		Stack.Add(N);
	}
	// ...then some walls knocked through, so there are loops: you can be headed off, and still get round.
	for (int32 C = 0; C < Total; ++C)
	{
		if (!OpenCW[C] && R.FRand() < Loops) { OpenCW[C] = 1; }
		if (RingOf(C) > 0 && !OpenIn[C] && R.FRand() < Loops) { OpenIn[C] = 1; }
	}
	for (const float A : HeartAngles) { OpenIn[CellAtAngle(0, A)] = 1; }
	for (const float A : ExitAngles) { OpenOut[CellAtAngle(Rings - 1, A)] = 1; }
}

// ================================================================ Lurker

AKamraMazeLurker::AKamraMazeLurker()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(34.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); // slides along the hedges, passes through you

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Collision);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeLocation(FVector(0, 0, -60.0f));
	Body->SetRelativeRotation(FRotator(0, -90.0f, 0)); // the kit faces -Y; the lurker runs along +X
	Body->SetHiddenInGame(true);
}

void AKamraMazeLurker::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Random.Initialize(GetUniqueID());
	Body->SetStaticMesh(nullptr);
	Body->SetHiddenInGame(true);
}

bool AKamraMazeLurker::PlayerInSight(const APawn* Player, float& OutDistance) const
{
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Player->GetActorLocation();
	const FVector Chest = GetActorLocation() + FVector(0, 0, 90.0f);
	OutDistance = FVector::Dist2D(Eye, Chest);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KamraLurkerSight), false, this);
	Params.AddIgnoredActor(Player);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Chest, ECC_Visibility, Params);
}

void AKamraMazeLurker::SetArmed(bool bInArmed)
{
	if (bArmed == bInArmed) { return; }
	bArmed = bInArmed;
	// The figure subsystem only gives a realistic body to the nearest few figures: only carry one while you are near.
	Body->SetStaticMesh(bArmed ? BodyMesh.Get() : nullptr);
}

void AKamraMazeLurker::PlayAt(const TCHAR* SoundName, float Volume) const
{
	KamraMaze::Play(this, SoundName, GetActorLocation() + FVector(0, 0, 100.0f), Volume);
}

void AKamraMazeLurker::StartRush(const APawn* Player)
{
	Phase = EPhase::Rushing;
	PhaseTime = 0.0f;
	RushFor = Random.FRandRange(RushSeconds.X, RushSeconds.Y) + (bFrenzy ? 0.6f : 0.0f);
	SetArmed(true);
	const FVector To = Player->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0, To.Rotation().Yaw, 0));
	Body->SetHiddenInGame(false);
	PlayAt(Random.FRand() < 0.5f ? TEXT("SFX_Blink_Scare") : TEXT("SFX_Scare_Sting_01"), 1.0f);
	PlayAt(TEXT("SFX_Familiar_Footsteps"), 0.9f);
	AKamraFearDirector::Startle(this, 0.45f);
	AKamraHUD::ShowCaptionFor(this, LOCTEXT("LurkCap", "[running footsteps, close]"));
}

void AKamraMazeLurker::Vanish()
{
	Phase = EPhase::Gone;
	PhaseTime = 0.0f;
	Body->SetHiddenInGame(true);
	SetActorLocation(Home, false, nullptr, ETeleportType::TeleportPhysics);
	const FVector2D Rearm = bFrenzy ? RearmSeconds * 0.4f : RearmSeconds;
	RearmAt = Random.FRandRange(Rearm.X, Rearm.Y);
}

void AKamraMazeLurker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = KamraMaze::Player(this);
	if (!Player) { return; }
	PhaseTime += DeltaSeconds;
	const float Far = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation());

	if (Phase == EPhase::Rushing)
	{
		// Straight at you, sliding round the hedges; gone before it reaches you, or when its moment is up.
		if (Far < VanishRange || PhaseTime > RushFor) { Vanish(); return; }
		const FVector Dir = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const FVector Step = Dir * RunSpeed * DeltaSeconds;
		FHitResult Hit;
		SetActorLocation(GetActorLocation() + Step, true, &Hit);
		if (Hit.bBlockingHit)
		{
			const FVector N = Hit.ImpactNormal.GetSafeNormal2D();
			const FVector Left = Step * (1.0f - Hit.Time);
			SetActorLocation(GetActorLocation() + (Left - N * FVector::DotProduct(Left, N)), true);
		}
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, Dir.Rotation().Yaw, 0), DeltaSeconds, 12.0f));
		return;
	}

	CheckTimer -= DeltaSeconds;
	if (CheckTimer > 0.0f) { return; }
	CheckTimer = 0.1f;

	if (Phase == EPhase::Gone)
	{
		SetArmed(false);
		if (PhaseTime >= RearmAt && Far > 1500.0f) { Phase = EPhase::Waiting; bHadSight = true; }
		return;
	}

	// Waiting round its corner. Carry the body only while you are near (it is never shown until it moves).
	SetArmed(Far < 2400.0f || (bArmed && Far < 3200.0f));
	if (Far > 3000.0f) { bHadSight = false; return; }
	float Distance = 0.0f;
	const bool bSight = PlayerInSight(Player, Distance);
	// Only when it comes into view, close: round a corner. If you saw its spot from far off, it stays put.
	if (bSight && !bHadSight && Distance < TriggerRange)
	{
		StartRush(Player);
	}
	bHadSight = bSight;
}

// ================================================================ Keepsakes and the little door

AKamraMazeKeepsake::AKamraMazeKeepsake()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(40.0f, 40.0f, 40.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Volume);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Prompt = LOCTEXT("KeepPrompt", "Take it");
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
}

void AKamraMazeKeepsake::BeginPlay()
{
	Super::BeginPlay();
	SetOut(Lock == nullptr || Lock->IsSolved());
}

void AKamraMazeKeepsake::SetOut(bool bInOut)
{
	bOut = bInOut;
	Mesh->SetHiddenInGame(!bOut || bTaken);
	Volume->SetCollisionEnabled(bOut && !bTaken ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	SetActorTickEnabled(!bOut);
}

void AKamraMazeKeepsake::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bOut && Lock && Lock->IsSolved()) { SetOut(true); } // the lock is open: there it is
}

void AKamraMazeKeepsake::Interact_Implementation(AActor* Interactor)
{
	if (bTaken || !bOut) { return; }
	bTaken = true;
	Mesh->SetHiddenInGame(true);
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Candle) { Candle->GetLightComponent()->SetIntensity(0.0f); }
	KamraMaze::Play(this, TEXT("SFX_Candle_Snuff"), GetActorLocation(), 0.8f);
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 500.0f, Interactor, TEXT("Keepsake"));
	if (Maze) { Maze->OnKeepsakeTaken(this, Interactor); }
	else { AKamraHUD::ShowMessageFor(Interactor, Line, 6.0f); }
}

AKamraMazePhone::AKamraMazePhone()
{
	PrimaryActorTick.bCanEverTick = true;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(30.0f, 30.0f, 25.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Volume);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraMazePhone::BeginPlay()
{
	Super::BeginPlay();
	// Carries a long way, from the right direction: you can follow it through the rows.
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.0f, 0.0f, 0.0f);
	Attenuation->Attenuation.FalloffDistance = RingRange;
	if (!BellSound) { BellSound = FKamraNightmare::Sound(TEXT("SFX_Desk_Bell")); }
}

FText AKamraMazePhone::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return bAnswered ? LOCTEXT("PhoneAgain", "Lift the receiver") : LOCTEXT("PhoneAnswer", "Answer the telephone");
}

void AKamraMazePhone::Interact_Implementation(AActor* Interactor)
{
	if (bAnswered)
	{
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("PhoneDead", "The line is dead. There is snow in the earpiece."), 4.0f);
		return;
	}
	bAnswered = true;
	SetActorTickEnabled(false);
	KamraMaze::Play(this, TEXT("SFX_Photo_Pickup"), GetActorLocation(), 0.6f);
	const FText Call = LOCTEXT("MazePhoneVoss",
		"\"Daniel. You found the telephone. Good. The line is very bad, so listen. The clock in the grand hall: somebody keeps winding it on. It stopped at seventeen minutes past three, and that is where it has to stay. Set it back to three-seventeen. Then come inside. You'll catch your death out there.\"");
	AKamraHUD::ShowMessageFor(Interactor, Call, 12.0f);
	AKamraHUD::SpeakFor(this, Call);
	// It goes in the notebook (FKamraStory: "MazePhone").
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDiscovery(FKamraStory::DiscoveryName(DocumentId));
	}
	AKamraHUD::ShowCaptionFor(this, LOCTEXT("PhoneNote", "[you write it in your notebook]"));
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 700.0f, Interactor, TEXT("Telephone"));
}

void AKamraMazePhone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = KamraMaze::Player(this);
	if (!Player || !BellSound || FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(RingRange)) { return; }
	// An old bell telephone: two seconds of hammer on two bells, four seconds of nothing.
	Cycle += DeltaSeconds;
	if (Cycle > 6.0f) { Cycle -= 6.0f; NextStrike = 0.0f; }
	if (Cycle < 2.0f && Cycle >= NextStrike)
	{
		NextStrike = Cycle + 0.055f;
		++Strike;
		UGameplayStatics::PlaySoundAtLocation(this, BellSound, GetActorLocation() + FVector(0, 0, 10.0f), 0.45f, (Strike % 2) ? 1.0f : 1.19f, 0.0f, Attenuation);
	}
}

AKamraMazeHeartDoor::AKamraMazeHeartDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	Volume->SetupAttachment(Root);
	Volume->SetRelativeLocation(FVector(45.0f, 0.0f, 70.0f));
	Volume->SetBoxExtent(FVector(40.0f, 60.0f, 70.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	Hinge->SetRelativeLocation(FVector(28.0f, -38.0f, 0.0f));
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetRelativeLocation(FVector(0.0f, 38.0f, 63.0f));
	Leaf->SetRelativeScale3D(FVector(0.04f, 0.76f, 1.24f));
	Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(-10.0f, 0.0f, 30.0f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.0f);
	Glow->SetAttenuationRadius(160.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.55f, 0.3f));
	Glow->SetCastShadows(false);
}

FText AKamraMazeHeartDoor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return Tries == 0 ? LOCTEXT("HeartPrompt", "Open the little door") : LOCTEXT("HeartPromptBolt", "Try the bolt");
}

void AKamraMazeHeartDoor::Interact_Implementation(AActor* Interactor)
{
	if (bOpened) { return; }
	const int32 Have = Maze ? Maze->NumCollected() : 0;
	const int32 Need = Maze ? Maze->NumNeeded() : 0;
	if (Have < Need)
	{
		static const FText Refused[] = {
			LOCTEXT("Heart0", "A little wooden door, no higher than your chest, in a stone frame with nothing behind it. There is a bolt on it - on your side - shot home. Your hand won't lift it."),
			LOCTEXT("Heart1", "Close to the wood, very quietly, a girl's voice: \"You didn't bring my things. You always leave my things out in the snow.\"") };
		const FText Line = Tries < 2 ? Refused[Tries]
			: FText::Format(LOCTEXT("HeartCount", "The bolt won't move. Her things are still out in the rows: you have found {0} of {1}."), Have, Need);
		++Tries;
		AKamraHUD::ShowMessageFor(Interactor, Line, 6.0f);
		KamraMaze::Play(this, TEXT("SFX_Door_Locked"), GetActorLocation(), 0.7f);
		UKamraNoiseSubsystem::Report(this, GetActorLocation(), 900.0f, Interactor, TEXT("LittleDoor"));
		return;
	}
	// She has her things back. The bolt draws, the door opens, and then he comes.
	bOpened = true;
	Opener = Interactor;
	NextLine = 0;
	SetActorTickEnabled(true);
	KamraMaze::Play(this, TEXT("SFX_Door_Open"), GetActorLocation(), 0.8f);
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 4000.0f, Interactor, TEXT("LittleDoor"));
	ShowNextLine();
}

void AKamraMazeHeartDoor::ShowNextLine()
{
	static const FText Lines[] = {
		LOCTEXT("Open0", "You set her things down on the step: the mitten, the top, the music box, the block. Then you draw the bolt. It slides back as if it has been waiting for you."),
		LOCTEXT("Open1", "Behind the door, where there should be the other side of the stone, there is a staircase going down, very small, lit from somewhere below. Somebody down there is singing to herself."),
		LOCTEXT("Open2", "The singing stops. \"You came back,\" she says. \"You never come back. Now run, Danny. He's coming. He always comes when you open it.\"") };
	if (NextLine >= (int32)UE_ARRAY_COUNT(Lines))
	{
		if (Maze) { Maze->OnHeartOpened(Opener.Get()); }
		return;
	}
	AKamraHUD::ShowMessageFor(Opener.Get() ? Opener.Get() : KamraMaze::Player(this), Lines[NextLine], 5.0f);
	AKamraHUD::SpeakFor(this, Lines[NextLine]);
	++NextLine;
	GetWorldTimerManager().SetTimer(LineTimer, this, &AKamraMazeHeartDoor::ShowNextLine, 5.2f, false);
}

void AKamraMazeHeartDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	OpenAmount = FMath::Min(1.0f, OpenAmount + DeltaSeconds * 0.35f);
	const float Ease = OpenAmount * OpenAmount * (3.0f - 2.0f * OpenAmount);
	Hinge->SetRelativeRotation(FRotator(0, -100.0f * Ease, 0));
	Glow->SetIntensity(1.2f * Ease * (0.85f + 0.15f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 3.0f)));
}

// ================================================================ The labyrinth

AKamraHedgeMaze::AKamraHedgeMaze()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Static);
	auto MakeSet = [this, Root](const TCHAR* Name, bool bCollide, bool bShadow)
	{
		UInstancedStaticMeshComponent* Set = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Set->SetupAttachment(Root);
		Set->SetMobility(EComponentMobility::Static);
		Set->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		Set->SetCastShadow(bShadow);
		return Set;
	};
	Hedges = MakeSet(TEXT("Hedges"), true, true);
	Tufts = MakeSet(TEXT("Tufts"), false, true);
	Iron = MakeSet(TEXT("Iron"), false, true);
	Flames = MakeSet(TEXT("Flames"), false, false);
	Stone = MakeSet(TEXT("Stone"), true, true);
}

void AKamraHedgeMaze::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(1979);
	TorchBase.Reset();
	for (APointLight* Torch : Torches) { TorchBase.Add(Torch ? Torch->GetLightComponent()->Intensity : 0.0f); }
	for (AKamraMazeKeepsake* Keepsake : Keepsakes) { if (Keepsake) { Keepsake->Maze = this; } }
	if (Keeper)
	{
		Keeper->Deactivate(); // he waits in the outer rows until you are in them
		if (AKamraGameMode* GameMode = GetWorld()->GetAuthGameMode<AKamraGameMode>())
		{
			Keeper->OnCaughtPlayer.AddUniqueDynamic(GameMode, &AKamraGameMode::HandlePlayerCaught);
		}
	}
	// The storm round you while you are in the rows: nine tiles of falling snow that hop along with you.
	for (int32 I = 0; I < 9; ++I)
	{
		const FTransform At(Centre + FVector(0, 0, -5000.0f));
		if (AKamraSnowfall* Fall = GetWorld()->SpawnActorDeferred<AKamraSnowfall>(AKamraSnowfall::StaticClass(), At))
		{
			Fall->Extent = FVector(600.0f, 600.0f, 450.0f);
			Fall->FlakeCount = 420;
			Fall->Wind = FVector(200, -50, 0);
			Fall->FallSpeed = FVector2D(110.0f, 240.0f);
			Fall->FlakeMaterial = FlakeMaterial;
			Fall->FinishSpawning(At);
			Fall->SetActorHiddenInGame(true);
			Snow.Add(Fall);
		}
	}
}

void AKamraHedgeMaze::MoveSnow(const FVector& Player)
{
	const bool bNear = FVector::Dist2D(Player, Centre) < BoundaryRadius + 1500.0f;
	const FIntPoint Cell = bNear ? FIntPoint(FMath::FloorToInt(Player.X / 1200.0f), FMath::FloorToInt(Player.Y / 1200.0f)) : FIntPoint(MAX_int32, MAX_int32);
	if (Cell == SnowCell) { return; }
	SnowCell = Cell;
	for (int32 I = 0; I < Snow.Num(); ++I)
	{
		if (!Snow[I]) { continue; }
		Snow[I]->SetActorHiddenInGame(!bNear);
		if (bNear)
		{
			const FVector2D At((Cell.X + (I % 3) - 1 + 0.5f) * 1200.0f, (Cell.Y + (I / 3) - 1 + 0.5f) * 1200.0f);
			Snow[I]->SetActorLocation(FVector(At.X, At.Y, 450.0f));
		}
	}
}

void AKamraHedgeMaze::WakeKeeper(bool bHunt)
{
	const APawn* Player = KamraMaze::Player(this);
	if (!Keeper || !Player) { return; }
	if (Keeper->GetState() == EKamraCreatureState::Dormant && KeeperStarts.Num() > 0)
	{
		// He comes out of the outer row: far from you when he is only walking, nearer when he is hunting.
		int32 Best = 0;
		float BestScore = -BIG_NUMBER;
		for (int32 I = 0; I < KeeperStarts.Num(); ++I)
		{
			const float D = FVector::Dist2D(KeeperStarts[I], Player->GetActorLocation());
			const float Score = bHunt ? -FMath::Abs(D - 3500.0f) : D;
			if (Score > BestScore) { BestScore = Score; Best = I; }
		}
		Keeper->Activate(KeeperStarts[Best]);
		KamraMaze::Play(this, TEXT("SFX_Shear_Snip_02"), KeeperStarts[Best] + FVector(0, 0, 150.0f), 1.0f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("KeeperCap", "[shears, somewhere in the rows]"));
	}
	if (bHunt) { Keeper->Hunt(); }
}

void AKamraHedgeMaze::OnKeepsakeTaken(AKamraMazeKeepsake* Keepsake, AActor* Taker)
{
	++Collected;
	const FText Line = Keepsake ? Keepsake->Line : FText::GetEmpty();
	const FText Tail = Collected >= NumNeeded()
		? LOCTEXT("KeepAll", "That's all of them. The little door, at the heart.")
		: FText::Format(LOCTEXT("KeepCount", "{0} of {1}."), Collected, NumNeeded());
	AKamraHUD::ShowMessageFor(Taker, FText::Format(LOCTEXT("KeepFmt", "{0}\n\n{1}"), Line, Tail), 7.0f);
	WakeKeeper(false); // taking her things wakes him if he wasn't out already
}

void AKamraHedgeMaze::OnHeartOpened(AActor* Opener)
{
	bHeartOpen = true;
	for (AKamraMazeLurker* Lurker : Lurkers) { if (Lurker) { Lurker->bFrenzy = true; } }
	WakeKeeper(true);
	AKamraFearDirector::Startle(this, 0.6f);
	AKamraHUD::ShowMessageFor(Opener ? Opener : KamraMaze::Player(this), LOCTEXT("RunOut", "Somewhere in the rows, the shears start. Any way out. Run."), 5.0f);
}

void AKamraHedgeMaze::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = KamraMaze::Player(this);
	if (!Player) { return; }
	const FVector P = Player->GetActorLocation();
	MoveSnow(P);

	// Torches: small flames, never steady. Only the ones near you are worth the work.
	FlickerTime += DeltaSeconds;
	for (int32 I = 0; I < Torches.Num(); ++I)
	{
		APointLight* Torch = Torches[I];
		if (!Torch || !TorchBase.IsValidIndex(I) || FVector::DistSquared2D(Torch->GetActorLocation(), P) > FMath::Square(4500.0f)) { continue; }
		const float N = FMath::PerlinNoise1D(FlickerTime * 4.3f + I * 7.31f) + 0.4f * FMath::PerlinNoise1D(FlickerTime * 13.0f + I * 3.1f);
		Torch->GetLightComponent()->SetIntensity(TorchBase[I] * FMath::Clamp(0.8f + 0.3f * N, 0.45f, 1.2f));
	}

	const bool bInside = IsInside(P);
	if (bInside)
	{
		InsideTime += DeltaSeconds;
		OutsideTime = 0.0f;
		bEverEntered = true;
		if (InsideTime > KeeperGraceSeconds && Keeper && Keeper->GetState() == EKamraCreatureState::Dormant) { WakeKeeper(bHeartOpen); }
	}
	else
	{
		OutsideTime += DeltaSeconds;
		InsideTime = 0.0f;
		if (bWasInside && bHeartOpen && !bEscaped)
		{
			bEscaped = true;
			AKamraHUD::ShowMessageFor(Player, LOCTEXT("Escaped", "Behind you the shears stop, mid-cut. The rows are quiet. Whatever she wanted out there, she has it now."), 6.0f);
		}
		// He stays in his rows: once you are well out of them he goes back to wherever he waits.
		if (OutsideTime > 6.0f && Keeper && Keeper->GetState() != EKamraCreatureState::Dormant) { Keeper->Deactivate(); }
	}
	bWasInside = bInside;
}

// ================================================================ The builder

void KamraBuildHedgeMaze(const FKamraRuntimeBuilder& B)
{
	using namespace KamraMaze;
	const FKamraRuntimeKit& K = *B.Kit;
	UWorld* World = B.World;
	FRandomStream R(1979);

	// ---- Where it is. North of the estate hedge, east of the gate: Ward C (0, 12000) and the roof deck (-5700, 6000)
	// are off-map pockets at ground level, so the rings sit clear of both. The gate at X 2200 (KamraHotelWings,
	// section 12) opens onto an avenue that leads to the mouth; a staff gate at X 8500 is the second way home.
	const FVector2D C(8500.0f, 12100.0f);
	const FVector2D Gate(2200.0f, 4560.0f), StaffGate(8500.0f, 4560.0f);
	const float HedgeT = 120.0f, BoundaryT = 170.0f, MazeH = 540.0f, BoundaryH = 640.0f, LaneHalf = 230.0f;
	FKamraPolarMaze Plan;
	const float RMaze = Plan.OuterRadius();  // the last ring's outer hedge
	const float RowOut = RMaze + 650.0f;     // the outer row, between the rings and the boundary
	const float Rb = RowOut + BoundaryT * 0.5f;
	const float MouthAngle = Wrap(FMath::Atan2(Gate.Y - C.Y, Gate.X - C.X));
	const float StaffAngle = Wrap(FMath::Atan2(StaffGate.Y - C.Y, StaffGate.X - C.X));
	const FVector2D U(FMath::Cos(MouthAngle), FMath::Sin(MouthAngle));
	// Four ways out of the rings into the outer row (the first a little round from the mouth), two ways into the heart.
	const float ExitBase = MouthAngle + 0.2f;
	const TArray<float> ExitAngles = { ExitBase, ExitBase + HALF_PI, ExitBase + PI, ExitBase + 1.5f * PI };
	const TArray<float> HeartAngles = { MouthAngle + HALF_PI, MouthAngle - HALF_PI };
	// Three rooms behind doors in the boundary hedge, east, north and west (square to the world, so the kit's walls and
	// doors fit), each with a lock whose combination is somewhere deep in the rows.
	const TArray<float> RoomAngles = { 0.0f, HALF_PI, PI };
	const float RoomHalf = 300.0f, RoomDepth = 520.0f, RoomH = 320.0f;
	Plan.Generate(1979, 0.07f, ExitAngles, HeartAngles);

	UMaterialInterface* HedgeMat = K.Mat(TEXT("MI_Hedge")) ? K.Mat(TEXT("MI_Hedge")) : K.Mat(TEXT("MI_Fabric_ForestGreen"));
	UMaterialInterface* IronMat = K.Mat(TEXT("MI_Iron_Cast")) ? K.Mat(TEXT("MI_Iron_Cast")) : K.Mat(TEXT("MI_Iron"));
	UMaterialInterface* StoneMat = K.Mat(TEXT("MI_Stone_Grey"));
	UMaterialInterface* Snow = K.Mat(TEXT("MI_Snow"));
	UMaterialInterface* Gravel = K.Mat(TEXT("MI_Gravel")) ? K.Mat(TEXT("MI_Gravel")) : StoneMat;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKamraHedgeMaze* Maze = World->SpawnActor<AKamraHedgeMaze>(FVector::ZeroVector, FRotator::ZeroRotator, Always);
	if (!Maze || !Cube || !Sphere)
	{
		UE_LOG(LogKamra, Error, TEXT("Memory Walk: could not spawn the maze (actor %d, cube %d, sphere %d)."), Maze != nullptr, Cube != nullptr, Sphere != nullptr);
		return;
	}
	Maze->Centre = FVector(C.X, C.Y, 0.0f);
	Maze->BoundaryRadius = Rb + BoundaryT * 0.5f;
	Maze->FlakeMaterial = K.Mat(TEXT("MI_SnowFlake")) ? K.Mat(TEXT("MI_SnowFlake")) : K.Mat(TEXT("MI_Linen_Ivory"));
	Maze->Hedges->SetStaticMesh(Cube);
	Maze->Hedges->SetMaterial(0, HedgeMat);
	Maze->Tufts->SetStaticMesh(Sphere);
	Maze->Tufts->SetMaterial(0, HedgeMat);
	Maze->Iron->SetStaticMesh(Cube);
	Maze->Iron->SetMaterial(0, IronMat);
	Maze->Flames->SetStaticMesh(Sphere);
	Maze->Flames->SetMaterial(0, K.Mat(TEXT("MI_Candle_Flame")) ? K.Mat(TEXT("MI_Candle_Flame")) : K.Mat(TEXT("MI_Emissive_Bulb")));
	Maze->Stone->SetStaticMesh(Cube);
	Maze->Stone->SetMaterial(0, StoneMat);

	auto Polar = [&](float Rad, float Angle) { return C + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Rad; };
	auto Yaw = [](const FVector2D& D) { return FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)); };

	// ---- Hedges: every piece a clipped box with overgrowth along the top and bulging out of the faces.
	int32 Pieces = 0;
	auto Hedge = [&](const FVector2D& A, const FVector2D& Bp, float Thick, float BaseH)
	{
		const FVector2D D = Bp - A;
		const float L = D.Size();
		if (L < 1.0f) { return; }
		const FVector2D Dir = D / L, Side(-Dir.Y, Dir.X);
		const float H = BaseH + R.FRandRange(-30.0f, 45.0f);
		const FVector2D M = (A + Bp) * 0.5f;
		Maze->Hedges->AddInstance(FTransform(FRotator(0, Yaw(Dir), 0), FVector(M.X, M.Y, H * 0.5f), FVector((L + Thick) / 100.0f, Thick / 100.0f, H / 100.0f)));
		++Pieces;
		for (float T = R.FRandRange(40.0f, 160.0f); T < L; T += R.FRandRange(180.0f, 320.0f))
		{
			const FVector2D Q = A + Dir * T;
			Maze->Tufts->AddInstance(FTransform(FRotator(0, R.FRandRange(0.0f, 90.0f), 0), FVector(Q.X, Q.Y, H - 10.0f),
				FVector(R.FRandRange(1.3f, 2.1f), R.FRandRange(1.1f, 1.6f), R.FRandRange(0.6f, 1.0f))));
			if (R.FRand() < 0.35f)
			{
				const FVector2D F = Q + Side * (R.FRand() < 0.5f ? 1.0f : -1.0f) * (Thick * 0.5f - 12.0f);
				Maze->Tufts->AddInstance(FTransform(FRotator(0, Yaw(Dir), 0), FVector(F.X, F.Y, R.FRandRange(80.0f, H - 140.0f)),
					FVector(R.FRandRange(1.0f, 1.8f), 0.55f, R.FRandRange(1.2f, 2.2f))));
			}
		}
	};
	auto Arc = [&](float Rad, float From, float To, float Thick, float H)
	{
		const int32 N = FMath::Max(1, FMath::CeilToInt((To - From) * Rad / 600.0f));
		for (int32 I = 0; I < N; ++I) { Hedge(Polar(Rad, From + (To - From) * I / N), Polar(Rad, From + (To - From) * (I + 1) / N), Thick, H); }
	};
	// A walk between two hedges along a path, the corners mitred.
	auto Lane = [&](const TArray<FVector2D>& Path, float Half, float Thick, float H)
	{
		for (const float Sign : { 1.0f, -1.0f })
		{
			TArray<FVector2D> Edge;
			for (int32 I = 0; I < Path.Num(); ++I)
			{
				const FVector2D DPrev = (Path[FMath::Max(I, 1)] - Path[FMath::Max(I, 1) - 1]).GetSafeNormal();
				const FVector2D DNext = I < Path.Num() - 1 ? (Path[I + 1] - Path[I]).GetSafeNormal() : DPrev;
				const FVector2D NPrev(-DPrev.Y, DPrev.X), NNext(-DNext.Y, DNext.X);
				const FVector2D Miter = (NPrev + NNext).GetSafeNormal();
				const float Scale = 1.0f / FMath::Max(0.3f, FVector2D::DotProduct(Miter, NNext));
				Edge.Add(Path[I] + Miter * Sign * (Half + Thick * 0.5f) * Scale);
			}
			for (int32 I = 0; I + 1 < Edge.Num(); ++I)
			{
				const int32 N = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(Edge[I], Edge[I + 1]) / 600.0f));
				for (int32 J = 0; J < N; ++J) { Hedge(FMath::Lerp(Edge[I], Edge[I + 1], float(J) / N), FMath::Lerp(Edge[I], Edge[I + 1], float(J + 1) / N), Thick, H); }
			}
		}
	};

	// The rings.
	for (int32 Cell = 0; Cell < Plan.Num(); ++Cell)
	{
		const int32 Ring = Plan.RingOf(Cell);
		float A0, A1;
		Plan.Span(Cell, A0, A1);
		const float RIn = Plan.InnerRadius(Ring), ROut = RIn + Plan.RingWidth;
		if (!Plan.OpenIn[Cell]) { Hedge(Polar(RIn, A0), Polar(RIn, A1), HedgeT, MazeH); }
		if (!Plan.OpenCW[Cell]) { Hedge(Polar(RIn, A1), Polar(ROut, A1), HedgeT, MazeH); }
		if (Ring == Plan.Rings - 1 && !Plan.OpenOut[Cell]) { Hedge(Polar(ROut, A0), Polar(ROut, A1), HedgeT, MazeH); }
	}
	// The boundary round the outer row, open only to the avenue and the staff gate.
	{
		struct FGapA { float At, Half; };
		TArray<FGapA> Gaps = { { MouthAngle, LaneHalf / Rb }, { StaffAngle, LaneHalf / Rb } };
		for (const float RoomAngle : RoomAngles) { Gaps.Add({ RoomAngle, (RoomHalf + 20.0f) / Rb }); } // the rooms' stone fronts fill these
		Gaps.Sort([](const FGapA& A, const FGapA& Bg) { return A.At < Bg.At; });
		for (int32 I = 0; I < Gaps.Num(); ++I)
		{
			const FGapA& From = Gaps[I];
			const FGapA& To = Gaps[(I + 1) % Gaps.Num()];
			const float End = To.At - To.Half + (I + 1 == Gaps.Num() ? 2.0f * PI : 0.0f);
			Arc(Rb, From.At + From.Half, End, BoundaryT, BoundaryH);
		}
	}
	// The avenue from the labyrinth gate to the mouth (it ends square to the boundary), and the staff gate's short walk.
	const TArray<FVector2D> Avenue = { Gate, FVector2D(Gate.X, 5200.0f), C + U * (Rb + 600.0f), C + U * Rb };
	Lane(Avenue, LaneHalf, HedgeT, BoundaryH - 60.0f);
	Lane({ StaffGate, FVector2D(StaffGate.X, C.Y - Rb) }, LaneHalf, HedgeT, BoundaryH - 60.0f);
	// The staff gate's stone posts in the estate hedge, an iron leaf hanging open, and the sign.
	for (const float Side : { -1.0f, 1.0f })
	{
		Maze->Stone->AddInstance(FTransform(FRotator::ZeroRotator, FVector(StaffGate.X + Side * 330.0f, 4540.0f, 140.0f), FVector(2.0f, 0.8f, 2.8f)));
	}
	for (float D = 10.0f; D < 220.0f; D += 15.0f)
	{
		Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(StaffGate.X + 215.0f, 4520.0f - D, 125.0f), FVector(0.03f, 0.03f, 2.5f)));
	}
	if (AKamraInteractProp* Sign = World->SpawnActor<AKamraInteractProp>(FVector(StaffGate.X - 300.0f, 4490.0f, 160.0f), FRotator::ZeroRotator))
	{
		Sign->Volume->SetBoxExtent(FVector(60, 30, 60));
		Sign->Prompt = LOCTEXT("StaffPrompt", "Read the sign on the gatepost");
		Sign->NoiseRadius = 0.0f;
		Sign->Lines = { LOCTEXT("Staff0", "GROUNDS STAFF ONLY. Under it, in pencil, the same hand over and over: back way out of the Walk. Keep it shut."),
			LOCTEXT("Staff1", "The gate is not shut.") };
	}

	// ---- The ground: snow everywhere the estate's snow does not already lie (it reaches Y 6000 for X < 11000).
	for (float X = 1000.0f; X < C.X + Rb + 600.0f; X += 2000.0f)
	{
		for (float Y = 4600.0f; Y < C.Y + Rb + 600.0f; Y += 2000.0f)
		{
			const float Y0 = (X + 2000.0f <= 11000.0f) ? FMath::Max(Y, 6000.0f) : Y;
			if (Y0 >= Y + 2000.0f) { continue; }
			B.Box(FVector(X + 1000.0f, (Y0 + Y + 2000.0f) * 0.5f, -12.0f), FVector(2000.0f, Y + 2000.0f - Y0, 20.0f), Snow);
		}
	}
	B.Box(FVector(Avenue[0].X, 4880.0f, -1.0f), FVector(LaneHalf * 2.0f - 20.0f, 640.0f, 2.0f), Gravel);

	// ---- Torches: small flames on iron brackets, sparse. The only light out here.
	int32 TorchCount = 0;
	TArray<FVector2D> Lit;
	auto Torch = [&](const FVector2D& Wall, const FVector2D& Into, float Intensity = 5.0f)
	{
		const float Z = 205.0f;
		const FVector2D Cup = Wall + Into * 30.0f;
		Maze->Iron->AddInstance(FTransform(FRotator(0, Yaw(Into), 0), FVector((Wall + Into * 15.0f).X, (Wall + Into * 15.0f).Y, Z - 22.0f), FVector(0.32f, 0.04f, 0.04f)));
		Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Cup.X, Cup.Y, Z - 12.0f), FVector(0.1f, 0.1f, 0.12f)));
		Maze->Flames->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Cup.X, Cup.Y, Z + 6.0f), FVector(0.07f, 0.07f, 0.17f)));
		const FVector2D LightAt = Cup + Into * 10.0f;
		if (APointLight* Light = B.Light(FVector(LightAt.X, LightAt.Y, Z + 20.0f), Intensity, TorchColour, 650.0f))
		{
			Light->PointLightComponent->SetSourceRadius(3.0f);
			Maze->Torches.Add(Light);
		}
		Lit.Add(Wall);
		++TorchCount;
	};
	auto FarFromLight = [&](const FVector2D& P, float Min)
	{
		for (const FVector2D& L : Lit) { if (FVector2D::DistSquared(L, P) < Min * Min) { return false; } }
		return true;
	};
	// On a closed radial hedge in the cell (the face toward it).
	auto TorchInCell = [&](int32 Cell) -> bool
	{
		const int32 Ring = Plan.RingOf(Cell);
		float A0, A1;
		Plan.Span(Cell, A0, A1);
		const float RMid = Plan.InnerRadius(Ring) + Plan.RingWidth * 0.5f;
		const int32 Prev = Plan.Cell(Ring, Plan.SectorOf(Cell) - 1);
		if (!Plan.OpenCW[Cell])
		{
			const FVector2D Into(FMath::Sin(A1), -FMath::Cos(A1));
			Torch(Polar(RMid, A1) + Into * HedgeT * 0.5f, Into);
			return true;
		}
		if (!Plan.OpenCW[Prev])
		{
			const FVector2D Into(-FMath::Sin(A0), FMath::Cos(A0));
			Torch(Polar(RMid, A0) + Into * HedgeT * 0.5f, Into);
			return true;
		}
		return false;
	};
	// the exits first (a flame tells you there's a way out there), then the rows, sparse and uneven
	for (const float A : ExitAngles)
	{
		const int32 Cell = Plan.CellAtAngle(Plan.Rings - 1, A);
		TorchInCell(Cell);
		float A0, A1;
		Plan.Span(Cell, A0, A1);
		// an iron trellis arch over the way out (Voss's walk had them at every gate)
		for (const float Edge : { A0, A1 })
		{
			const FVector2D Post = Polar(RMaze, Edge);
			Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Post.X, Post.Y, 170.0f), FVector(0.1f, 0.1f, 3.4f)));
		}
		const FVector2D Mid = Polar(RMaze, (A0 + A1) * 0.5f);
		const FVector2D Tangent(-FMath::Sin((A0 + A1) * 0.5f), FMath::Cos((A0 + A1) * 0.5f));
		Maze->Iron->AddInstance(FTransform(FRotator(0, Yaw(Tangent), 0), FVector(Mid.X, Mid.Y, 345.0f), FVector(FVector2D::Distance(Polar(RMaze, A0), Polar(RMaze, A1)) / 100.0f, 0.1f, 0.1f)));
	}
	{
		TArray<int32> Order;
		for (int32 Cell = Plan.Sectors[0]; Cell < Plan.Num(); ++Cell) { Order.Add(Cell); }
		for (int32 I = Order.Num() - 1; I > 0; --I) { Order.Swap(I, R.RandRange(0, I)); }
		for (const int32 Cell : Order)
		{
			if (TorchCount >= 56) { break; }
			if (FarFromLight(C + Plan.Centre(Cell), 1700.0f)) { TorchInCell(Cell); }
		}
	}
	// the outer row: now and then a torch on the boundary hedge
	for (int32 I = 0; I < 14; ++I)
	{
		const float A = MouthAngle + 0.35f + I * (2.0f * PI / 14.0f) + R.FRandRange(-0.08f, 0.08f);
		const FVector2D Wall = Polar(Rb - BoundaryT * 0.5f, A);
		bool bOnRoom = false;
		for (const float RoomAngle : RoomAngles) { bOnRoom |= FMath::Abs(FMath::FindDeltaAngleRadians(A, RoomAngle)) < (RoomHalf + 150.0f) / Rb; }
		if (!bOnRoom && FarFromLight(Wall, 900.0f)) { Torch(Wall, -FVector2D(FMath::Cos(A), FMath::Sin(A)), 4.0f); }
	}
	// the avenue: three flames, one side then the other
	for (int32 I = 1; I <= 3; ++I)
	{
		const float T = I / 4.0f;
		const FVector2D On = FMath::Lerp(Avenue[1], Avenue[2], T);
		const FVector2D Dir = (Avenue[2] - Avenue[1]).GetSafeNormal();
		const FVector2D Side = FVector2D(-Dir.Y, Dir.X) * ((I % 2) ? 1.0f : -1.0f);
		Torch(On + Side * LaneHalf, -Side, 4.0f);
	}
	// the heart: four flames round the clearing
	for (int32 I = 0; I < 4; ++I)
	{
		const float A = MouthAngle + PI * 0.25f + I * HALF_PI;
		const float Step = 2.0f * PI / Plan.Sectors[0];
		const float Mid = (FMath::FloorToFloat(Wrap(A) / Step) + 0.5f) * Step;
		const FVector2D Wall = Polar(Plan.HeartRadius * FMath::Cos(Step * 0.5f) - HedgeT * 0.5f, Mid);
		Torch(Wall, -FVector2D(FMath::Cos(Mid), FMath::Sin(Mid)), 4.0f);
	}

	// ---- The heart: a room with no walls, standing in the snow. A rug, a desk with a lamp and the telephone ringing on
	// it, a chair, a hat stand, snow settling on all of it; and behind the chair, the little door in its stone frame.
	const FVector2D Across(-U.Y, U.X);
	auto SnowOn = [&](AStaticMeshActor* Actor, float Cover)
	{
		if (!Actor || !Actor->GetStaticMeshComponent()->GetStaticMesh()) { return; }
		const FBox Local = Actor->GetStaticMeshComponent()->GetStaticMesh()->GetBoundingBox();
		const FTransform T = Actor->GetActorTransform();
		const FVector Size = Local.GetSize() * T.GetScale3D().GetAbs();
		const FVector Top = T.TransformPosition(FVector(Local.GetCenter().X, Local.GetCenter().Y, Local.Max.Z));
		if (AStaticMeshActor* Cap = B.Box(Top + FVector(0, 0, 1.5f), FVector(Size.X * Cover, Size.Y * Cover, 3.0f), Snow, FRotator(0, T.Rotator().Yaw, 0)))
		{
			Cap->SetActorEnableCollision(false);
		}
	};
	auto TopOf = [](AActor* Actor, float Fallback) -> float { if (!Actor) { return Fallback; } FVector O, E; Actor->GetActorBounds(false, O, E); return O.Z + E.Z; };
	auto Flat = [&](const FVector2D& At, const FVector& Size, UMaterialInterface* Mat, float YawDeg, float Z)
	{
		if (AStaticMeshActor* Piece = B.Box(FVector(At.X, At.Y, Z), Size, Mat, FRotator(0, YawDeg, 0))) { Piece->SetActorEnableCollision(false); }
	};
	const float RoomYaw = Yaw(U);
	Flat(C, FVector(560.0f, 400.0f, 2.0f), K.Mat(TEXT("MI_Carpet_Burgundy")), RoomYaw + 90.0f, 1.0f);           // the rug
	for (int32 I = 0; I < 6; ++I)                                                                                 // snow drifting onto it
	{
		const FVector2D At = C + U * R.FRandRange(-260.0f, 260.0f) + Across * (R.FRand() < 0.5f ? -1.0f : 1.0f) * R.FRandRange(120.0f, 200.0f);
		Flat(At, FVector(R.FRandRange(60.0f, 160.0f), R.FRandRange(40.0f, 110.0f), 2.0f), Snow, R.FRandRange(0.0f, 180.0f), 2.2f);
	}
	// the desk (its front to the mouth side), the chair behind it
	const FVector2D DeskAt = C + U * 40.0f;
	AStaticMeshActor* Desk = nullptr;
	if (UStaticMesh* DeskMesh = K.Mesh(TEXT("SM_ManagerDesk"))) { Desk = B.Prop(DeskMesh, FVector(DeskAt.X, DeskAt.Y, 0), RoomYaw + 180.0f, true); }
	if (!Desk) { Desk = B.Box(FVector(DeskAt.X, DeskAt.Y, 38.0f), FVector(80.0f, 160.0f, 76.0f), K.Mat(TEXT("MI_Wood_WalnutDark")), FRotator(0, RoomYaw, 0)); }
	SnowOn(Desk, 0.55f);
	const float DeskTop = TopOf(Desk, 76.0f);
	if (UStaticMesh* ChairMesh = K.Mesh(TEXT("SM_ReadingChair_Wingback")))
	{
		const FVector2D ChairAt = C - U * 90.0f + Across * 25.0f;
		SnowOn(B.Prop(ChairMesh, FVector(ChairAt.X, ChairAt.Y, 0), RoomYaw - 12.0f, true), 0.7f);
	}
	// the telephone, ringing
	{
		const FVector2D PhoneAt = DeskAt + Across * 45.0f;
		if (AKamraMazePhone* Phone = World->SpawnActor<AKamraMazePhone>(FVector(PhoneAt.X, PhoneAt.Y, DeskTop + 12.0f), FRotator(0, RoomYaw + 180.0f, 0), Always))
		{
			UStaticMesh* PhoneMesh = K.Mesh(TEXT("SM_RotaryPhone"));
			Phone->Mesh->SetStaticMesh(PhoneMesh ? PhoneMesh : Cube);
			Phone->Mesh->SetRelativeLocation(FVector(0, 0, -12.0f));
			if (!PhoneMesh)
			{
				Phone->Mesh->SetRelativeScale3D(FVector(0.22f, 0.18f, 0.1f));
				Phone->Mesh->SetMaterial(0, K.Mat(TEXT("MI_Bakelite_Oxblood")) ? K.Mat(TEXT("MI_Bakelite_Oxblood")) : K.Mat(TEXT("MI_Plastic_Black")));
			}
			Phone->BellSound = K.Sound(TEXT("SFX_Desk_Bell"));
		}
	}
	// the desk lamp: brass, an ivory shade, the one steady light (it flickers like the torches)
	{
		const FVector2D LampAt = DeskAt - Across * 50.0f;
		Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(LampAt.X, LampAt.Y, DeskTop + 20.0f), FVector(0.03f, 0.03f, 0.4f)));
		if (AStaticMeshActor* Shade = B.Box(FVector(LampAt.X, LampAt.Y, DeskTop + 44.0f), FVector(26.0f, 26.0f, 20.0f), K.Mat(TEXT("MI_Lampshade_Ivory")))) { Shade->SetActorEnableCollision(false); }
		if (APointLight* Lamp = B.Light(FVector(LampAt.X, LampAt.Y, DeskTop + 34.0f), 3.0f, CandleColour, 520.0f)) { Maze->Torches.Add(Lamp); }
	}
	// a hat stand, a hat still on it
	{
		const FVector2D StandAt = C + Across * 230.0f - U * 120.0f;
		Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(StandAt.X, StandAt.Y, 90.0f), FVector(0.05f, 0.05f, 1.8f)));
		for (int32 Leg = 0; Leg < 3; ++Leg)
		{
			Maze->Iron->AddInstance(FTransform(FRotator(0, Leg * 120.0f, 0), FVector(StandAt.X, StandAt.Y, 2.0f), FVector(0.6f, 0.04f, 0.04f)));
			Maze->Iron->AddInstance(FTransform(FRotator(35.0f, Leg * 120.0f + 60.0f, 0), FVector(StandAt.X, StandAt.Y, 172.0f), FVector(0.3f, 0.03f, 0.03f)));
		}
		Flat(StandAt, FVector(34.0f, 34.0f, 12.0f), K.Mat(TEXT("MI_Fabric_Black")), 0.0f, 186.0f);
		Flat(StandAt, FVector(30.0f, 30.0f, 3.0f), Snow, 0.0f, 193.0f);
	}
	{
		const FVector2D DoorAt = C - U * 330.0f;
		const float DoorYaw = Yaw(U);
		// frame: two posts and a lintel round a black opening (nothing behind it, from this side)
		for (const float Side : { -1.0f, 1.0f })
		{
			const FVector2D Post = DoorAt + Across * Side * 54.0f;
			Maze->Stone->AddInstance(FTransform(FRotator(0, DoorYaw, 0), FVector(Post.X, Post.Y, 75.0f), FVector(0.5f, 0.32f, 1.5f)));
		}
		Maze->Stone->AddInstance(FTransform(FRotator(0, DoorYaw, 0), FVector(DoorAt.X, DoorAt.Y, 138.0f), FVector(0.5f, 1.4f, 0.24f)));
		Flat(DoorAt, FVector(48.0f, 136.0f, 3.0f), Snow, DoorYaw, 151.5f);
		const FVector2D Back = DoorAt - U * 20.0f;
		Maze->Stone->AddInstance(FTransform(FRotator(0, DoorYaw, 0), FVector(Back.X, Back.Y, 63.0f), FVector(0.1f, 0.8f, 1.26f)));
		if (AKamraMazeHeartDoor* Door = World->SpawnActor<AKamraMazeHeartDoor>(FVector(DoorAt.X, DoorAt.Y, 0.0f), FRotator(0, DoorYaw, 0), Always))
		{
			Door->Leaf->SetStaticMesh(Cube);
			Door->Leaf->SetMaterial(0, K.Mat(TEXT("MI_Wood_WalnutDark")));
			Door->Maze = Maze;
		}
		// the bolt's iron staple on the frame, on your side, at a child's height
		const FVector2D Staple = DoorAt + U * 30.0f + Across * 46.0f;
		Maze->Iron->AddInstance(FTransform(FRotator(0, DoorYaw, 0), FVector(Staple.X, Staple.Y, 70.0f), FVector(0.05f, 0.16f, 0.05f)));
	}
	B.Ambient(K.Sound(TEXT("SFX_Whispers_Loop")), FVector(C.X, C.Y, 150.0f), 400.0f, 1200.0f, 0.3f, true);
	// one stone figure at the edge of the clearing, its back to you whichever way you come in
	if (UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")))
	{
		const FVector2D At = C + Across * 640.0f + U * 200.0f;
		if (AKamraWatcher* Statue = World->SpawnActor<AKamraWatcher>(FVector(At.X, At.Y, 0), FRotator::ZeroRotator, Always))
		{
			Statue->MeshYaw = -90.0f;
			Statue->SetMesh(Figure, StoneMat);
			Statue->Home = FBox(FVector(At.X - 1, At.Y - 1, 0), FVector(At.X + 1, At.Y + 1, 0));
		}
	}

	// ---- The mission: four of Charlotte's things. The mitten is out in the farthest dead end of one quarter; the other
	// three are locked in the rooms off the outer row, and each lock's numbers are on a brass plate deep in another quarter.
	const int32 HeartDoorway = Plan.CellAtAngle(0, HeartAngles[0]);
	const TArray<int32> Dist = Plan.Distances(HeartDoorway);
	TArray<int32> DeadEnds;
	for (int32 Cell = 0; Cell < Plan.Num(); ++Cell)
	{
		if (Plan.Open(Cell).Num() == 1 && !(Plan.RingOf(Cell) == Plan.Rings - 1 && Plan.OpenOut[Cell]) && !(Plan.RingOf(Cell) == 0 && Plan.OpenIn[Cell])) { DeadEnds.Add(Cell); }
	}
	TSet<int32> Used;
	auto FarthestIn = [&](int32 Quarter) -> int32
	{
		int32 Best = INDEX_NONE, BestD = -1;
		for (const int32 Cell : DeadEnds)
		{
			const float A = Wrap(FMath::Atan2(Plan.Centre(Cell).Y, Plan.Centre(Cell).X) - MouthAngle);
			if (FMath::FloorToInt(A / HALF_PI) != Quarter || Plan.RingOf(Cell) < 5 || Used.Contains(Cell)) { continue; }
			if (Dist[Cell] > BestD) { BestD = Dist[Cell]; Best = Cell; }
		}
		if (Best != INDEX_NONE) { Used.Add(Best); }
		return Best;
	};
	auto Candle = [&](const FVector2D& At, float Z, float Intensity) -> APointLight*
	{
		Maze->Iron->AddInstance(FTransform(FRotator::ZeroRotator, FVector(At.X, At.Y, Z + 4.0f), FVector(0.05f, 0.05f, 0.1f)));
		Maze->Flames->AddInstance(FTransform(FRotator::ZeroRotator, FVector(At.X, At.Y, Z + 14.0f), FVector(0.03f, 0.03f, 0.07f)));
		return B.Light(FVector(At.X, At.Y, Z + 30.0f), Intensity, CandleColour, 380.0f);
	};
	struct FKeepDef { const TCHAR* Mesh; const TCHAR* Mat; FVector Scale; FText Prompt; FText Line; };
	const FKeepDef Defs[] = {
		{ nullptr, TEXT("MI_Fabric_Burgundy"), FVector(0.14f, 0.05f, 0.2f), LOCTEXT("MitP", "Take the red mitten"),
			LOCTEXT("MitL", "A child's red mitten, frozen stiff, laid out on the bench as if someone meant to come back for it. It's the pair to the one in the Winter Garden.") },
		{ TEXT("SM_Toy_SpinningTop"), nullptr, FVector(1.0f), LOCTEXT("TopP", "Take the spinning top"),
			LOCTEXT("TopL", "A wooden spinning top, the paint worn off where small fingers held it. C.M. is scratched into the side, carefully, in capitals.") },
		{ TEXT("SM_Toy_MusicBox"), nullptr, FVector(1.0f), LOCTEXT("BoxP", "Take the music box"),
			LOCTEXT("BoxL", "A little tin music box. When you lift it, it plays four notes, slowly, and stops, as if someone put a finger on the comb.") },
		{ TEXT("SM_Toy_Block"), nullptr, FVector(1.0f), LOCTEXT("BlkP", "Take the wooden block"),
			LOCTEXT("BlkL", "A child's building block. Every face has the same letter painted on it, over and over: C.") } };
	auto MakeKeepsake = [&](const FKeepDef& Def, const FVector& At, float YawDeg, AKamraPuzzle* Lock) -> AKamraMazeKeepsake*
	{
		AKamraMazeKeepsake* Keep = World->SpawnActor<AKamraMazeKeepsake>(At, FRotator(0, YawDeg, 0), Always);
		if (!Keep) { return nullptr; }
		UStaticMesh* Mesh = Def.Mesh ? K.Mesh(Def.Mesh) : nullptr;
		Keep->Mesh->SetStaticMesh(Mesh ? Mesh : Cube);
		Keep->Mesh->SetRelativeLocation(FVector(0, 0, -12.0f));
		Keep->Mesh->SetRelativeScale3D(Mesh ? Def.Scale : (Def.Mesh ? FVector(0.12f) : Def.Scale));
		if (Def.Mat) { Keep->Mesh->SetMaterial(0, K.Mat(Def.Mat)); }
		Keep->Prompt = Def.Prompt;
		Keep->Line = Def.Line;
		Keep->Maze = Maze;
		Keep->Lock = Lock;
		Maze->Keepsakes.Add(Keep);
		return Keep;
	};
	// the mitten, on a bench at the far end of the quarter past the mouth
	if (const int32 MitCell = FarthestIn(0); MitCell != INDEX_NONE)
	{
		const FVector2D At = C + Plan.Centre(MitCell);
		const FVector2D In = -Plan.Centre(MitCell).GetSafeNormal();
		float Top = 75.0f;
		if (UStaticMesh* Bench = K.Mesh(TEXT("SM_Bench_Iron"))) { SnowOn(B.Prop(Bench, FVector(At.X, At.Y, 0), Yaw(In), true), 0.6f); Top = 48.0f; }
		if (AKamraMazeKeepsake* Keep = MakeKeepsake(Defs[0], FVector(At.X, At.Y, Top + 15.0f), Yaw(In), nullptr))
		{
			Keep->Candle = Candle(At + FVector2D(-In.Y, In.X) * 30.0f, Top, 1.6f);
		}
	}
	// the rooms: east the visiting room, north the quiet room, west the music room
	struct FRoomDef { const TCHAR* Id; FText Title; FText Intro; FText Solved; FText Plate; int32 Code[3]; const TCHAR* Cabinet; int32 Keep; };
	const FRoomDef Rooms[] = {
		{ TEXT("MazeVisiting"), LOCTEXT("RVisT", "The visiting room cabinet"),
			LOCTEXT("RVisI", "A steel cabinet, VISITING ROOM stencilled on the door. A three-wheel lock. Inside, something small slides about when you rock it."),
			LOCTEXT("RVisS", "The lock drops open. On the shelf inside, by itself: a child's wooden block."),
			LOCTEXT("RVisP", "A brass plate screwed to a stone post, half under the snow: VISITING ROOM - CABINET 5 0 8. Scratched under it: she only ever had the one visitor."),
			{ 5, 0, 8 }, TEXT("SM_FilingCabinet"), 3 },
		{ TEXT("MazeQuiet"), LOCTEXT("RQuiT", "The quiet room locker"),
			LOCTEXT("RQuiI", "A tall staff locker, PATIENTS' PROPERTY on a card in the slot. A three-wheel lock, cold enough to burn."),
			LOCTEXT("RQuiS", "The locker swings open. One thing in it, on the top shelf, where a child couldn't reach: a spinning top."),
			LOCTEXT("RQuiP", "A brass plate on a stone post: QUIET ROOM - LOCKER 2 6 4. Patients' toys to be kept locked away during treatment. E.V."),
			{ 2, 6, 4 }, TEXT("SM_Locker_Staff"), 1 },
		{ TEXT("MazeMusic"), LOCTEXT("RMusT", "The music room cabinet"),
			LOCTEXT("RMusI", "A glass-fronted cabinet, frosted from the inside. You can just make out the shape of a little box. A three-wheel lock."),
			LOCTEXT("RMusS", "The lock gives. The frost on the glass has been wiped away from the inside, a small hand's width. A music box sits on the shelf."),
			LOCTEXT("RMusP", "A brass plate on a stone post: MUSIC ROOM - CABINET 7 3 9. Music at the discretion of the nurse."),
			{ 7, 3, 9 }, TEXT("SM_ToyShelf"), 2 } };
	UMaterialInterface* RoomWall = StoneMat;
	for (int32 RoomIndex = 0; RoomIndex < RoomAngles.Num(); ++RoomIndex)
	{
		const FRoomDef& Def = Rooms[RoomIndex];
		const float A = RoomAngles[RoomIndex];
		const FVector2D D(FMath::RoundToFloat(FMath::Cos(A)), FMath::RoundToFloat(FMath::Sin(A)));
		const FVector2D Side(-D.Y, D.X);
		const FVector2D Front = C + D * Rb, Back = Front + D * RoomDepth, Mid = (Front + Back) * 0.5f;
		const bool bAlongY = FMath::Abs(D.X) > 0.5f; // the front and back walls run along Y
		const FVector2D Ext(FMath::Abs(D.X) * RoomDepth * 0.5f + FMath::Abs(Side.X) * RoomHalf, FMath::Abs(D.Y) * RoomDepth * 0.5f + FMath::Abs(Side.Y) * RoomHalf);
		B.FloorAndCeiling(Mid - Ext, Mid + Ext, RoomH, K.Mat(TEXT("MI_Wood_WalnutDark")), K.Mat(TEXT("MI_Plaster_Cream")));
		const float DoorAlong = bAlongY ? Front.Y : Front.X;
		const TArray<FKamraRuntimeBuilder::FGap> DoorGap = { { DoorAlong, FKamraRuntimeBuilder::DoorGapWidth, FKamraRuntimeBuilder::DoorGapHeight } };
		if (bAlongY)
		{
			B.Wall(true, Front.X, Mid.Y - RoomHalf, Mid.Y + RoomHalf, RoomH, DoorGap, RoomWall);
			B.Wall(true, Back.X, Mid.Y - RoomHalf, Mid.Y + RoomHalf, RoomH, {}, RoomWall);
			B.Wall(false, Mid.Y - RoomHalf, FMath::Min(Front.X, Back.X), FMath::Max(Front.X, Back.X), RoomH, {}, RoomWall);
			B.Wall(false, Mid.Y + RoomHalf, FMath::Min(Front.X, Back.X), FMath::Max(Front.X, Back.X), RoomH, {}, RoomWall);
			B.Door(true, Front.X, Front.Y);
		}
		else
		{
			B.Wall(false, Front.Y, Mid.X - RoomHalf, Mid.X + RoomHalf, RoomH, DoorGap, RoomWall);
			B.Wall(false, Back.Y, Mid.X - RoomHalf, Mid.X + RoomHalf, RoomH, {}, RoomWall);
			B.Wall(true, Mid.X - RoomHalf, FMath::Min(Front.Y, Back.Y), FMath::Max(Front.Y, Back.Y), RoomH, {}, RoomWall);
			B.Wall(true, Mid.X + RoomHalf, FMath::Min(Front.Y, Back.Y), FMath::Max(Front.Y, Back.Y), RoomH, {}, RoomWall);
			B.Door(false, Front.Y, Front.X);
		}
		// hedge over the stone front, so the boundary keeps its height
		Maze->Hedges->AddInstance(FTransform(FRotator(0, Yaw(Side), 0), FVector(Front.X, Front.Y, (RoomH + BoundaryH) * 0.5f),
			FVector((2.0f * RoomHalf + 80.0f) / 100.0f, BoundaryT / 100.0f, (BoundaryH - RoomH) / 100.0f)));
		Torch(Front - D * 12.0f + Side * 190.0f, -D, 4.0f);   // a flame by the door, outside
		Torch(Back - D * 12.0f + Side * 200.0f, -D, 3.0f);    // and one inside
		// the lock
		const FVector2D BackIn = Back - D * 12.0f;
		AStaticMeshActor* Cabinet = nullptr;
		if (UStaticMesh* CabMesh = K.Mesh(Def.Cabinet)) { Cabinet = B.Prop(CabMesh, FVector(BackIn.X, BackIn.Y, 0), Yaw(-D)); }
		if (!Cabinet) { Cabinet = B.Box(FVector((BackIn - D * 25.0f).X, (BackIn - D * 25.0f).Y, 90.0f), FVector(50.0f, 90.0f, 180.0f), K.Mat(TEXT("MI_Steel_Brushed")), FRotator(0, Yaw(D), 0)); }
		AKamraPuzzle* Lock = nullptr;
		const FVector2D LockAt = BackIn - D * 40.0f;
		if ((Lock = World->SpawnActor<AKamraPuzzle>(FVector(LockAt.X, LockAt.Y, 100.0f), FRotator(0, Yaw(-D), 0), Always)) != nullptr)
		{
			Lock->Kind = EKamraPuzzleKind::Dials;
			Lock->PuzzleId = Def.Id;
			Lock->Title = Def.Title;
			Lock->Prompt = LOCTEXT("RoomLockPrompt", "Try the lock");
			Lock->Intro = Def.Intro;
			Lock->SolvedText = Def.Solved;
			Lock->WrongText = LOCTEXT("RoomLockWrong", "The shackle doesn't move. Somewhere out in the rows, something heard that.");
			Lock->ActionLabel = LOCTEXT("RoomLockPull", "Pull the shackle");
			Lock->DialLabels = { LOCTEXT("Wheel1", "First wheel"), LOCTEXT("Wheel2", "Second wheel"), LOCTEXT("Wheel3", "Third wheel") };
			Lock->DialMax = { 9, 9, 9 };
			Lock->Solution = { Def.Code[0], Def.Code[1], Def.Code[2] };
			Lock->Volume->SetBoxExtent(FVector(30.0f, 60.0f, 90.0f));
		}
		const FVector2D KeepAt = BackIn - D * 80.0f;
		MakeKeepsake(Defs[Def.Keep], FVector(KeepAt.X, KeepAt.Y, 95.0f), Yaw(-D), Lock);
		// each room its own furniture, and something wrong in it
		auto Put = [&](const TCHAR* Name, const FVector2D& At, float YawDeg) -> AStaticMeshActor*
		{
			UStaticMesh* Mesh = K.Mesh(Name);
			return Mesh ? B.Prop(Mesh, FVector(At.X, At.Y, 0), YawDeg, true) : nullptr;
		};
		if (RoomIndex == 0)
		{
			// two chairs face to face across a card table; one of them is pulled out, still warm
			Put(TEXT("SM_CardTable"), Mid, Yaw(D));
			Put(TEXT("SM_DiningChair"), Mid + Side * 90.0f, Yaw(-Side));
			Put(TEXT("SM_DiningChair"), Mid - Side * 120.0f, Yaw(Side) + 25.0f);
		}
		else if (RoomIndex == 1)
		{
			// a bed, a wardrobe you can hide in, and a nurse in the corner, facing the wall
			Put(TEXT("SM_GuestBed"), Mid + Side * (RoomHalf - 110.0f), Yaw(-Side));
			const FVector2D WardAt = Mid - Side * (RoomHalf - 12.0f) - D * 60.0f;
			B.WardrobeHide(FVector(WardAt.X, WardAt.Y, 0), Yaw(Side));
			if (UStaticMesh* NurseMesh = K.Mesh(TEXT("SM_Nurse")))
			{
				const FVector2D NurseAt = Front + D * 70.0f + Side * (RoomHalf - 60.0f);
				if (AKamraWatcher* Nurse = World->SpawnActor<AKamraWatcher>(FVector(NurseAt.X, NurseAt.Y, 0), FRotator(0, Yaw(Side), 0), Always))
				{
					Nurse->MeshYaw = -90.0f;
					Nurse->SetMesh(NurseMesh, nullptr);
					Nurse->Home = FBox(FVector(NurseAt.X - 1, NurseAt.Y - 1, 0), FVector(NurseAt.X + 1, NurseAt.Y + 1, 0));
				}
			}
		}
		else
		{
			// a wing chair turned to the corner, a side table, a clock stopped on the wall
			Put(TEXT("SM_ReadingChair_Wingback"), Mid + Side * 160.0f + D * 80.0f, Yaw(Side + D) + 180.0f);
			Put(TEXT("SM_SideTable_Round"), Mid + Side * 200.0f - D * 40.0f, 0.0f);
			if (UStaticMesh* Clock = K.Mesh(TEXT("SM_WallClock")))
			{
				const FVector2D On = Mid - Side * (RoomHalf - 12.0f);
				B.Prop(Clock, FVector(On.X, On.Y, 190.0f), Yaw(Side), true);
			}
		}
		// the plate with this lock's numbers: deep in a quarter of its own
		if (const int32 PlateCell = FarthestIn(RoomIndex + 1); PlateCell != INDEX_NONE)
		{
			const FVector2D At = C + Plan.Centre(PlateCell);
			Maze->Stone->AddInstance(FTransform(FRotator(0, Yaw(-Plan.Centre(PlateCell)), 0), FVector(At.X, At.Y, 55.0f), FVector(0.3f, 0.3f, 1.1f)));
			if (AStaticMeshActor* Brass = B.Box(FVector(At.X, At.Y, 112.0f), FVector(26.0f, 26.0f, 3.0f), K.Mat(TEXT("MI_Brass")))) { Brass->SetActorEnableCollision(false); }
			if (AKamraInteractProp* Plate = World->SpawnActor<AKamraInteractProp>(FVector(At.X, At.Y, 110.0f), FRotator::ZeroRotator, Always))
			{
				Plate->Volume->SetBoxExtent(FVector(30.0f, 30.0f, 40.0f));
				Plate->Prompt = LOCTEXT("PlatePrompt", "Brush the snow off the plate");
				Plate->NoiseRadius = 0.0f;
				Plate->Lines = { Def.Plate };
			}
			Candle(At + FVector2D(25.0f, 25.0f), 110.0f, 1.2f);
		}
	}

	// ---- Things round corners: figures waiting in the dead ends (and just past the turns) to run at you.
	static const TCHAR* LurkMeshes[] = { TEXT("SM_Nurse"), TEXT("SM_HollowGuest_A"), TEXT("SM_Nurse"), TEXT("SM_Familiar"), TEXT("SM_HollowGuest_B") };
	TArray<int32> Spots = DeadEnds;
	for (int32 Cell = Plan.Sectors[0]; Cell < Plan.Num(); ++Cell)
	{
		// a turn: one way round the ring, one way in or out - wait just past it
		const TArray<int32> Ways = Plan.Open(Cell);
		if (Ways.Num() == 2 && (Plan.RingOf(Ways[0]) == Plan.RingOf(Cell)) != (Plan.RingOf(Ways[1]) == Plan.RingOf(Cell)) && R.FRand() < 0.5f)
		{
			Spots.Add(Plan.RingOf(Ways[0]) == Plan.RingOf(Cell) ? Ways[0] : Ways[1]);
		}
	}
	for (int32 I = Spots.Num() - 1; I > 0; --I) { Spots.Swap(I, R.RandRange(0, I)); }
	TArray<FVector2D> Waiting;
	int32 Statues = 0;
	for (const int32 Cell : Spots)
	{
		if (Used.Contains(Cell) || Plan.RingOf(Cell) == 0) { continue; }
		const FVector2D At = C + Plan.Centre(Cell);
		bool bClear = true;
		for (const FVector2D& W : Waiting) { if (FVector2D::DistSquared(W, At) < FMath::Square(1600.0f)) { bClear = false; break; } }
		if (!bClear) { continue; }
		if (Maze->Lurkers.Num() < 30)
		{
			UStaticMesh* Body = nullptr;
			for (int32 Try = 0; Try < 5 && !Body; ++Try) { Body = K.Mesh(LurkMeshes[(Maze->Lurkers.Num() + Try) % (int32)UE_ARRAY_COUNT(LurkMeshes)]); }
			if (!Body) { continue; }
			if (AKamraMazeLurker* Lurker = World->SpawnActor<AKamraMazeLurker>(FVector(At.X, At.Y, 60.0f), FRotator::ZeroRotator, Always))
			{
				Lurker->BodyMesh = Body;
				Maze->Lurkers.Add(Lurker);
				Waiting.Add(At);
				Used.Add(Cell);
			}
		}
		else if (Statues < 10 && Plan.Open(Cell).Num() == 1)
		{
			// and stone figures that are not quite where they were
			if (UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")))
			{
				if (AKamraWatcher* Statue = World->SpawnActor<AKamraWatcher>(FVector(At.X, At.Y, 0), FRotator(0, R.FRandRange(0, 360), 0), Always))
				{
					Statue->MeshYaw = -90.0f;
					Statue->SetMesh(Figure, StoneMat);
					Statue->Home = FBox(FVector(At.X - 1, At.Y - 1, 0), FVector(At.X + 1, At.Y + 1, 0));
					Waiting.Add(At);
					Used.Add(Cell);
					++Statues;
				}
			}
		}
	}

	// ---- Weird things: furniture out in the rows where it has no business being, snow settling on it.
	{
		TArray<int32> Free;
		for (const int32 Cell : DeadEnds) { if (!Used.Contains(Cell) && Plan.RingOf(Cell) > 0) { Free.Add(Cell); } }
		for (int32 I = Free.Num() - 1; I > 0; --I) { Free.Swap(I, R.RandRange(0, I)); }
		int32 Odd = 0;
		for (const int32 Cell : Free)
		{
			if (Odd >= 16) { break; }
			const FVector2D At = C + Plan.Centre(Cell);
			bool bClear = true;
			for (const FVector2D& W : Waiting) { if (FVector2D::DistSquared(W, At) < FMath::Square(1200.0f)) { bClear = false; break; } }
			if (!bClear) { continue; }
			const TArray<int32> Ways = Plan.Open(Cell);
			const FVector2D Out = Ways.Num() > 0 ? (Plan.Centre(Ways[0]) - Plan.Centre(Cell)).GetSafeNormal() : FVector2D(1, 0);
			const FVector2D Wall = At - Out * 150.0f;
			AStaticMeshActor* Thing = nullptr;
			switch (Odd % 6)
			{
			case 0: // a dining chair, its back to you, facing the hedge
				if (UStaticMesh* M = K.Mesh(TEXT("SM_DiningChair"))) { Thing = B.Prop(M, FVector(At.X, At.Y, 0) - FVector(Out * 60.0f, 0), Yaw(-Out), true); }
				break;
			case 1: // a wardrobe at the end of a row; you can get inside it
				B.WardrobeHide(FVector(Wall.X, Wall.Y, 0), Yaw(Out));
				break;
			case 2: // a luggage cart, still loaded with nothing
				if (UStaticMesh* M = K.Mesh(TEXT("SM_LuggageCart"))) { Thing = B.Prop(M, FVector(At.X, At.Y, 0), Yaw(Out) + R.FRandRange(-30.0f, 30.0f), true); }
				break;
			case 3: // an empty cot
				if (UStaticMesh* M = K.Mesh(TEXT("SM_Crib"))) { Thing = B.Prop(M, FVector(At.X, At.Y, 0), Yaw(Out), true); }
				break;
			case 4: // a picture hung on the hedge
				if (UStaticMesh* M = K.Mesh(TEXT("SM_PictureFrame"))) { B.Prop(M, FVector(Wall.X, Wall.Y, 150.0f), Yaw(Out)); }
				break;
			default: // a clock hung on the hedge, stopped
				if (UStaticMesh* M = K.Mesh(TEXT("SM_WallClock"))) { B.Prop(M, FVector(Wall.X, Wall.Y, 170.0f), Yaw(Out)); }
				break;
			}
			SnowOn(Thing, 0.6f);
			Waiting.Add(At);
			Used.Add(Cell);
			++Odd;
		}
	}

	// ---- The Groundskeeper: his own paths through the rows (cells, doorways, the outer row).
	FKamraWaypointGraph Graph;
	TArray<int32> Node;
	Node.SetNum(Plan.Num());
	for (int32 Cell = 0; Cell < Plan.Num(); ++Cell)
	{
		const FVector2D At = C + Plan.Centre(Cell);
		Node[Cell] = Graph.Add(FVector(At.X, At.Y, 0.0f), TEXT("MemoryWalk"));
	}
	const int32 HeartNode = Graph.Add(FVector(C.X, C.Y, 0.0f) + FVector(FVector2D(-U.Y, U.X) * 200.0f, 0.0f), TEXT("MemoryWalkHeart"));
	for (int32 Cell = 0; Cell < Plan.Num(); ++Cell)
	{
		const int32 Ring = Plan.RingOf(Cell);
		if (Plan.OpenCW[Cell]) { Graph.Link(Node[Cell], Node[Plan.Cell(Ring, Plan.SectorOf(Cell) + 1)]); }
		if (!Plan.OpenIn[Cell]) { continue; }
		if (Ring == 0) { Graph.Link(Node[Cell], HeartNode); continue; }
		const int32 Parent = Plan.Parent(Cell);
		if (Plan.Sectors[Ring] == Plan.Sectors[Ring - 1]) { Graph.Link(Node[Cell], Node[Parent]); continue; }
		// a doorway node where the row splits, so he never cuts a corner through a hedge
		float A0, A1;
		Plan.Span(Cell, A0, A1);
		const FVector2D Door = Polar(Plan.InnerRadius(Ring), (A0 + A1) * 0.5f);
		const int32 DoorNode = Graph.Add(FVector(Door.X, Door.Y, 0.0f), TEXT("MemoryWalk"));
		Graph.Link(Node[Parent], DoorNode);
		Graph.Link(DoorNode, Node[Cell]);
	}
	// the outer row: a ring of points, with one at each way out
	{
		const float RowMid = (RMaze + RowOut) * 0.5f - 20.0f;
		TArray<float> Angles;
		for (int32 I = 0; I < 72; ++I) { Angles.Add(I * 2.0f * PI / 72.0f); }
		TMap<int32, int32> ExitCells; // angle index -> exit cell
		for (const float A : ExitAngles)
		{
			const int32 Cell = Plan.CellAtAngle(Plan.Rings - 1, A);
			float A0, A1;
			Plan.Span(Cell, A0, A1);
			ExitCells.Add(Angles.Add((A0 + A1) * 0.5f), Cell);
		}
		TArray<int32> Order;
		for (int32 I = 0; I < Angles.Num(); ++I) { Order.Add(I); }
		Order.Sort([&Angles](int32 A, int32 Bi) { return Angles[A] < Angles[Bi]; });
		TArray<int32> RowNodes;
		for (const int32 I : Order)
		{
			const FVector2D At = Polar(RowMid, Angles[I]);
			const int32 N = Graph.Add(FVector(At.X, At.Y, 0.0f), TEXT("MemoryWalkRow"));
			RowNodes.Add(N);
			if (const int32* Cell = ExitCells.Find(I)) { Graph.Link(N, Node[*Cell]); }
			Maze->KeeperStarts.Add(FVector(At.X, At.Y, 0.0f));
		}
		for (int32 I = 0; I < RowNodes.Num(); ++I) { Graph.Link(RowNodes[I], RowNodes[(I + 1) % RowNodes.Num()]); }
		// he comes out on the far side of the walk, not by the gates
		Maze->KeeperStarts.RemoveAll([&](const FVector& P) { return FVector2D::Distance(FVector2D(P), C + U * RowMid) < 5000.0f || FVector2D::Distance(FVector2D(P), Polar(RowMid, StaffAngle)) < 3000.0f; });
	}
	const FVector KeeperHome = Maze->KeeperStarts.Num() > 0 ? Maze->KeeperStarts[0] : FVector(Polar(RowOut - 300.0f, MouthAngle + PI), 0.0f);
	if (AKamraShear* Keeper = World->SpawnActor<AKamraShear>(KeeperHome + FVector(0, 0, 120.0f), FRotator::ZeroRotator, Always))
	{
		Keeper->Graph = Graph;
		Keeper->ChaseSpeed = 600.0f;      // a burst you can just outrun at a sprint
		Keeper->SightRange = 1800.0f;     // the rows are long, and he is tall
		Keeper->HearingSensitivity = 1.2f;
		Keeper->LoseSightSeconds = 4.0f;
		Maze->Keeper = Keeper;
	}

	// ---- The storm, and the start of the walk.
	for (int32 I = 0; I < 5; ++I)
	{
		const FVector2D At = I == 0 ? C : Polar(4500.0f, MouthAngle + I * HALF_PI);
		B.Ambient(K.Sound(TEXT("SFX_Blizzard_Exterior_Loop")), FVector(At.X, At.Y, 300.0f), 3000.0f, 3000.0f, 0.75f, false);
	}
	if (AKamraCheckpointTrigger* Checkpoint = World->SpawnActor<AKamraCheckpointTrigger>(FVector(Gate.X, 5000.0f, 100.0f), FRotator::ZeroRotator, Always))
	{
		Checkpoint->Box->SetBoxExtent(FVector(LaneHalf, 150.0f, 150.0f));
	}

	UE_LOG(LogKamra, Display, TEXT("Memory Walk: %d rings (%d cells) round the heart, %.0f m across, %d hedge pieces, %d torches, %d keepsakes, %d lurkers, %d statues, keeper graph %d points."),
		Plan.Rings, Plan.Num(), 2.0f * Maze->BoundaryRadius / 100.0f, Pieces, TorchCount, Maze->Keepsakes.Num(), Maze->Lurkers.Num(), Statues, Graph.Num());
}

#undef LOCTEXT_NAMESPACE
