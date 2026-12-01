#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SRHUD.generated.h"

class ASRDemoDirector;
class UFont;

UCLASS()
class SECONDREALITYUE_API ASRHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

private:
	void DrawCenteredGlowingText(const FString& Text, float CenterX, float CenterY, float Scale, FLinearColor Color, FLinearColor GlowColor, float Alpha);
	void DrawAlkuTitles(ASRDemoDirector* Dir, double LocalT, float W, float H);
	void DrawForestScroller(ASRDemoDirector* Dir, double LocalT, float W, float H);
	void DrawCreditsCards(ASRDemoDirector* Dir, double LocalT, float W, float H);
	void DrawEndScroller(ASRDemoDirector* Dir, double LocalT, float W, float H);
	void DrawOSD(ASRDemoDirector* Dir, float W, float H);

	UPROPERTY()
	TObjectPtr<UFont> HudFont = nullptr;

	float SmoothFPS = 60.0f;
};
