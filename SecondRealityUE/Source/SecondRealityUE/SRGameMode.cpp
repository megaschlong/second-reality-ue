#include "SRGameMode.h"
#include "SRPlayerController.h"
#include "SRHUD.h"
#include "SRDemoDirector.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

ASRGameMode::ASRGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASRPlayerController::StaticClass();
	HUDClass = ASRHUD::StaticClass();
}

void ASRGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Spawn the Demo Director if not already present in the level
	if (!UGameplayStatics::GetActorOfClass(GetWorld(), ASRDemoDirector::StaticClass()))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ASRDemoDirector>(ASRDemoDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
}
