#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SRTimeline.h"
#include "SRMeshLoader.h"
#include "SRDemoDirector.generated.h"

class UCameraComponent;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UDirectionalLightComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;
class USRAudioEngine;

UCLASS()
class SECONDREALITYUE_API ASRDemoDirector : public AActor
{
	GENERATED_BODY()

public:
	ASRDemoDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	// Playback controls called from SRPlayerController
	void TogglePause();
	void NextScene();
	void PrevScene();
	void JumpToScene(int32 SceneIndex);
	void RestartDemo();
	void ToggleOSD();

	// State queries for SRHUD
	double GetCurrentTimeSec() const;
	int32 GetCurrentSceneIndex() const { return CurrentSceneIdx; }
	ESRSceneId GetCurrentSceneId() const { return SRTimeline::Scenes[CurrentSceneIdx].Id; }
	bool IsPaused() const;
	bool ShouldShowOSD() const { return bShowOSD || OsdFlashTimer > 0.0f; }
	float GetBassEnergy() const;
	float GetMidEnergy() const;
	UTexture2D* GetCreditTexture(int32 CardIndex) const;
	UTexture2D* GetCrayonRemasterTexture() const;
	const TArray<FString>& GetEndScrollerLines() const { return EndScrollerLines; }

	// Automated screenshot capture helper (for CLI verification via -SRCaptureShots)
	void CaptureVerificationScreenshotIfRequested();

private:
	void LoadAllAssets();
	void BuildStatic3DMeshes();
	void HideAllSceneGroups();
	void PositionScreenBackdrop(float Distance, float FovDeg);

	// Per-scene update routines
	void UpdateScene_Alku(double LocalT, float Bass, float Mid);
	void UpdateScene_U2A(double LocalT, float Bass, float Mid);
	void UpdateScene_PAM(double LocalT, float Bass, float Mid);
	void UpdateScene_BegLogo(double LocalT, float Bass, float Mid);
	void UpdateScene_Glenz(double LocalT, float Bass, float Mid);
	void UpdateScene_Tunneli(double LocalT, float Bass, float Mid);
	void UpdateScene_Techno(double LocalT, float Bass, float Mid);
	void UpdateScene_Panic(double LocalT, float Bass, float Mid);
	void UpdateScene_Forest(double LocalT, float Bass, float Mid);
	void UpdateScene_Lens(double LocalT, float Bass, float Mid);
	void UpdateScene_Rotozoomer(double LocalT, float Bass, float Mid);
	void UpdateScene_Plasma(double LocalT, float Bass, float Mid);
	void UpdateScene_PlasmaCube(double LocalT, float Bass, float Mid);
	void UpdateScene_Dots(double LocalT, float Bass, float Mid);
	void UpdateScene_Water(double LocalT, float Bass, float Mid);
	void UpdateScene_Comanche(double LocalT, float Bass, float Mid);
	void UpdateScene_JPLogo(double LocalT, float Bass, float Mid);
	void UpdateScene_U2E(double LocalT, float Bass, float Mid);
	void UpdateScene_EndLogo(double LocalT, float Bass, float Mid);
	void UpdateScene_Credits(double LocalT, float Bass, float Mid);
	void UpdateScene_EndScrl(double LocalT, float Bass, float Mid);

	// 3D Geometry builders
	void BuildGlenzPolyhedron(UProceduralMeshComponent* Comp, float Radius, bool bVariantB);
	void BuildBeveledCube(UProceduralMeshComponent* Comp, float HalfSize);
	void BuildComancheGrid();
	void UpdateComancheHeightfield(double LocalT, float Bass);
	void BuildVISUMeshes(const FSR3DSceneData& SceneData, TArray<TObjectPtr<UProceduralMeshComponent>>& OutComps, UMaterialInterface* FlatMat, UMaterialInterface* GouraudMat = nullptr);
	void ApplyVISUFrame(const FSR3DSceneData& SceneData, const TArray<TObjectPtr<UProceduralMeshComponent>>& Comps, double FrameFloat, float Scale, bool bLockCameraToOriginBackdrop);

	// Core components
	UPROPERTY()
	TObjectPtr<USceneComponent> RootComp;

	UPROPERTY()
	TObjectPtr<UCameraComponent> DemoCamera;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> AccentLightA;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> AccentLightB;

	UPROPERTY()
	TObjectPtr<UPostProcessComponent> PostProcessComp;

	// Fullscreen 4K GPU shader quad attached to DemoCamera
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> ScreenBackdropMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ScreenFXMat;

	// Base materials loaded from /Game/Materials/
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMatLitPBR;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMatGlenz;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMatInstancedOrb;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMatPlasmaCube;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMatScreenFX;

	// Dynamic materials for 3D parts
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> U2AMatDyn;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> U2EMatDyn;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> U2EGouraudMatDyn;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlenzMatA;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlenzMatB;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlenzFloorMat;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlasmaCubeMatDyn;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ComancheMatDyn;

	// 3D Scene Mesh Groups
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> U2AMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> U2EMeshes;

	UPROPERTY()
	TObjectPtr<USceneComponent> GlenzJiggleRootA;

	UPROPERTY()
	TObjectPtr<USceneComponent> GlenzJiggleRootB;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> GlenzCrystalA;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> GlenzCrystalB;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> GlenzFloorMesh;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> PlasmaCubeMesh;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> ComancheMesh;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> OrbInstances;

	// Loaded runtime textures
	UPROPERTY()
	TMap<FName, TObjectPtr<UTexture2D>> Textures;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> CreditTextures;

	// Audio engine
	UPROPERTY()
	TObjectPtr<USRAudioEngine> AudioEngine;

	// VISU 3D data
	FSR3DSceneData U2AData;
	FSR3DSceneData U2EData;

	// Comanche cached arrays (avoids per-frame heap reallocations)
	static constexpr int32 ComanGridX = 112;
	static constexpr int32 ComanGridY = 112;
	TArray<FVector> ComanVerts;
	TArray<int32> ComanTris;
	TArray<FVector> ComanNormals;
	TArray<FVector2D> ComanUVs;
	TArray<FColor> ComanColors;
	bool bComanInitialized = false;

	// Dots physics state
	struct FDotParticle
	{
		FVector Pos;
		FVector Vel;
		FLinearColor Col;
	};
	TArray<FDotParticle> DotParticles;

	// Endscroller lines
	TArray<FString> EndScrollerLines;

	// Playback state
	int32 CurrentSceneIdx = 0;
	int32 LastSceneIdx = -1;
	bool bShowOSD = false;
	float OsdFlashTimer = 3.5f;

	// Optional CLI automated screenshot tour mode (-SRCaptureShots)
	bool bCaptureTourActive = false;
	int32 CaptureTourStep = 0;
	int32 CaptureTourWaitFrames = 0;
};
