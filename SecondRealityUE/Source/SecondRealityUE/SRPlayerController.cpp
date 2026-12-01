#include "SRPlayerController.h"
#include "SRDemoDirector.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"

ASRPlayerController::ASRPlayerController()
{
	bShowMouseCursor = false;
	bAutoManageActiveCameraTarget = false;
}

void ASRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameOnly Mode;
	SetInputMode(Mode);
}

void ASRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent) return;

	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ASRPlayerController::OnPauseToggle);
	InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ASRPlayerController::OnNextScene);
	InputComponent->BindKey(EKeys::N, IE_Pressed, this, &ASRPlayerController::OnNextScene);
	InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ASRPlayerController::OnPrevScene);
	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ASRPlayerController::OnPrevScene);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASRPlayerController::OnRestartDemo);
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASRPlayerController::OnToggleOSD);
	InputComponent->BindKey(EKeys::F11, IE_Pressed, this, &ASRPlayerController::OnToggleFullscreen);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASRPlayerController::OnQuitDemo);
}

ASRDemoDirector* ASRPlayerController::FindDirector() const
{
	return Cast<ASRDemoDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), ASRDemoDirector::StaticClass()));
}

void ASRPlayerController::OnPauseToggle()
{
	if (ASRDemoDirector* D = FindDirector()) D->TogglePause();
}

void ASRPlayerController::OnNextScene()
{
	if (ASRDemoDirector* D = FindDirector()) D->NextScene();
}

void ASRPlayerController::OnPrevScene()
{
	if (ASRDemoDirector* D = FindDirector()) D->PrevScene();
}

void ASRPlayerController::OnRestartDemo()
{
	if (ASRDemoDirector* D = FindDirector()) D->RestartDemo();
}

void ASRPlayerController::OnToggleOSD()
{
	if (ASRDemoDirector* D = FindDirector()) D->ToggleOSD();
}

void ASRPlayerController::OnToggleFullscreen()
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		EWindowMode::Type Cur = Settings->GetFullscreenMode();
		EWindowMode::Type Next = (Cur == EWindowMode::Windowed) ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
		Settings->SetFullscreenMode(Next);
		Settings->ApplyResolutionSettings(false);
	}
}

void ASRPlayerController::OnQuitDemo()
{
	UKismetSystemLibrary::QuitGame(GetWorld(), this, EQuitPreference::Quit, true);
}
