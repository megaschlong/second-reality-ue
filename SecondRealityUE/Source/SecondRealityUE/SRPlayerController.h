#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SRPlayerController.generated.h"

class ASRDemoDirector;

UCLASS()
class SECONDREALITYUE_API ASRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASRPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	ASRDemoDirector* FindDirector() const;

	void OnPauseToggle();
	void OnNextScene();
	void OnPrevScene();
	void OnRestartDemo();
	void OnToggleOSD();
	void OnToggleFullscreen();
	void OnQuitDemo();
};
