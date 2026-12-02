#include "SRDemoDirector.h"
#include "SecondRealityUE.h"
#include "SRTextureLoader.h"
#include "SRAudioEngine.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

ASRDemoDirector::ASRDemoDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComp = CreateDefaultSubobject<USceneComponent>(TEXT("RootComp"));
	SetRootComponent(RootComp);

	DemoCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("DemoCamera"));
	DemoCamera->SetupAttachment(RootComp);
	DemoCamera->SetFieldOfView(65.0f);
	DemoCamera->bConstrainAspectRatio = false;

	// Fullscreen 4K GPU shader quad attached directly to DemoCamera
	ScreenBackdropMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ScreenBackdropMesh"));
	ScreenBackdropMesh->SetupAttachment(DemoCamera);
	ScreenBackdropMesh->SetCastShadow(false);
	ScreenBackdropMesh->bUseAsyncCooking = false;

	KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(RootComp);
	KeyLight->SetIntensity(3.2f);
	KeyLight->SetLightColor(FLinearColor(0.95f, 0.94f, 1.0f));
	KeyLight->SetRelativeRotation(FRotator(-35.0f, -45.0f, 0.0f));
	KeyLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootComp);
	FillLight->SetIntensity(1.25f);
	FillLight->SetLightColor(FLinearColor(0.35f, 0.55f, 1.0f));
	FillLight->SetRelativeRotation(FRotator(25.0f, 135.0f, 0.0f));
	FillLight->SetCastShadows(false);

	AccentLightA = CreateDefaultSubobject<UPointLightComponent>(TEXT("AccentLightA"));
	AccentLightA->SetupAttachment(RootComp);
	AccentLightA->SetIntensity(12000.0f);
	AccentLightA->SetAttenuationRadius(5000.0f);
	AccentLightA->SetLightColor(FLinearColor(0.2f, 0.65f, 1.0f));
	AccentLightA->SetCastShadows(false);

	AccentLightB = CreateDefaultSubobject<UPointLightComponent>(TEXT("AccentLightB"));
	AccentLightB->SetupAttachment(RootComp);
	AccentLightB->SetIntensity(10000.0f);
	AccentLightB->SetAttenuationRadius(5000.0f);
	AccentLightB->SetLightColor(FLinearColor(1.0f, 0.25f, 0.65f));
	AccentLightB->SetCastShadows(false);

	PostProcessComp = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcessComp"));
	PostProcessComp->SetupAttachment(RootComp);
	PostProcessComp->bUnbound = true;
	PostProcessComp->Settings.bOverride_BloomIntensity = true;
	PostProcessComp->Settings.BloomIntensity = 0.85f;
	PostProcessComp->Settings.bOverride_BloomThreshold = true;
	PostProcessComp->Settings.BloomThreshold = 0.9f;
	PostProcessComp->Settings.bOverride_AutoExposureMethod = true;
	PostProcessComp->Settings.AutoExposureMethod = AEM_Histogram;
	PostProcessComp->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcessComp->Settings.AutoExposureMinBrightness = 1.0f;
	PostProcessComp->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcessComp->Settings.AutoExposureMaxBrightness = 1.0f;
	PostProcessComp->Settings.bOverride_AutoExposureBias = true;
	PostProcessComp->Settings.AutoExposureBias = 0.0f;
	PostProcessComp->Settings.bOverride_VignetteIntensity = true;
	PostProcessComp->Settings.VignetteIntensity = 0.22f;
	PostProcessComp->Settings.bOverride_MotionBlurAmount = true;
	PostProcessComp->Settings.MotionBlurAmount = 0.0f;

	GlenzJiggleRootA = CreateDefaultSubobject<USceneComponent>(TEXT("GlenzJiggleRootA"));
	GlenzJiggleRootA->SetupAttachment(RootComp);

	GlenzJiggleRootB = CreateDefaultSubobject<USceneComponent>(TEXT("GlenzJiggleRootB"));
	GlenzJiggleRootB->SetupAttachment(RootComp);

	GlenzCrystalA = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("GlenzCrystalA"));
	GlenzCrystalA->SetupAttachment(GlenzJiggleRootA);
	GlenzCrystalA->SetCastShadow(false);

	GlenzCrystalB = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("GlenzCrystalB"));
	GlenzCrystalB->SetupAttachment(GlenzJiggleRootB);
	GlenzCrystalB->SetCastShadow(false);

	GlenzFloorMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("GlenzFloorMesh"));
	GlenzFloorMesh->SetupAttachment(RootComp);
	GlenzFloorMesh->SetCastShadow(false);

	PlasmaCubeMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PlasmaCubeMesh"));
	PlasmaCubeMesh->SetupAttachment(RootComp);
	PlasmaCubeMesh->SetCastShadow(false);

	ComancheMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ComancheMesh"));
	ComancheMesh->SetupAttachment(RootComp);
	ComancheMesh->SetCastShadow(false);

	OrbInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("OrbInstances"));
	OrbInstances->SetupAttachment(RootComp);
	OrbInstances->SetCastShadow(false);
	OrbInstances->NumCustomDataFloats = 4;
}

void ASRDemoDirector::BeginPlay()
{
	Super::BeginPlay();

	// Take over the PlayerController's view target immediately
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		PC->SetViewTarget(this);
	}

	LoadAllAssets();
	BuildStatic3DMeshes();

	// Initialize sample-accurate audio engine
	AudioEngine = NewObject<USRAudioEngine>(this);
	if (AudioEngine->Initialize(this, TEXT("Audio/SecondReality_OST.wav")))
	{
		// Optional CLI start time override: -SRStartTime=125.0
		double StartTime = 0.0;
		FParse::Value(FCommandLine::Get(), TEXT("SRStartTime="), StartTime);
		AudioEngine->StartPlayback(StartTime);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("SRCaptureShots")))
	{
		bCaptureTourActive = true;
		CaptureTourStep = 0;
		CaptureTourWaitFrames = 25;
		bShowOSD = false;
		OsdFlashTimer = 0.0f;
		if (AudioEngine)
		{
			AudioEngine->TogglePause(); // freeze clock cleanly during deterministic screenshot tour
		}
	}
}

void ASRDemoDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AudioEngine)
	{
		AudioEngine->Shutdown();
	}
	Super::EndPlay(EndPlayReason);
}

void ASRDemoDirector::LoadAllAssets()
{
	// Load cooked UE5 materials
	BaseMatLitPBR       = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SR_LitPBR.M_SR_LitPBR"));
	BaseMatGlenz        = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SR_GlenzCrystal.M_SR_GlenzCrystal"));
	BaseMatInstancedOrb = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SR_InstancedOrb.M_SR_InstancedOrb"));
	BaseMatPlasmaCube   = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SR_PlasmaCube.M_SR_PlasmaCube"));
	BaseMatScreenFX     = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SR_ScreenFX.M_SR_ScreenFX"));

	if (BaseMatScreenFX)
	{
		ScreenFXMat = UMaterialInstanceDynamic::Create(BaseMatScreenFX, this);
		GlenzFloorMat = UMaterialInstanceDynamic::Create(BaseMatScreenFX, this);
	}
	if (BaseMatLitPBR)
	{
		U2AMatDyn = UMaterialInstanceDynamic::Create(BaseMatLitPBR, this);
		U2AMatDyn->SetScalarParameterValue(TEXT("Metallic"), 0.52f);
		U2AMatDyn->SetScalarParameterValue(TEXT("Roughness"), 0.26f);
		U2AMatDyn->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.62f);

		// Flat-shaded matte material for U2E buildings, ground, and trees (no glossy mirror reflections!)
		U2EMatDyn = UMaterialInstanceDynamic::Create(BaseMatLitPBR, this);
		U2EMatDyn->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
		U2EMatDyn->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
		U2EMatDyn->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.24f);

		// Smooth Gouraud-shaded metallic material for U2E flythrough spaceship (s01) and Future Crew 3D logo!
		U2EGouraudMatDyn = UMaterialInstanceDynamic::Create(BaseMatLitPBR, this);
		U2EGouraudMatDyn->SetScalarParameterValue(TEXT("Metallic"), 0.24f);
		U2EGouraudMatDyn->SetScalarParameterValue(TEXT("Roughness"), 0.24f);
		U2EGouraudMatDyn->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.14f);

		ComancheMatDyn = UMaterialInstanceDynamic::Create(BaseMatLitPBR, this);
		ComancheMatDyn->SetScalarParameterValue(TEXT("Metallic"), 0.12f);
		ComancheMatDyn->SetScalarParameterValue(TEXT("Roughness"), 0.55f);
		ComancheMatDyn->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.18f);
	}
	if (BaseMatGlenz)
	{
		GlenzMatA = UMaterialInstanceDynamic::Create(BaseMatGlenz, this);
		GlenzMatA->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
		GlenzMatA->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.56f);

		GlenzMatB = UMaterialInstanceDynamic::Create(BaseMatGlenz, this);
		GlenzMatB->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
		GlenzMatB->SetScalarParameterValue(TEXT("EmissiveBoost"), 0.56f);
	}
	if (BaseMatPlasmaCube)
	{
		PlasmaCubeMatDyn = UMaterialInstanceDynamic::Create(BaseMatPlasmaCube, this);
	}

	// Load built-in Engine sphere mesh for instanced orbs (Tunneli, Dots, Starfield)
	if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		OrbInstances->SetStaticMesh(SphereMesh);
		if (BaseMatInstancedOrb)
		{
			OrbInstances->SetMaterial(0, BaseMatInstancedOrb);
		}
	}

	// Load original 1993 pixel-art bitmaps with crisp nearest-neighbor filtering (bNearest=true),
	// while keeping 4K environment/backdrop textures (water_bg, coman_sky) smoothly filtered!
	struct FTexSpec { const TCHAR* Key; const TCHAR* RelPath; bool bWrap; bool bNearest; };
	const FTexSpec Specs[] = {
		{ TEXT("alku_horizon"), TEXT("Textures/alku_horizon.png"), true,  true  },
		{ TEXT("beg_title"),    TEXT("Textures/beg_title.png"),    false, true  },
		{ TEXT("glenz_floor"),  TEXT("Textures/glenz_floor.png"),  false, false },
		{ TEXT("forest_hills"), TEXT("Textures/forest_hills.png"), false, false },
		{ TEXT("lens_face"),    TEXT("Textures/lens_face.png"),    true,  true  },
		{ TEXT("water_bg"),     TEXT("Textures/water_bg.png"),     false, false },
		{ TEXT("water_sword"),  TEXT("Textures/water_sword.png"),  false, false },
		{ TEXT("coman_sky"),    TEXT("Textures/coman_sky.png"),    true,  false },
		{ TEXT("jplogo_ice"),      TEXT("Textures/jplogo_ice.png"),      false, true  },
		{ TEXT("end_nuts"),        TEXT("Textures/end_nuts.png"),        false, false },
		{ TEXT("u2a_bg"),          TEXT("Textures/u2a_bg.png"),          false, true  },
		{ TEXT("crayon_remaster"), TEXT("Textures/crayon_remaster.png"), false, false },
	};
	for (const FTexSpec& S : Specs)
	{
		if (UTexture2D* Tex = FSRTextureLoader::LoadPNGTexture(S.RelPath, true, S.bWrap, S.bNearest))
		{
			Textures.Add(FName(S.Key), Tex);
		}
	}

	// Linear non-sRGB data textures for Forest & Water 3D surface-mapped scrollers (16-bit PF_FloatRGBA UV maps!)
	if (UTexture2D* Tex = FSRTextureLoader::LoadPNGTexture(TEXT("Textures/forest_uv.png"), false, false))
	{
		Textures.Add(FName(TEXT("forest_uv")), Tex);
	}
	if (UTexture2D* Tex = FSRTextureLoader::LoadPNGTexture(TEXT("Textures/forest_text.png"), false, true))
	{
		Textures.Add(FName(TEXT("forest_text")), Tex);
	}
	if (UTexture2D* Tex = FSRTextureLoader::LoadPNGTexture(TEXT("Textures/water_uv.png"), false, false))
	{
		Textures.Add(FName(TEXT("water_uv")), Tex);
	}
	if (UTexture2D* Tex = FSRTextureLoader::LoadPNGTexture(TEXT("Textures/water_sword_strip.png"), true, true, true))
	{
		Textures.Add(FName(TEXT("water_sword_strip")), Tex);
	}

	// Load all 21 credit thumbnails at native 1993 160x100 pixel-art resolution (TF_Nearest)
	CreditTextures.SetNum(SRTimeline::NumCreditCards);
	for (int32 i = 0; i < SRTimeline::NumCreditCards; ++i)
	{
		const FString Rel = FString::Printf(TEXT("Textures/credits/%s.png"), SRTimeline::CreditCards[i].PicName);
		CreditTextures[i] = FSRTextureLoader::LoadPNGTexture(Rel, true, false, true);
	}

	// Load authentic 1993 3D VISU scenes (U2A space fleet & U2E 57-object vector city)
	U2AData.LoadFromFile(TEXT("Meshes/u2a.sr3d"), 0.025f);
	// In U2E, keep smooth Gouraud shading ONLY on the flythrough spaceship (s01=27) and Future Crew 3D logo
	// (logo=22, fcirto/fcirto01=30,31,48,49,52,53,54,56); revert buildings, ground (_platform0=2), and trees (Tree01g) to flat shading!
	const TSet<int32> U2EGouraudIndices = { 22, 27, 30, 31, 48, 49, 52, 53, 54, 56 };
	U2EData.LoadFromFile(TEXT("Meshes/u2e.sr3d"), 0.020f, &U2EGouraudIndices);

	// Load authentic Endscroller text
	const FString EndTxtPath = FPaths::Combine(FSRTextureLoader::GetDataRootDir(), TEXT("Text/endscrol.txt"));
	FFileHelper::LoadFileToStringArray(EndScrollerLines, *EndTxtPath);
	UE_LOG(LogSecondReality, Log, TEXT("Loaded %d EndScroller lines"), EndScrollerLines.Num());
}

void ASRDemoDirector::BuildStatic3DMeshes()
{
	// 1. Unit quad for ScreenBackdropMesh (facing -X toward camera at origin, UV 0..1 top-left to bottom-right)
	{
		TArray<FVector> V = {
			FVector(0.0f, -1.0f,  1.0f), // top-left
			FVector(0.0f,  1.0f,  1.0f), // top-right
			FVector(0.0f,  1.0f, -1.0f), // bottom-right
			FVector(0.0f, -1.0f, -1.0f), // bottom-left
		};
		TArray<int32> T = { 0, 1, 2, 0, 2, 3 };
		TArray<FVector> N = { FVector(-1,0,0), FVector(-1,0,0), FVector(-1,0,0), FVector(-1,0,0) };
		TArray<FVector2D> UV = { FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), FVector2D(0,1) };
		TArray<FColor> C = { FColor::White, FColor::White, FColor::White, FColor::White };
		ScreenBackdropMesh->CreateMeshSection(0, V, T, N, UV, C, TArray<FProcMeshTangent>(), false);
		if (ScreenFXMat)
		{
			ScreenBackdropMesh->SetMaterial(0, ScreenFXMat);
		}
	}

	// 2. Glenz 3D Crystals + 3D Checkerboard Floor (sized so front edge rests 100% flush on bottom of 4K screen!)
	BuildGlenzPolyhedron(GlenzCrystalA, 108.0f, false);
	if (GlenzMatA) GlenzCrystalA->SetMaterial(0, GlenzMatA);

	BuildGlenzPolyhedron(GlenzCrystalB, 92.0f, true);
	if (GlenzMatB) GlenzCrystalB->SetMaterial(0, GlenzMatB);

	{
		// Floor quad in XY plane at Z = 0, centered at X=35 with HalfD=445 -> front edge X=-410 sits dead-flush across entire screen bottom!
		const float HalfW = 640.0f;
		const float HalfD = 445.0f;
		TArray<FVector> V = {
			FVector( HalfD, -HalfW, 0.0f),
			FVector( HalfD,  HalfW, 0.0f),
			FVector(-HalfD,  HalfW, 0.0f),
			FVector(-HalfD, -HalfW, 0.0f),
		};
		TArray<int32> T = { 0, 1, 2, 0, 2, 3 };
		TArray<FVector> N = { FVector(0,0,1), FVector(0,0,1), FVector(0,0,1), FVector(0,0,1) };
		TArray<FVector2D> UV = { FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), FVector2D(0,1) };
		TArray<FColor> C = { FColor::White, FColor::White, FColor::White, FColor::White };
		GlenzFloorMesh->CreateMeshSection(0, V, T, N, UV, C, TArray<FProcMeshTangent>(), false);
		if (GlenzFloorMat)
		{
			GlenzFloorMat->SetScalarParameterValue(TEXT("Mode"), 14.0f);
			if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("glenz_floor")))
			{
				GlenzFloorMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
			}
			GlenzFloorMesh->SetMaterial(0, GlenzFloorMat);
		}
	}

	// 3. Plasma Cube 3D seamless solid cube (flush faces, zero protruding edges!)
	BuildBeveledCube(PlasmaCubeMesh, 128.0f);
	if (PlasmaCubeMatDyn)
	{
		PlasmaCubeMesh->SetMaterial(0, PlasmaCubeMatDyn);
	}

	// 4. Comanche 3D heightfield grid
	BuildComancheGrid();

	// 5. Original U2A & U2E 3D scene objects
	if (U2AData.bLoaded)
	{
		BuildVISUMeshes(U2AData, U2AMeshes, U2AMatDyn);
	}
	if (U2EData.bLoaded)
	{
		BuildVISUMeshes(U2EData, U2EMeshes, U2EMatDyn, U2EGouraudMatDyn);
	}

	// 6. Initialize Dots physics particle pool
	DotParticles.SetNum(900);
	for (int32 i = 0; i < DotParticles.Num(); ++i)
	{
		const float A = (float)i * 2.399963f;
		const float R = FMath::Sqrt((float)i / (float)DotParticles.Num());
		DotParticles[i].Pos = FVector(FMath::Cos(A) * R * 180.0f, FMath::Sin(A) * R * 180.0f, 300.0f + (i % 60) * 12.0f);
		DotParticles[i].Vel = FVector(FMath::Cos(A) * 60.0f, FMath::Sin(A) * 60.0f, 0.0f);
		DotParticles[i].Col = FLinearColor::MakeFromHSV8((uint8)((i * 7) & 255), 210, 255);
	}
}

void ASRDemoDirector::BuildVISUMeshes(const FSR3DSceneData& SceneData, TArray<TObjectPtr<UProceduralMeshComponent>>& OutComps, UMaterialInterface* FlatMat, UMaterialInterface* GouraudMat)
{
	OutComps.Reset();
	OutComps.Reserve(SceneData.Objects.Num());
	for (int32 i = 0; i < SceneData.Objects.Num(); ++i)
	{
		const FSR3DObjectMesh& Obj = SceneData.Objects[i];
		UProceduralMeshComponent* Comp = NewObject<UProceduralMeshComponent>(this);
		Comp->SetupAttachment(RootComp);
		Comp->SetCastShadow(false);
		Comp->RegisterComponent();
		if (Obj.Vertices.Num() > 0 && Obj.Triangles.Num() > 0)
		{
			Comp->CreateMeshSection(0, Obj.Vertices, Obj.Triangles, Obj.Normals, Obj.UVs, Obj.VertexColors, TArray<FProcMeshTangent>(), false);
			UMaterialInterface* ChosenMat = (Obj.bIsGouraudObject && GouraudMat) ? GouraudMat : FlatMat;
			if (ChosenMat)
			{
				Comp->SetMaterial(0, ChosenMat);
			}
		}
		Comp->SetVisibility(false);
		OutComps.Add(Comp);
	}
}

void ASRDemoDirector::BuildGlenzPolyhedron(UProceduralMeshComponent* Comp, float Radius, bool bVariantB)
{
	// Classic Second Reality Glenz crystal: subdivided icosahedron / stellated polyhedron
	// with alternating vibrant translucent crystal-blue and bright alabaster-white faceted faces!
	const float Phi = (1.0f + FMath::Sqrt(5.0f)) * 0.5f;
	TArray<FVector> BaseV = {
		FVector(-1,  Phi, 0), FVector( 1,  Phi, 0), FVector(-1, -Phi, 0), FVector( 1, -Phi, 0),
		FVector( 0, -1,  Phi), FVector( 0,  1,  Phi), FVector( 0, -1, -Phi), FVector( 0,  1, -Phi),
		FVector( Phi, 0, -1), FVector( Phi, 0,  1), FVector(-Phi, 0, -1), FVector(-Phi, 0,  1)
	};
	for (FVector& P : BaseV)
	{
		P = P.GetSafeNormal() * Radius;
	}

	const int32 BaseT[20][3] = {
		{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},
		{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
		{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},
		{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}
	};

	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Norms;
	TArray<FVector2D> UVs;
	TArray<FColor> Cols;

	// Deeply saturated, pure jewel-toned alternating facets for authentic additive semi-transparent Glenz summation:
	//  - Shape A: Pure Electric Cobalt Blue + Pure Deep Cyan (zero red -> stays rich & jewel-like!)
	//  - Shape B: Pure Vivid Ruby-Crimson + Fiery Amber-Gold (minimal blue -> sums with Shape A to electric violet/orchid!)
	const FColor ColPrimary   = bVariantB ? FColor(255,  10,  85, 255) : FColor(  5,  72, 255, 255);
	const FColor ColSecondary = bVariantB ? FColor(255, 118,   0, 255) : FColor(  0, 205, 255, 255);

	// Subdivide each icosahedron face into 3 faceted pyramid triangles (60 crisp crystal facets!)
	const float SpikeMul = bVariantB ? 1.18f : 1.12f;
	for (int32 f = 0; f < 20; ++f)
	{
		const FVector A = BaseV[BaseT[f][0]];
		const FVector B = BaseV[BaseT[f][1]];
		const FVector C = BaseV[BaseT[f][2]];
		const FVector Center = ((A + B + C) / 3.0f).GetSafeNormal() * (Radius * SpikeMul);

		const FVector Sub[3][3] = {
			{ A, B, Center },
			{ B, C, Center },
			{ C, A, Center }
		};
		for (int32 s = 0; s < 3; ++s)
		{
			const FVector P0 = Sub[s][0], P1 = Sub[s][1], P2 = Sub[s][2];
			const FVector N = FVector::CrossProduct(P2 - P0, P1 - P0).GetSafeNormal();
			const FColor Col = (((f + s) & 1) == 0) ? ColPrimary : ColSecondary;
			const int32 Base = Verts.Num();
			Verts.Add(P0); Verts.Add(P1); Verts.Add(P2);
			Tris.Add(Base); Tris.Add(Base + 2); Tris.Add(Base + 1);
			Norms.Add(N); Norms.Add(N); Norms.Add(N);
			UVs.Add(FVector2D(0,0)); UVs.Add(FVector2D(1,0)); UVs.Add(FVector2D(0.5f,1));
			Cols.Add(Col); Cols.Add(Col); Cols.Add(Col);
		}
	}

	Comp->CreateMeshSection(0, Verts, Tris, Norms, UVs, Cols, TArray<FProcMeshTangent>(), false);
}

void ASRDemoDirector::BuildBeveledCube(UProceduralMeshComponent* Comp, float HalfSize)
{
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Norms;
	TArray<FVector2D> UVs;
	TArray<FColor> Cols;

	// Clean, flush 6-face solid cube with ZERO sticking-out edges and exact PLZPART/VECT.C face-pair IDs:
	//  - Pair 0 (+X/-X): R=255 -> Black / Cobalt Blue / Ice White (must-sini-valk)
	//  - Pair 1 (+Y/-Y): G=255 -> Black / Deep Crimson / Blazing Gold (must-pun-kelt)
	//  - Pair 2 (+Z/-Z): B=255 -> Black / Deep Plum-Violet / Emerald Teal (must-orans-viol)
	struct FFaceDef { FVector N, U, V; FColor PairMask; };
	const FFaceDef Faces[6] = {
		{ FVector( 1, 0, 0), FVector( 0, 1, 0), FVector(0, 0, 1), FColor(255,   0,   0, 255) },
		{ FVector(-1, 0, 0), FVector( 0,-1, 0), FVector(0, 0, 1), FColor(255,   0,   0, 255) },
		{ FVector( 0, 1, 0), FVector(-1, 0, 0), FVector(0, 0, 1), FColor(  0, 255,   0, 255) },
		{ FVector( 0,-1, 0), FVector( 1, 0, 0), FVector(0, 0, 1), FColor(  0, 255,   0, 255) },
		{ FVector( 0, 0, 1), FVector( 0, 1, 0), FVector(-1, 0, 0), FColor( 0,   0, 255, 255) },
		{ FVector( 0, 0,-1), FVector( 0, 1, 0), FVector( 1, 0, 0), FColor( 0,   0, 255, 255) },
	};

	for (int32 fi = 0; fi < 6; ++fi)
	{
		const FFaceDef& F = Faces[fi];
		const int32 Base = Verts.Num();
		const FVector P00 = (F.N - F.U - F.V) * HalfSize;
		const FVector P10 = (F.N + F.U - F.V) * HalfSize;
		const FVector P01 = (F.N - F.U + F.V) * HalfSize;
		const FVector P11 = (F.N + F.U + F.V) * HalfSize;

		Verts.Add(P00); Verts.Add(P10); Verts.Add(P01); Verts.Add(P11);
		Norms.Add(F.N); Norms.Add(F.N); Norms.Add(F.N); Norms.Add(F.N);
		UVs.Add(FVector2D(0.0f, 1.0f));
		UVs.Add(FVector2D(1.0f, 1.0f));
		UVs.Add(FVector2D(0.0f, 0.0f));
		UVs.Add(FVector2D(1.0f, 0.0f));
		Cols.Add(F.PairMask); Cols.Add(F.PairMask); Cols.Add(F.PairMask); Cols.Add(F.PairMask);

		Tris.Add(Base + 0); Tris.Add(Base + 2); Tris.Add(Base + 3);
		Tris.Add(Base + 0); Tris.Add(Base + 3); Tris.Add(Base + 1);
	}

	Comp->CreateMeshSection(0, Verts, Tris, Norms, UVs, Cols, TArray<FProcMeshTangent>(), false);
}

void ASRDemoDirector::BuildComancheGrid()
{
	const int32 NumVerts = ComanGridX * ComanGridY;
	ComanVerts.SetNum(NumVerts);
	ComanNormals.SetNum(NumVerts);
	ComanUVs.SetNum(NumVerts);
	ComanColors.SetNum(NumVerts);
	ComanTris.Reset();
	ComanTris.Reserve((ComanGridX - 1) * (ComanGridY - 1) * 6);

	for (int32 y = 0; y < ComanGridY; ++y)
	{
		for (int32 x = 0; x < ComanGridX; ++x)
		{
			ComanUVs[y * ComanGridX + x] = FVector2D((float)x / (ComanGridX - 1), (float)y / (ComanGridY - 1));
		}
	}

	for (int32 y = 0; y < ComanGridY - 1; ++y)
	{
		for (int32 x = 0; x < ComanGridX - 1; ++x)
		{
			const int32 I00 = y * ComanGridX + x;
			const int32 I10 = I00 + 1;
			const int32 I01 = I00 + ComanGridX;
			const int32 I11 = I01 + 1;
			ComanTris.Add(I00); ComanTris.Add(I10); ComanTris.Add(I11);
			ComanTris.Add(I00); ComanTris.Add(I11); ComanTris.Add(I01);
		}
	}
}

void ASRDemoDirector::UpdateComancheHeightfield(double LocalT, float Bass)
{
	const float CellX = 85.0f;
	const float CellY = 75.0f;
	const float ScrollFwd = (float)LocalT * 18.0f;
	const float WaveAmp = 1.0f + Bass * 0.28f;

	auto EvalH = [&](float WX, float WY) -> float
	{
		// Classic Second Reality 3D Sinusfield + Comanche valley canyons
		const float Valley = FMath::Pow(FMath::Abs(WY) * 0.055f, 1.45f) * 140.0f;
		const float W1 = FMath::Sin(WX * 0.22f + WY * 0.14f) * 165.0f;
		const float W2 = FMath::Cos(WX * 0.11f - WY * 0.27f + (float)LocalT * 0.9f) * 115.0f;
		const float W3 = FMath::Sin(WX * 0.53f + WY * 0.49f) * 42.0f;
		const float W4 = FMath::Cos(WX * 1.15f - WY * 0.95f) * 16.0f;
		return (W1 + W2 + W3 + W4) * WaveAmp + Valley;
	};

	for (int32 ix = 0; ix < ComanGridX; ++ix)
	{
		const float FX = (float)ix * CellX + 120.0f; // Forward (+X)
		const float WX = (float)ix * 0.42f + ScrollFwd;
		const float DistFade = FMath::Clamp(1.0f - ((float)ix / (float)ComanGridX) * 0.85f, 0.08f, 1.0f);

		for (int32 iy = 0; iy < ComanGridY; ++iy)
		{
			const float FY = ((float)iy - ComanGridY * 0.5f) * CellY;
			const float WY = ((float)iy - ComanGridY * 0.5f) * 0.48f + FMath::Sin((float)LocalT * 0.45f) * 4.0f;
			const float H = EvalH(WX, WY);

			const int32 Idx = ix * ComanGridY + iy;
			ComanVerts[Idx] = FVector(FX, FY, H - 260.0f);

			// Iconic Second Reality Comanche rich emerald/cyan/violet/gold topographic palette
			const float NormH = FMath::Clamp((H + 280.0f) / 620.0f, 0.0f, 1.0f);
			FLinearColor Col;
			if (NormH < 0.38f)
			{
				Col = FMath::Lerp(FLinearColor(0.02f, 0.04f, 0.22f), FLinearColor(0.04f, 0.32f, 0.48f), NormH / 0.38f);
			}
			else if (NormH < 0.72f)
			{
				Col = FMath::Lerp(FLinearColor(0.04f, 0.32f, 0.48f), FLinearColor(0.14f, 0.62f, 0.26f), (NormH - 0.38f) / 0.34f);
			}
			else
			{
				Col = FMath::Lerp(FLinearColor(0.14f, 0.62f, 0.26f), FLinearColor(0.95f, 0.58f, 0.16f), (NormH - 0.72f) / 0.28f);
			}
			// Distance atmospheric twilight haze fade
			Col = FMath::Lerp(FLinearColor(0.015f, 0.025f, 0.09f), Col, DistFade);
			ComanColors[Idx] = Col.ToFColor(true);
		}
	}

	// Fast central-difference normals
	for (int32 ix = 0; ix < ComanGridX; ++ix)
	{
		for (int32 iy = 0; iy < ComanGridY; ++iy)
		{
			const int32 xm = FMath::Max(0, ix - 1), xp = FMath::Min(ComanGridX - 1, ix + 1);
			const int32 ym = FMath::Max(0, iy - 1), yp = FMath::Min(ComanGridY - 1, iy + 1);
			const FVector DX = ComanVerts[xp * ComanGridY + iy] - ComanVerts[xm * ComanGridY + iy];
			const FVector DY = ComanVerts[ix * ComanGridY + yp] - ComanVerts[ix * ComanGridY + ym];
			ComanNormals[ix * ComanGridY + iy] = FVector::CrossProduct(DX, DY).GetSafeNormal();
		}
	}

	if (!bComanInitialized)
	{
		ComancheMesh->CreateMeshSection(0, ComanVerts, ComanTris, ComanNormals, ComanUVs, ComanColors, TArray<FProcMeshTangent>(), false);
		if (ComancheMatDyn) ComancheMesh->SetMaterial(0, ComancheMatDyn);
		bComanInitialized = true;
	}
	else
	{
		ComancheMesh->UpdateMeshSection(0, ComanVerts, ComanNormals, ComanUVs, ComanColors, TArray<FProcMeshTangent>());
	}
}

void ASRDemoDirector::HideAllSceneGroups()
{
	ScreenBackdropMesh->SetVisibility(false);
	GlenzCrystalA->SetVisibility(false);
	GlenzCrystalB->SetVisibility(false);
	GlenzFloorMesh->SetVisibility(false);
	PlasmaCubeMesh->SetVisibility(false);
	ComancheMesh->SetVisibility(false);
	OrbInstances->SetVisibility(false);

	for (UProceduralMeshComponent* C : U2AMeshes) if (C) C->SetVisibility(false);
	for (UProceduralMeshComponent* C : U2EMeshes) if (C) C->SetVisibility(false);
}

void ASRDemoDirector::PositionScreenBackdrop(float Distance, float FovDeg)
{
	float Aspect = 16.0f / 9.0f;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewSize;
		GEngine->GameViewport->GetViewportSize(ViewSize);
		if (ViewSize.Y > 1.0f)
		{
			Aspect = ViewSize.X / ViewSize.Y;
		}
	}
	// UE5 Camera FieldOfView is horizontal FOV in degrees!
	const float HalfW = Distance * FMath::Tan(FMath::DegreesToRadians(FovDeg * 0.5f)) * 1.025f;
	const float HalfH = HalfW / Aspect;

	ScreenBackdropMesh->SetRelativeLocation(FVector(Distance, 0.0f, 0.0f));
	ScreenBackdropMesh->SetRelativeRotation(FRotator::ZeroRotator);
	ScreenBackdropMesh->SetRelativeScale3D(FVector(1.0f, HalfW, HalfH));
	ScreenBackdropMesh->SetVisibility(true);
}

void ASRDemoDirector::ApplyVISUFrame(const FSR3DSceneData& SceneData, const TArray<TObjectPtr<UProceduralMeshComponent>>& Comps, double FrameFloat, float Scale, bool bLockCameraToOriginBackdrop)
{
	if (!SceneData.bLoaded || SceneData.Frames.Num() == 0) return;

	const int32 MaxIdx = SceneData.Frames.Num() - 1;
	const int32 F0 = FMath::Clamp((int32)FMath::FloorToDouble(FrameFloat), 0, MaxIdx);
	const int32 F1 = FMath::Min(F0 + 1, MaxIdx);
	const float Alpha = FMath::Clamp((float)(FrameFloat - F0), 0.0f, 1.0f);

	const FSR3DFrame& Fr0 = SceneData.Frames[F0];
	const FSR3DFrame& Fr1 = SceneData.Frames[F1];

	FVector CamLoc0, CamLoc1;
	FRotator CamRot0, CamRot1;
	FSR3DSceneData::VisuCamMatrixToUE(Fr0.CamMat, Scale, CamLoc0, CamRot0);
	FSR3DSceneData::VisuCamMatrixToUE(Fr1.CamMat, Scale, CamLoc1, CamRot1);

	// Avoid interpolating across hard camera cuts!
	const bool bHardCut = (FVector::DistSquared(CamLoc0, CamLoc1) > 800000.0f);
	const FVector CamLoc = bHardCut ? CamLoc0 : FMath::Lerp(CamLoc0, CamLoc1, Alpha);
	const FQuat CamQuat = bHardCut ? CamRot0.Quaternion() : FQuat::Slerp(CamRot0.Quaternion(), CamRot1.Quaternion(), Alpha);
	const float Fov = FMath::Clamp(FMath::Lerp(Fr0.FovDeg, Fr1.FovDeg, Alpha) * 1.15f, 32.0f, 100.0f);

	DemoCamera->SetWorldLocationAndRotation(CamLoc, CamQuat);
	DemoCamera->SetFieldOfView(Fov);

	// Hide all first, then enable & transform active objects
	for (UProceduralMeshComponent* C : Comps) if (C) C->SetVisibility(false);

	// Map F1 active objects for smooth interpolation
	TMap<uint32, const FSR3DMatrix*> NextMap;
	if (!bHardCut)
	{
		for (const FSR3DActiveObj& A1 : Fr1.Active)
		{
			NextMap.Add(A1.ObjIdx, &A1.Mat);
		}
	}

	for (const FSR3DActiveObj& A0 : Fr0.Active)
	{
		if (A0.ObjIdx >= (uint32)Comps.Num()) continue;
		UProceduralMeshComponent* Comp = Comps[A0.ObjIdx];
		if (!Comp) continue;

		FTransform T0 = FSR3DSceneData::VisuObjMatrixToUETransform(A0.Mat, Scale);
		if (const FSR3DMatrix* const* M1Ptr = NextMap.Find(A0.ObjIdx))
		{
			FTransform T1 = FSR3DSceneData::VisuObjMatrixToUETransform(**M1Ptr, Scale);
			FTransform Blended;
			Blended.Blend(T0, T1, Alpha);
			Comp->SetWorldTransform(Blended);
		}
		else
		{
			Comp->SetWorldTransform(T0);
		}
		Comp->SetVisibility(true);
	}

	if (bLockCameraToOriginBackdrop)
	{
		PositionScreenBackdrop(45000.0f, Fov);
	}
}

// ===========================================================================
// INDIVIDUAL 4K SCENE UPDATES (ALL 21 SECOND REALITY PARTS!)
// ===========================================================================

void ASRDemoDirector::UpdateScene_Alku(double LocalT, float Bass, float Mid)
{
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	// Exact DIS/DISINT.ASM ordersync1 timing:
	// 0.00..37.88s: velvet dark void for the 3 intro title cards (16.01, 24.01, 29.88)
	// 37.88..81.50s: Marvel's panoramic horizon fades in and scrolls cleanly from x=0.0 to x=0.50
	//                so it arrives seamlessly at the exact right-half U2A canyon framing at 81.50s!
	if (LocalT < 37.88)
	{
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 0.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp((float)(LocalT / 2.0), 0.0f, 1.0f));
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	}
	else
	{
		const double HorT = LocalT - 37.88;
		const double HorDur = 81.50 - 37.88; // 43.62s
		const float FadeIn = FMath::Clamp((float)(HorT / 2.2), 0.0f, 1.0f);
		// Smooth ease-out scroll from left half (0.0) to exact right half (0.50) matching U2A!
		const float ScrollFrac = FMath::Clamp((float)(HorT / (HorDur - 0.8)), 0.0f, 1.0f);
		const float ScrollX = ScrollFrac * 0.50f;
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 1.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)HorT);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeIn);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(ScrollX, 0.12f, 0.88f, 0.0f));
		if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("alku_horizon")))
		{
			ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
		}
	}
}

void ASRDemoDirector::UpdateScene_U2A(double LocalT, float Bass, float Mid)
{
	// 81.50s .. 104.00s (22.50s): Original 521-frame 3D Space Fleet Attack synced to exact MUSIC0.S3M SFX!
	//  - 84.01s (LocalT=2.51s): StarShip.1.Rumble begins -> frame 16 (mothership enters overhead!)
	//  - 92.01s (LocalT=10.51s): StarShip.2.Tubular roars -> frame 259 (3 escort fighters burst overhead!)
	//  - 102.90s (LocalT=21.40s): order 12 row 55 -> frame 520 (fleet vanishes into horizon)
	//  - 102.90s..104.00s: tense 1.1s pause staring at horizon right before BOOM1 at 104.00s!
	double FrameF = 0.0;
	if (LocalT < 2.51)
	{
		FrameF = (LocalT / 2.51) * 16.0;
	}
	else if (LocalT < 10.51)
	{
		FrameF = 16.0 + ((LocalT - 2.51) / 8.00) * (259.0 - 16.0);
	}
	else if (LocalT < 21.40)
	{
		FrameF = 259.0 + ((LocalT - 10.51) / 10.89) * (520.0 - 259.0);
	}
	else
	{
		FrameF = 520.0;
	}
	FrameF = FMath::Clamp(FrameF, 0.0, (double)FMath::Max(1, U2AData.Frames.Num() - 1));

	KeyLight->SetIntensity(7.2f);
	KeyLight->SetLightColor(FLinearColor(0.88f, 0.94f, 1.0f));
	KeyLight->SetRelativeRotation(FRotator(-22.0f, 25.0f, 0.0f));
	FillLight->SetIntensity(3.6f);
	FillLight->SetLightColor(FLinearColor(0.65f, 0.42f, 0.98f));
	FillLight->SetRelativeRotation(FRotator(35.0f, -140.0f, 0.0f));

	ApplyVISUFrame(U2AData, U2AMeshes, FrameF, 0.025f, true);

	if (ScreenFXMat)
	{
		// Keep exact seamless letterboxed right-half horizon framing matching Alku & PAM!
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 1.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)(LocalT + 43.62));
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), 1.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.50f, 0.12f, 0.88f, 0.0f));
		if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("alku_horizon")))
		{
			ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
		}
	}
}

void ASRDemoDirector::UpdateScene_PAM(double LocalT, float Bass, float Mid)
{
	// 104.00s .. 106.75s (2.75s): Exact PAM/OUTTAA.C Praxis Explosion over the visible horizon!
	//  - 0.00..0.38s: Brief full-screen white flash on BOOM1 detonation (wfade 63->0)
	//  - 0.25..1.85s: Horizon fully visible while fireball erupts at distant point & horizontal
	//                 blue-silver Praxis shockwave ring rushes straight toward the camera!
	//  - 1.80..2.65s: Approaching wave engulfs camera and whites out screen smoothly to pure white!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	const float Progress = FMath::Clamp(T / 2.60f, 0.0f, 1.0f);

	// Exact OUTTAA.C wfade envelope: sharp brief initial flash + smooth final engulfing whiteout!
	const float InitialFlash = FMath::Exp(-T * 10.5f);
	const float EndWhiteout = FMath::Pow(FMath::Clamp((T - 1.72f) / 0.85f, 0.0f, 1.0f), 1.85f);
	const float Flash = FMath::Clamp(FMath::Max(InitialFlash, EndWhiteout), 0.0f, 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 2.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), 1.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), Flash);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(Progress, 0.12f, 0.88f, 0.0f));
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamB"), FLinearColor(0.50f, Bass, Mid, 0.0f));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("alku_horizon")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_BegLogo(double LocalT, float Bass, float Mid)
{
	// 106.75s .. 116.07s (9.32s): SECOND REALITY metallic blue beast title emerging from whiteout!
	// Authentic U2.ASM + GLENZ/MAIN.C timing: MUSIC1 starts at 109.00s (LocalT=2.25s) while the title
	// stays on screen through both opening bass stabs, then wipes to black on the rising drum roll
	// (115.52..116.07s / M1 6.52..7.07s) right before the chessboard drops onto the M1 7.615s bass drop!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	// Exact BEG/BEG.C 128-frame @ 70Hz = 1.83s reveal from pure white!
	const float FlashDecay = FMath::Clamp(1.0f - (float)(LocalT / 1.83), 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((float)((9.32 - LocalT) / 0.55), 0.0f, 1.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 3.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeOut);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), FlashDecay * FlashDecay);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor((float)LocalT, Bass, 0.0f, 0.0f));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("beg_title")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

static float EvalDampedFloorBounceZ(float T, float StartHeight, float Gravity, float Restitution)
{
	// Analytical damped-gravity bounce matching GLENZ/MAIN.C (ya++; yy+=ya; if hit: ya = -ya*2/3)
	if (T <= 0.0f) return StartHeight;
	const float TFirst = FMath::Sqrt(2.0f * StartHeight / Gravity);
	if (T < TFirst)
	{
		return StartHeight - 0.5f * Gravity * T * T;
	}

	float Elapsed = TFirst;
	float V = Gravity * TFirst * Restitution;
	for (int32 Bounce = 0; Bounce < 7; ++Bounce)
	{
		const float BounceDur = 2.0f * V / Gravity;
		if (BounceDur < 0.04f)
		{
			return 0.0f;
		}
		if (T < Elapsed + BounceDur)
		{
			const float dt = T - Elapsed;
			return FMath::Max(0.0f, V * dt - 0.5f * Gravity * dt * dt);
		}
		Elapsed += BounceDur;
		V *= Restitution;
	}
	return 0.0f;
}

static FVector EvalGlenzJiggleScale(float BouncePhase, float T, float Energy, float PhaseOffset)
{
	// Authentic GLENZ/MAIN.C world-space spring-jello physics (jelloa -= jello/20; xscale=yscale=120+jello/30; zscale=120-jello/30)
	// Heavy vertical squash & horizontal bulge at floor impact (BouncePhase ~ 0 or 1), followed by
	// lively damped harmonic jelly ringing through the entire bounce arc + cross-axis wobble!
	const float ImpactSquash = FMath::Exp(-FMath::Min(BouncePhase, 1.0f - BouncePhase) * 14.0f) * 0.32f;
	const float RingOsc = FMath::Exp(-BouncePhase * 1.85f) * FMath::Cos(BouncePhase * TWO_PI * 2.75f) * (0.34f + Energy * 0.10f);
	const float ContinuousWobble = FMath::Sin(T * 10.5f + PhaseOffset) * 0.085f;
	const float Jello = FMath::Clamp(RingOsc + ImpactSquash + ContinuousWobble, -0.38f, 0.44f);

	// Independent cross-axis X/Y jelly slosh so the crystal feels super rubbery and alive from every angle!
	const float CrossSlosh = FMath::Sin(T * 14.2f + PhaseOffset * 1.7f) * (0.09f + FMath::Abs(Jello) * 0.25f);
	const float SZ = FMath::Clamp(1.0f - Jello, 0.56f, 1.44f);
	const float BaseHoriz = 1.0f / FMath::Sqrt(SZ);
	const float SX = BaseHoriz * (1.0f + CrossSlosh);
	const float SY = BaseHoriz * (1.0f - CrossSlosh);
	return FVector(SX, SY, SZ);
}

void ASRDemoDirector::UpdateScene_Glenz(double LocalT, float Bass, float Mid)
{
	// 116.07s .. 153.54s (37.47s, M1 7.07s .. 44.54s)
	// Exact GLENZ/MAIN.C sync:
	//  - LocalT = 0.000s (M1 7.070s): chessboard starts dropping from top
	//  - LocalT = 0.545s (M1 7.615s, Order 4 Row 0 MASSIVE BASS DROP): front edge SLAMS into bottom of screen!
	//  - LocalT = 0.545s .. 2.55s: authentic 2/3-restitution bounces settling flush on screen bottom
	//  - LocalT = 4.21s  (M1 11.28s, dis_getmframe()==333 / Order 5 Row 0): Glenz Crystal A drops in!
	//  - LocalT = 11.60s (M1 18.67s, Order 7 Row 0): Glenz Crystal B drops in!
	const float Fov = 60.0f;
	DemoCamera->SetWorldLocationAndRotation(FVector(-840.0f, 0.0f, 280.0f), FRotator(-13.4f, 0.0f, 0.0f));
	DemoCamera->SetFieldOfView(Fov);

	// Deep space starfield backdrop behind the 3D Glenz stage
	PositionScreenBackdrop(12000.0f, Fov);
	if (ScreenFXMat)
	{
		const float FadeOut = FMath::Clamp((float)((37.47 - LocalT) / 1.2), 0.0f, 1.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 0.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeOut);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.05f, 0.0f, 0.0f, 0.0f));
	}

	// Authentic GLENZ/MAIN.C dropping chessboard:
	//  - Gravity = 2*185 / (0.545^2) = 1245.7 -> TFirst = 0.545s (exact 38 frames @ 70Hz, hitting dead-on M1 7.615s bass drop!)
	//  - Restitution = 2/3 (0.667) -> 5-6 lively bounces matching GLENZ/MAIN.C ya = -ya*2/3
	//  - Both edges settle dead-flat at Z = 0 with the front edge flush across the entire bottom edge!
	const float FloorT = (float)LocalT;
	const float ZFront = EvalDampedFloorBounceZ(FloorT, 185.0f, 1245.7f, 0.667f);
	const float BackDropFrac = FMath::Clamp(1.0f - FloorT / 1.05f, 0.0f, 1.0f);
	const float ZBack = 210.0f * FMath::Pow(BackDropFrac, 1.60f) + ZFront * 0.12f;

	const float FloorCenterZ = 0.5f * (ZFront + ZBack);
	const float FloorPitchRad = FMath::Atan2(ZBack - ZFront, 890.0f);
	const float FloorPitchDeg = FMath::RadiansToDegrees(FloorPitchRad);
	const float ScaleX = 1.0f / FMath::Max(0.5f, FMath::Cos(FloorPitchRad));
	const float FadeOut = FMath::Clamp((float)((37.47 - LocalT) / 1.2), 0.0f, 1.0f);

	// Front edge (HalfD=445) at X = 35 - 445 = -410 sits 100% flush across the entire bottom edge when settled!
	GlenzFloorMesh->SetWorldLocationAndRotation(FVector(35.0f, 0.0f, FloorCenterZ), FRotator(FloorPitchDeg, 0.0f, 0.0f));
	GlenzFloorMesh->SetWorldScale3D(FVector(ScaleX, 1.0f, 1.0f));
	GlenzFloorMesh->SetVisibility(true);
	if (GlenzFloorMat)
	{
		GlenzFloorMat->SetScalarParameterValue(TEXT("Fade"), FadeOut);
		GlenzFloorMat->SetScalarParameterValue(TEXT("Bass"), Bass);
	}

	// Lighting
	KeyLight->SetIntensity(3.5f);
	KeyLight->SetLightColor(FLinearColor(0.85f, 0.94f, 1.0f));
	AccentLightA->SetWorldLocation(FVector(-120.0f, -260.0f, 320.0f));
	AccentLightA->SetLightColor(FLinearColor(0.20f, 0.65f, 1.0f));
	AccentLightA->SetIntensity(14000.0f * (1.0f + Bass * 0.5f));
	AccentLightB->SetWorldLocation(FVector(-120.0f, 260.0f, 280.0f));
	AccentLightB->SetLightColor(FLinearColor(1.0f, 0.22f, 0.65f));
	AccentLightB->SetIntensity(14000.0f * (1.0f + Mid * 0.5f));

	// Richly colored, semi-transparent, super-jiggly additive Glenz Crystal A (Electric Cobalt Blue / Deep Cyan)
	// World-space jelly squash/stretch applied on GlenzJiggleRootA AFTER local rotation on GlenzCrystalA!
	if (LocalT >= 4.21)
	{
		const float T = (float)(LocalT - 4.21);
		const float Entry = FMath::Clamp(T / 0.9f, 0.0f, 1.0f);
		const float BouncePhase = FMath::Fmod(T * 1.28f, 1.0f);
		const FVector JiggleScale = FMath::Lerp(FVector(1.0f), EvalGlenzJiggleScale(BouncePhase, T, Bass, 0.0f), Entry);
		// Keep bottom of squashed crystal resting cleanly on floor Z=0!
		const float BounceZ = 96.0f * JiggleScale.Z + 4.0f * BouncePhase * (1.0f - BouncePhase) * (95.0f + Bass * 20.0f);
		const float DropOffset = (1.0f - Entry) * (1.0f - Entry) * 440.0f;
		const float OrbitX = FMath::Cos(T * 0.80f) * 65.0f;
		const float OrbitY = FMath::Sin(T * 0.96f) * 115.0f;

		GlenzJiggleRootA->SetWorldLocationAndRotation(FVector(OrbitX, OrbitY, BounceZ + DropOffset), FRotator::ZeroRotator);
		GlenzJiggleRootA->SetWorldScale3D(JiggleScale * FadeOut);
		GlenzCrystalA->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(T * 78.0f, T * 112.0f, T * 54.0f));
		GlenzCrystalA->SetRelativeScale3D(FVector(1.0f));
		GlenzCrystalA->SetVisibility(true);
		if (GlenzMatA)
		{
			GlenzMatA->SetScalarParameterValue(TEXT("EmissiveBoost"), (0.38f + Bass * 0.14f) * FadeOut);
		}
	}

	// Second richly colored, super-jiggly additive Glenz Crystal B (Ruby Crimson / Fiery Amber-Gold)
	if (LocalT >= 11.60)
	{
		const float T = (float)(LocalT - 11.60);
		const float Entry = FMath::Clamp(T / 1.0f, 0.0f, 1.0f);
		const float BouncePhase = FMath::Fmod(T * 1.28f + 0.42f, 1.0f);
		const FVector JiggleScale = FMath::Lerp(FVector(1.0f), EvalGlenzJiggleScale(BouncePhase, T, Mid, 2.1f), Entry);
		const float BounceZ = 86.0f * JiggleScale.Z + 4.0f * BouncePhase * (1.0f - BouncePhase) * (100.0f + Mid * 20.0f);
		const float OrbitX = FMath::Cos(T * 0.80f + 1.8f) * 65.0f;
		const float OrbitY = FMath::Sin(T * 0.96f + 1.4f) * 105.0f;

		GlenzJiggleRootB->SetWorldLocationAndRotation(
			FVector(OrbitX, OrbitY, BounceZ + (1.0f - Entry) * (1.0f - Entry) * 440.0f),
			FRotator::ZeroRotator);
		GlenzJiggleRootB->SetWorldScale3D(JiggleScale * FadeOut);
		GlenzCrystalB->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(-T * 92.0f, T * 86.0f, -T * 68.0f));
		GlenzCrystalB->SetRelativeScale3D(FVector(1.0f));
		GlenzCrystalB->SetVisibility(true);
		if (GlenzMatB)
		{
			GlenzMatB->SetScalarParameterValue(TEXT("EmissiveBoost"), (0.38f + Mid * 0.14f) * FadeOut);
		}
	}
}

void ASRDemoDirector::UpdateScene_Tunneli(double LocalT, float Bass, float Mid)
{
	// 158.54s .. 173.31s (14.77s): Dotti-Tunneli — authentic TUNNELI/TUN10.PAS alternating bright/dark ring bands!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator(0.0f, 0.0f, FMath::Sin((float)LocalT * 0.85f) * 28.0f));
	DemoCamera->SetFieldOfView(72.0f);

	// Keep directional/point lights off so dark ring bands render genuinely dark against the black void!
	KeyLight->SetIntensity(0.04f);
	FillLight->SetIntensity(0.0f);
	AccentLightA->SetIntensity(0.0f);
	AccentLightB->SetIntensity(0.0f);

	const int32 NumRings = 64;
	const int32 DotsPerRing = 36;
	const int32 TotalDots = NumRings * DotsPerRing;

	if (OrbInstances->GetInstanceCount() != TotalDots)
	{
		OrbInstances->ClearInstances();
		TArray<FTransform> InitX;
		InitX.Init(FTransform::Identity, TotalDots);
		OrbInstances->AddInstances(InitX, false);
	}

	const float Fade = FMath::Min(FMath::Clamp((float)(LocalT / 0.7), 0.0f, 1.0f), FMath::Clamp((float)((14.77 - LocalT) / 0.8), 0.0f, 1.0f));
	const float Speed = 1450.0f;
	const float RingSpacing = 72.0f;
	const float MaxDepth = NumRings * RingSpacing;
	const float ScrollRings = (float)LocalT * (Speed / RingSpacing);

	for (int32 r = 0; r < NumRings; ++r)
	{
		// Persistent WorldRingId travels continuously toward the camera with each physical ring!
		const float RawRing = FMath::Fmod((float)r - ScrollRings, (float)NumRings);
		const float WrappedRing = (RawRing < 0.0f) ? (RawRing + (float)NumRings) : RawRing;
		const int32 WorldRingId = FMath::RoundToInt(WrappedRing + ScrollRings);

		const float Depth = WrappedRing * RingSpacing;
		const float ZNorm = Depth / MaxDepth; // 0=close, 1=far

		// Iconic Second Reality snaking tunnel curve!
		const float BendY = FMath::Sin((float)LocalT * 1.7f + ZNorm * 4.5f) * 380.0f * ZNorm * ZNorm;
		const float BendZ = FMath::Cos((float)LocalT * 1.35f + ZNorm * 3.8f) * 320.0f * ZNorm * ZNorm;
		const float Radius = 210.0f + FMath::Sin(ZNorm * 10.0f - (float)LocalT * 4.0f) * 26.0f + Bass * 22.0f;
		const float RingTwist = (float)LocalT * 1.2f + ZNorm * 3.2f;

		// Authentic TUNNELI/TUN10.PAS alternating brightness bands:
		// 6 bright icy silver-cyan rings alternating with 6 dramatically darker deep-indigo rings,
		// plus subtle odd/even ring shading for crisp depth perception!
		const bool bDarkBand = ((WorldRingId / 6) & 1) != 0;
		const float OddStep = (WorldRingId & 1) ? 1.0f : 0.74f;
		const float DepthAtten = FMath::Pow(1.0f - ZNorm, 1.55f);

		const FLinearColor BrightCol(0.84f, 0.93f, 1.0f);
		const FLinearColor DarkCol(0.22f, 0.34f, 0.58f);
		const FLinearColor Col = bDarkBand ? DarkCol : BrightCol;
		const float BandEmissive = bDarkBand ? 0.34f : 2.35f;
		const float Brightness = DepthAtten * BandEmissive * OddStep * (1.0f + Bass * 0.45f) * Fade;
		const float DotScale = (0.072f + 0.048f * (1.0f - ZNorm) + Bass * 0.015f) * (bDarkBand ? 0.88f : 1.05f) * Fade;

		for (int32 d = 0; d < DotsPerRing; ++d)
		{
			const float Ang = ((float)d / (float)DotsPerRing) * TWO_PI + RingTwist;
			const FVector Pos(Depth + 60.0f, BendY + FMath::Cos(Ang) * Radius, BendZ + FMath::Sin(Ang) * Radius);
			const int32 Idx = r * DotsPerRing + d;
			OrbInstances->UpdateInstanceTransform(Idx, FTransform(FRotator::ZeroRotator, Pos, FVector(DotScale)), false, false, true);
			OrbInstances->SetCustomDataValue(Idx, 0, Col.R * (bDarkBand ? 0.45f : 1.0f), false);
			OrbInstances->SetCustomDataValue(Idx, 1, Col.G * (bDarkBand ? 0.45f : 1.0f), false);
			OrbInstances->SetCustomDataValue(Idx, 2, Col.B * (bDarkBand ? 0.45f : 1.0f), false);
			OrbInstances->SetCustomDataValue(Idx, 3, Brightness, false);
		}
	}
	OrbInstances->MarkRenderStateDirty();
	OrbInstances->SetVisibility(true);
}

void ASRDemoDirector::UpdateScene_Techno(double LocalT, float Bass, float Mid)
{
	// 173.31s .. 212.00s (38.69s):
	// Phase A (0..18.46s): Concentric Moire Interference Circles!
	// Phase B (18.46..38.69s): Spinning Kaleidoscope Octagon & Strobe Bars!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float Phase = (LocalT < 18.46) ? 0.0f : 1.0f;
	const float FadeIn = FMath::Clamp((float)(LocalT / 0.5), 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((float)((38.69 - LocalT) / 0.6), 0.0f, 1.0f);
	const float TransitionFlash = FMath::Exp(-FMath::Abs((float)(LocalT - 18.46)) * 5.0f) * 0.75f;

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 4.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FMath::Min(FadeIn, FadeOut));
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), TransitionFlash);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(Phase, Bass, Mid, 0.0f));
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamB"), FLinearColor((float)(LocalT - 18.46), 0.0f, 0.0f, 0.0f));
}

void ASRDemoDirector::UpdateScene_Panic(double LocalT, float Bass, float Mid)
{
	// 212.00s .. 236.07s (24.07s): Iconic Panic Fakeout RGB Curtain & Collapse!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	// Collapse/shatter hits right on the ++ marker at LocalT = 18.53s (M1 116.53s)
	const float Collapse = FMath::Clamp((float)((LocalT - 18.53) / 3.8), 0.0f, 1.0f);
	const float FadeIn = FMath::Clamp((float)(LocalT / 0.5), 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((float)((24.07 - LocalT) / 1.2), 0.0f, 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 5.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FMath::Min(FadeIn, FadeOut));
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), FMath::Exp(-FMath::Abs((float)(LocalT - 18.53)) * 6.0f) * 0.6f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(Collapse, Bass, Mid, 0.0f));
}

void ASRDemoDirector::UpdateScene_Forest(double LocalT, float Bass, float Mid)
{
	// 236.07s .. 265.60s (29.53s): Emerald Raytraced Hills/Clouds with "ANOTHER WAY TO SCROLL"
	// mapped directly onto the 3D surface contours (POS1..3.DAT UV map + foreground leaf occlusion)!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float Fade = FMath::Min(FMath::Clamp((float)(LocalT / 1.2), 0.0f, 1.0f), FMath::Clamp((float)((29.53 - LocalT) / 1.2), 0.0f, 1.0f));
	// Authentic FOREST/READ2.PAS pause: hills fade in cleanly with no text for the first 3.5s,
	// then "ANOTHER WAY TO SCROLL" emerges smoothly from the upper-right crest and glides down the hills!
	// At ScrollOff = 0.76, the visible window wraps purely across the blank [0.76..1.00) U [0.00..0.023] region.
	const double ScrollT = FMath::Max(0.0, LocalT - 3.5);
	const float ScrollOff = FMath::Fmod((float)(0.76 + ScrollT * 0.038), 1.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 6.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), Fade);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(Bass, Mid, ScrollOff, 0.0f));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("forest_hills")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("forest_uv")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("AuxTex"), *Tex);
	}
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("forest_text")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("AuxTex2"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_Lens(double LocalT, float Bass, float Mid)
{
	// 265.60s .. 272.99s (7.39s): Marvel's glowing-eyed face + bouncing refracting crystal sphere!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	// Bouncy parabolic + horizontal ricochet trajectory!
	const float T = (float)LocalT;
	const float LX = 0.5f + 0.30f * FMath::Sin(T * 2.15f);
	const float Bounce = FMath::Abs(FMath::Sin(T * 2.95f));
	const float LY = 0.74f - 0.46f * Bounce;
	const float Radius = 0.175f + Bass * 0.018f;
	const float FadeIn = FMath::Clamp(T / 0.7f, 0.0f, 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 7.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeIn);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(LX, LY, Radius, Bass));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("lens_face")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_Rotozoomer(double LocalT, float Bass, float Mid)
{
	// 272.99s .. 311.75s (38.76s): Infinite 4K spinning/zooming tiled demon face!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	const float Angle = T * 1.15f + FMath::Sin(T * 0.65f) * 1.6f;
	const float Zoom = 1.65f + 1.25f * FMath::Sin(T * 0.92f) + 0.45f * FMath::Cos(T * 1.85f) - Bass * 0.16f;
	// Pure crisp affine rotozoomer (no spiral distortion; mipmapped trilinear lens_face + FXAA = zero blur!)
	const float Spiral = 0.0f;
	const float FadeOut = FMath::Clamp((float)((38.76 - LocalT) / 1.0), 0.0f, 1.0f);
	const float EntryFlash = FMath::Exp(-T * 5.0f) * 0.65f;

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 8.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeOut);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), EntryFlash);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(Angle, FMath::Max(0.28f, Zoom), Spiral, Bass));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("lens_face")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_Plasma(double LocalT, float Bass, float Mid)
{
	// 311.75s .. 348.68s (36.93s): Silky 4K HDR multi-palette interference plasma!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	const float Fade = FMath::Min(FMath::Clamp(T / 0.8f, 0.0f, 1.0f), FMath::Clamp((float)((36.93 - LocalT) / 1.0), 0.0f, 1.0f));
	const float PalettePhase = T * 0.11f; // smoothly traverses all 4 Second Reality plasma palettes

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 9.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), Fade);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(PalettePhase, Bass, Mid, 0.0f));
}

void ASRDemoDirector::UpdateScene_PlasmaCube(double LocalT, float Bass, float Mid)
{
	// 348.68s .. 378.21s (29.53s): 3D Tumbling Beveled Cube with live 4K Plasma Shader on every face!
	const float T = (float)LocalT;
	const float Fade = FMath::Min(FMath::Clamp(T / 0.8f, 0.0f, 1.0f), FMath::Clamp((float)((29.53 - LocalT) / 1.0), 0.0f, 1.0f));

	DemoCamera->SetWorldLocationAndRotation(FVector(-620.0f, 0.0f, 45.0f), FRotator(-4.2f, 0.0f, 0.0f));
	DemoCamera->SetFieldOfView(56.0f);
	PositionScreenBackdrop(12000.0f, 56.0f);

	if (ScreenFXMat)
	{
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 0.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), Fade);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	}

	const float Scale = (0.95f + Bass * 0.08f) * Fade;
	const FVector CubePos(FMath::Sin(T * 0.8f) * 38.0f, FMath::Cos(T * 0.95f) * 58.0f, 18.0f + FMath::Sin(T * 1.4f) * 28.0f);
	const FRotator CubeRot(T * 52.0f, T * 74.0f, T * 38.0f);

	PlasmaCubeMesh->SetWorldLocationAndRotation(CubePos, CubeRot);
	PlasmaCubeMesh->SetWorldScale3D(FVector(Scale));
	PlasmaCubeMesh->SetVisibility(true);

	if (PlasmaCubeMatDyn)
	{
		PlasmaCubeMatDyn->SetScalarParameterValue(TEXT("Time"), T);
		PlasmaCubeMatDyn->SetScalarParameterValue(TEXT("Bass"), Bass);
		PlasmaCubeMatDyn->SetScalarParameterValue(TEXT("PalettePhase"), T * 0.14f);
	}

	KeyLight->SetIntensity(4.5f);
	KeyLight->SetLightColor(FLinearColor(1.0f, 0.98f, 0.95f));
	KeyLight->SetRelativeRotation(FRotator(-28.0f, -38.0f, 0.0f));
	FillLight->SetIntensity(0.6f);
	AccentLightA->SetIntensity(0.0f);
	AccentLightB->SetIntensity(0.0f);
}

void ASRDemoDirector::UpdateScene_Dots(double LocalT, float Bass, float Mid)
{
	// 378.21s .. 415.13s (36.92s): Mini Vector Balls — 900 crisp retro low-res-pixel-sized dots morphing across 5 formations!
	const float T = (float)LocalT;
	const float Fade = FMath::Min(FMath::Clamp(T / 0.8f, 0.0f, 1.0f), FMath::Clamp((float)((36.92 - LocalT) / 1.0), 0.0f, 1.0f));

	KeyLight->SetIntensity(0.15f);
	FillLight->SetIntensity(0.0f);
	AccentLightA->SetIntensity(0.0f);
	AccentLightB->SetIntensity(0.0f);

	const float OrbitA = T * 0.42f;
	const FVector CamPos(-620.0f * FMath::Cos(OrbitA), -620.0f * FMath::Sin(OrbitA), 210.0f + FMath::Sin(T * 0.5f) * 65.0f);
	const FRotator CamRot = (FVector(0.0f, 0.0f, 35.0f) - CamPos).Rotation();
	DemoCamera->SetWorldLocationAndRotation(CamPos, CamRot);
	DemoCamera->SetFieldOfView(60.0f);

	const int32 N = 900;
	if (OrbInstances->GetInstanceCount() != N)
	{
		OrbInstances->ClearInstances();
		TArray<FTransform> InitX;
		InitX.Init(FTransform::Identity, N);
		OrbInstances->AddInstances(InitX, false);
	}

	// Formation selector & smooth blend (5 iconic formations!)
	const float StageF = FMath::Clamp(T / 7.2f, 0.0f, 4.99f);
	const int32 S0 = FMath::Clamp((int32)StageF, 0, 4);
	const int32 S1 = FMath::Min(S0 + 1, 4);
	const float Blend = FMath::SmoothStep(0.75f, 1.0f, StageF - S0);

	auto EvalFormation = [&](int32 Stage, int32 i) -> FVector
	{
		const float fi = (float)i;
		if (Stage == 0)
		{
			// 1. Gravity fountain bouncing off Z = -120 floor!
			const float DropT = FMath::Fmod(T * 1.45f + fi * 0.013f, 2.2f);
			const float Ang = fi * 2.39996f + T * 0.6f;
			const float R = 25.0f + DropT * 115.0f;
			const float Bounce = FMath::Abs(FMath::Sin(DropT * 2.85f)) * FMath::Exp(-DropT * 0.55f);
			return FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, -120.0f + Bounce * 360.0f);
		}
		else if (Stage == 1)
		{
			// 2. 30x30 undulating 3D sinusoidal wave carpet
			const int32 gx = i % 30;
			const int32 gy = i / 30;
			const float x = (gx - 14.5f) * 20.0f;
			const float y = (gy - 14.5f) * 20.0f;
			const float d = FMath::Sqrt(x * x + y * y);
			const float z = FMath::Sin(d * 0.032f - T * 4.2f) * (75.0f + Bass * 30.0f) + FMath::Cos(x * 0.025f + T * 2.0f) * 35.0f;
			return FVector(x, y, z + 20.0f);
		}
		else if (Stage == 2)
		{
			// 3. Double-helix 3D vortex spiral
			const float Strand = (i & 1) ? PI : 0.0f;
			const float u = fi / (float)N;
			const float Ang = u * 18.0f + T * 2.8f + Strand;
			const float R = 145.0f + FMath::Sin(u * 12.0f - T * 3.0f) * 45.0f;
			return FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, (u - 0.5f) * 460.0f + 30.0f);
		}
		else if (Stage == 3)
		{
			// 4. Spinning 3D spherical lattice / geodesic shell
			const float u = (fi + 0.5f) / (float)N;
			const float Phi = FMath::Acos(1.0f - 2.0f * u);
			const float Theta = fi * 2.399963f + T * 1.3f;
			const float R = 215.0f + FMath::Sin(Phi * 6.0f + T * 4.5f) * (28.0f + Bass * 25.0f);
			return FVector(R * FMath::Sin(Phi) * FMath::Cos(Theta), R * FMath::Sin(Phi) * FMath::Sin(Theta), R * FMath::Cos(Phi) + 30.0f);
		}
		else
		{
			// 5. 3D Torus Knot vortex
			const float u = (fi / (float)N) * TWO_PI * 3.0f + T * 1.6f;
			const float v = (fi * 0.37f) + T * 2.5f;
			const float R = 185.0f + 70.0f * FMath::Cos(v);
			return FVector(R * FMath::Cos(u), R * FMath::Sin(u), 75.0f * FMath::Sin(v) + FMath::Sin(u * 3.0f) * 55.0f + 30.0f);
		}
	};

	// 5x smaller crisp retro low-res-pixel-sized Mini Vector Balls (~2.3 cm diameter)
	const float OrbScale = (0.023f + Bass * 0.005f) * Fade;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P0 = EvalFormation(S0, i);
		const FVector P1 = (S0 == S1) ? P0 : EvalFormation(S1, i);
		const FVector Pos = FMath::Lerp(P0, P1, Blend);

		const float Hue = FMath::Fmod((float)i * 0.35f + T * 42.0f + Pos.Z * 0.25f, 360.0f);
		const FLinearColor Col = FLinearColor::MakeFromHSV8((uint8)(Hue * (255.0f / 360.0f)), 195, 255);
		const float Emissive = (1.9f + Bass * 1.4f) * Fade;

		OrbInstances->UpdateInstanceTransform(i, FTransform(FRotator::ZeroRotator, Pos, FVector(OrbScale)), false, false, true);
		OrbInstances->SetCustomDataValue(i, 0, Col.R, false);
		OrbInstances->SetCustomDataValue(i, 1, Col.G, false);
		OrbInstances->SetCustomDataValue(i, 2, Col.B, false);
		OrbInstances->SetCustomDataValue(i, 3, Emissive, false);
	}
	OrbInstances->MarkRenderStateDirty();
	OrbInstances->SetVisibility(true);
}

void ASRDemoDirector::UpdateScene_Water(double LocalT, float Bass, float Mid)
{
	// 417.63s .. 447.17s (29.54s): Iconic Raytraced Mirror Spheres & Water with MIEKKA.SCI sword
	// mapped directly onto the water ripples, chrome face, cheek, and shoulder via WAT1..3.DAT UV maps!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	const float Fade = FMath::Min(FMath::Clamp(T / 1.2f, 0.0f, 1.0f), FMath::Clamp((float)((29.54 - LocalT) / 1.2), 0.0f, 1.0f));
	// Exact WATER/DEMO.PAS & MUSIC1.S3M voice cue synchronization:
	//   - ord=88 row=16 (+1.87s): voice "10 seconds to transmission..."
	//   - ord=89 row=16..18 (+9.25s..10.99s): voice "Transmission..." + echo finishes!
	// Hold pure mirror spheres & water ripples with ZERO sword visible until 10.95s (ScrollOff=0.808 places
	// the visible window [0.808..1.027] just 1px before the sword tip at 0.028), then sweep the entire
	// flaming vine sword across water, chrome face, cheek, and shoulder from 10.95s..29.0s!
	const double ScrollT = FMath::Max(0.0, LocalT - 10.95);
	const float ScrollOff = FMath::Fmod((float)(0.808 + ScrollT * 0.0415), 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 10.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), Fade);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(ScrollOff, Bass, Mid, 0.0f));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("water_bg")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
	if (TObjectPtr<UTexture2D>* Aux = Textures.Find(TEXT("water_uv")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("AuxTex"), *Aux);
	}
	if (TObjectPtr<UTexture2D>* Aux2 = Textures.Find(TEXT("water_sword_strip")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("AuxTex2"), *Aux2);
	}
}

void ASRDemoDirector::UpdateScene_Comanche(double LocalT, float Bass, float Mid)
{
	// 444.67s .. 474.20s (29.53s): 3D Sinusfield / Comanche Voxel Valley Flythrough!
	const float T = (float)LocalT;
	const float Fov = 68.0f;

	// Dynamic banking aircraft camera swooping low through the glowing undulating canyon!
	const float BankRoll = FMath::Sin(T * 0.65f) * 14.0f;
	const float YawSway = FMath::Cos(T * 0.48f) * 9.0f;
	const float CamZ = 210.0f + FMath::Sin(T * 1.1f) * 55.0f;
	DemoCamera->SetWorldLocationAndRotation(FVector(0.0f, FMath::Sin(T * 0.52f) * 140.0f, CamZ), FRotator(-11.0f, YawSway, BankRoll));
	DemoCamera->SetFieldOfView(Fov);

	PositionScreenBackdrop(18000.0f, Fov);
	if (ScreenFXMat)
	{
		const float Fade = FMath::Min(FMath::Clamp(T / 1.0f, 0.0f, 1.0f), FMath::Clamp((float)((29.53 - LocalT) / 1.0), 0.0f, 1.0f));
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 13.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), Fade);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.0f, 1.0f, 0.55f, 0.0f));
		if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("coman_sky")))
		{
			ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
		}
	}

	KeyLight->SetIntensity(2.1f);
	KeyLight->SetLightColor(FLinearColor(1.0f, 0.80f, 0.55f));
	KeyLight->SetRelativeRotation(FRotator(-14.0f, -35.0f, 0.0f));
	FillLight->SetIntensity(0.75f);
	FillLight->SetLightColor(FLinearColor(0.22f, 0.48f, 1.0f));

	UpdateComancheHeightfield(LocalT, Bass);
	ComancheMesh->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	ComancheMesh->SetVisibility(true);
}

void ASRDemoDirector::UpdateScene_JPLogo(double LocalT, float Bass, float Mid)
{
	// 474.20s .. 496.00s (21.80s): Ice Kingdom Valkyrie Jelly Picture Drop & Wobble!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	// Drop from top over first 0.85s, then elastic damped jelly wobble!
	const float DropFrac = FMath::Clamp(T / 0.85f, 0.0f, 1.0f);
	const float DropY = (1.0f - DropFrac * DropFrac) * 1.15f;
	const float PostT = FMath::Max(0.0f, T - 0.85f);
	const float WobbleAmp = (T < 0.85f) ? 0.0f : (0.14f * FMath::Exp(-PostT * 0.24f) + Bass * 0.025f);
	const float WobblePhase = PostT * 8.5f;
	// Classic bright white flash fadeout into U2E 3D City!
	const float FlashOut = FMath::Clamp((T - 19.5f) / 2.2f, 0.0f, 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 11.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), 1.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), FlashOut * FlashOut);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(DropY, WobbleAmp, WobblePhase, Bass));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("jplogo_ice")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_U2E(double LocalT, float Bass, float Mid)
{
	// 496.00s .. 561.00s (65.00s): THE CROWN JEWEL — Original 57-object, 1,801-frame 3D Vector City Flythrough!
	const double SceneDur = 65.00;
	const double FrameF = FMath::Clamp(LocalT / SceneDur, 0.0, 1.0) * FMath::Max(1, U2EData.Frames.Num() - 1);

	KeyLight->SetIntensity(4.2f);
	KeyLight->SetLightColor(FLinearColor(1.0f, 0.90f, 0.78f));
	KeyLight->SetRelativeRotation(FRotator(-32.0f, -40.0f, 0.0f));
	FillLight->SetIntensity(1.85f);
	FillLight->SetLightColor(FLinearColor(0.30f, 0.55f, 1.0f));

	ApplyVISUFrame(U2EData, U2EMeshes, FrameF, 0.020f, true);

	if (ScreenFXMat)
	{
		// Authentic VISU/C/U2E.C background: vid_clear255() with pal[255]=(0,0,0) = pure solid black!
		// Keeps the city roads between sidewalks jet-black with zero stars showing through, while
		// preserving the bright white entry and exit flashes (applied after Fade in M_SR_ScreenFX).
		const float EntryFlash = FMath::Clamp(1.0f - (float)(LocalT / 1.1), 0.0f, 1.0f);
		const float ExitFlash = FMath::Clamp((float)((LocalT - 63.8) / 1.1), 0.0f, 1.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 0.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
		ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), 0.0f);
		ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), FMath::Max(EntryFlash * EntryFlash, ExitFlash * ExitFlash));
		ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void ASRDemoDirector::UpdateScene_EndLogo(double LocalT, float Bass, float Mid)
{
	// 561.00s .. 577.00s (16.00s): Iconic Future Crew Metallic Hex Nuts Finale!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	const float T = (float)LocalT;
	const float FlashDecay = FMath::Clamp(1.0f - T / 1.2f, 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((float)((16.0 - LocalT) / 1.5), 0.0f, 1.0f);

	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 12.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), T);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), FadeOut);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), FlashDecay * FlashDecay);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(T, Bass, 0.0f, 0.0f));
	if (TObjectPtr<UTexture2D>* Tex = Textures.Find(TEXT("end_nuts")))
	{
		ScreenFXMat->SetTextureParameterValue(TEXT("MainTex"), *Tex);
	}
}

void ASRDemoDirector::UpdateScene_Credits(double LocalT, float Bass, float Mid)
{
	// 577.00s .. 649.00s (72.00s): Starfield backdrop + all 21 authentic credit cards drawn by SRHUD!
	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);
	PositionScreenBackdrop(250.0f, 65.0f);

	if (!ScreenFXMat) return;
	ScreenFXMat->SetScalarParameterValue(TEXT("Mode"), 0.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Time"), (float)LocalT);
	ScreenFXMat->SetScalarParameterValue(TEXT("Fade"), 1.0f);
	ScreenFXMat->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	ScreenFXMat->SetVectorParameterValue(TEXT("ParamA"), FLinearColor(0.18f, Bass, 0.0f, 0.0f));
}

void ASRDemoDirector::UpdateScene_EndScrl(double LocalT, float Bass, float Mid)
{
	// 649.00s .. 748.00s (99.00s): 3D Parallax Starfield + 380-line authentic Assembly '93 End Scroller!
	const float T = (float)LocalT;
	const float Fade = FMath::Min(FMath::Clamp(T / 1.8f, 0.0f, 1.0f), FMath::Clamp((float)((99.0 - LocalT) / 4.0), 0.0f, 1.0f));

	DemoCamera->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	DemoCamera->SetFieldOfView(65.0f);

	const int32 NumStars = 650;
	if (OrbInstances->GetInstanceCount() != NumStars)
	{
		OrbInstances->ClearInstances();
		TArray<FTransform> InitX;
		InitX.Init(FTransform::Identity, NumStars);
		OrbInstances->AddInstances(InitX, false);
	}

	for (int32 i = 0; i < NumStars; ++i)
	{
		// Deterministic golden-ratio star distribution drifting gracefully toward camera
		const float H1 = FMath::Frac(FMath::Sin((float)i * 12.9898f) * 43758.5453f);
		const float H2 = FMath::Frac(FMath::Sin((float)i * 78.233f) * 29713.1234f);
		const float H3 = FMath::Frac(FMath::Sin((float)i * 39.425f) * 65123.7891f);
		const float RawX = FMath::Fmod(H3 * 4500.0f - T * (90.0f + H1 * 120.0f), 4500.0f);
		const float Depth = (RawX < 0.0f ? RawX + 4500.0f : RawX) + 180.0f;
		const float Y = (H1 * 2.0f - 1.0f) * 2600.0f;
		const float Z = (H2 * 2.0f - 1.0f) * 1500.0f;
		const float Twinkle = 0.65f + 0.35f * FMath::Sin(T * (2.0f + H1 * 4.0f) + (float)i);
		const float StarScale = (0.045f + 0.055f * (1.0f - Depth / 4680.0f)) * Fade;

		OrbInstances->UpdateInstanceTransform(i, FTransform(FRotator::ZeroRotator, FVector(Depth, Y, Z), FVector(StarScale)), false, false, true);
		OrbInstances->SetCustomDataValue(i, 0, 0.78f + 0.22f * H1, false);
		OrbInstances->SetCustomDataValue(i, 1, 0.85f + 0.15f * H2, false);
		OrbInstances->SetCustomDataValue(i, 2, 1.0f, false);
		OrbInstances->SetCustomDataValue(i, 3, 2.2f * Twinkle * Fade, false);
	}
	OrbInstances->MarkRenderStateDirty();
	OrbInstances->SetVisibility(true);
}

void ASRDemoDirector::CaptureVerificationScreenshotIfRequested()
{
	if (!bCaptureTourActive || !AudioEngine) return;

	// Key iconic timestamps to capture and inspect visually (updated to exact MUSIC0.S3M cues!)
	static const struct { double TimeSec; const TCHAR* Filename; } Shots[] = {
		{  27.0, TEXT("sr_00a_alku_assembly93.png") },
		{  33.0, TEXT("sr_00_alku_dolby.png") },
		{  49.0, TEXT("sr_01_alku_horizon.png") },
		{  93.5, TEXT("sr_02_u2a_spaceships.png") },
		{ 104.75, TEXT("sr_03a_pam_distant.png") },
		{ 105.65, TEXT("sr_03b_pam_approaching.png") },
		{ 110.5, TEXT("sr_04_beg_title.png") },
		{ 117.7, TEXT("sr_05a_glenz_bounce.png") },
		{ 140.5, TEXT("sr_05_glenz_crystals.png") },
		{ 167.5, TEXT("sr_06_tunneli_dots.png") },
		{ 184.5, TEXT("sr_07a_techno_circles.png") },
		{ 200.5, TEXT("sr_07b_techno_flower.png") },
		{ 222.0, TEXT("sr_07c_panic_color.png") },
		{ 238.5, TEXT("sr_07d0_forest_pause.png") },
		{ 251.5, TEXT("sr_07d_forest_mapped.png") },
		{ 271.0, TEXT("sr_08_lens_crystal.png") },
		{ 285.0, TEXT("sr_08b_rotozoomer.png") },
		{ 327.5, TEXT("sr_09_plasma_4k.png") },
		{ 364.5, TEXT("sr_10_plasma_cube.png") },
		{ 392.0, TEXT("sr_10b_dots_mini.png") },
		{ 424.0, TEXT("sr_11a_water_wait.png") },
		{ 436.5, TEXT("sr_11_water_sword.png") },
		{ 460.5, TEXT("sr_12_comanche_3d.png") },
		{ 482.0, TEXT("sr_12b_jplogo_ice.png") },
		{ 512.0, TEXT("sr_13a_u2e_trees.png") },
		{ 527.5, TEXT("sr_13_u2e_city.png") },
		{ 555.0, TEXT("sr_13b_u2e_fc_logo.png") },
		{ 570.5, TEXT("sr_14_end_nuts.png") },
		{ 595.0, TEXT("sr_15_credits.png") },
	};
	static constexpr int32 NumShots = UE_ARRAY_COUNT(Shots);

	if (CaptureTourStep >= NumShots)
	{
		if (CaptureTourWaitFrames <= 0)
		{
			UKismetSystemLibrary::QuitGame(GetWorld(), UGameplayStatics::GetPlayerController(GetWorld(), 0), EQuitPreference::Quit, true);
		}
		else
		{
			CaptureTourWaitFrames--;
		}
		return;
	}

	if (CaptureTourWaitFrames == 25)
	{
		AudioEngine->SeekTo(Shots[CaptureTourStep].TimeSec);
	}

	CaptureTourWaitFrames--;
	if (CaptureTourWaitFrames == 5)
	{
		const FString OutPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("VerifyShots"), Shots[CaptureTourStep].Filename);
		FScreenshotRequest::RequestScreenshot(OutPath, false, false);
		UE_LOG(LogSecondReality, Log, TEXT("Captured verification screenshot: %s"), *OutPath);
	}
	else if (CaptureTourWaitFrames <= 0)
	{
		CaptureTourStep++;
		CaptureTourWaitFrames = 25;
	}
}

void ASRDemoDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (OsdFlashTimer > 0.0f)
	{
		OsdFlashTimer = FMath::Max(0.0f, OsdFlashTimer - DeltaTime);
	}

	if (AudioEngine)
	{
		AudioEngine->TickAudio(DeltaTime);
	}

	CaptureVerificationScreenshotIfRequested();

	const double T = GetCurrentTimeSec();
	CurrentSceneIdx = SRTimeline::FindSceneIndex(T);
	const FSRSceneInfo& Info = SRTimeline::Scenes[CurrentSceneIdx];
	const double LocalT = FMath::Max(0.0, T - Info.StartSec);

	const float Bass = GetBassEnergy();
	const float Mid = GetMidEnergy();

	if (ScreenFXMat)
	{
		ScreenFXMat->SetScalarParameterValue(TEXT("GlobalTime"), (float)T);
		ScreenFXMat->SetScalarParameterValue(TEXT("Bass"), Bass);
		ScreenFXMat->SetScalarParameterValue(TEXT("Mid"), Mid);
	}

	HideAllSceneGroups();

	switch (Info.Id)
	{
	case ESRSceneId::Alku:       UpdateScene_Alku(LocalT, Bass, Mid); break;
	case ESRSceneId::U2A:        UpdateScene_U2A(LocalT, Bass, Mid); break;
	case ESRSceneId::PAM:        UpdateScene_PAM(LocalT, Bass, Mid); break;
	case ESRSceneId::BegLogo:    UpdateScene_BegLogo(LocalT, Bass, Mid); break;
	case ESRSceneId::Glenz:      UpdateScene_Glenz(LocalT, Bass, Mid); break;
	case ESRSceneId::Tunneli:    UpdateScene_Tunneli(LocalT, Bass, Mid); break;
	case ESRSceneId::Techno:     UpdateScene_Techno(LocalT, Bass, Mid); break;
	case ESRSceneId::Panic:      UpdateScene_Panic(LocalT, Bass, Mid); break;
	case ESRSceneId::Forest:     UpdateScene_Forest(LocalT, Bass, Mid); break;
	case ESRSceneId::Lens:       UpdateScene_Lens(LocalT, Bass, Mid); break;
	case ESRSceneId::Rotozoomer: UpdateScene_Rotozoomer(LocalT, Bass, Mid); break;
	case ESRSceneId::Plasma:     UpdateScene_Plasma(LocalT, Bass, Mid); break;
	case ESRSceneId::PlasmaCube: UpdateScene_PlasmaCube(LocalT, Bass, Mid); break;
	case ESRSceneId::Dots:       UpdateScene_Dots(LocalT, Bass, Mid); break;
	case ESRSceneId::Water:      UpdateScene_Water(LocalT, Bass, Mid); break;
	case ESRSceneId::Comanche:   UpdateScene_Comanche(LocalT, Bass, Mid); break;
	case ESRSceneId::JPLogo:     UpdateScene_JPLogo(LocalT, Bass, Mid); break;
	case ESRSceneId::U2E:        UpdateScene_U2E(LocalT, Bass, Mid); break;
	case ESRSceneId::EndLogo:    UpdateScene_EndLogo(LocalT, Bass, Mid); break;
	case ESRSceneId::Credits:    UpdateScene_Credits(LocalT, Bass, Mid); break;
	case ESRSceneId::EndScrl:    UpdateScene_EndScrl(LocalT, Bass, Mid); break;
	default: break;
	}

	LastSceneIdx = CurrentSceneIdx;
}

void ASRDemoDirector::TogglePause()
{
	if (AudioEngine) AudioEngine->TogglePause();
	OsdFlashTimer = 2.5f;
}

void ASRDemoDirector::NextScene()
{
	const int32 NextIdx = (CurrentSceneIdx + 1) % SRTimeline::NumScenes;
	JumpToScene(NextIdx);
}

void ASRDemoDirector::PrevScene()
{
	const int32 PrevIdx = (CurrentSceneIdx - 1 + SRTimeline::NumScenes) % SRTimeline::NumScenes;
	JumpToScene(PrevIdx);
}

void ASRDemoDirector::JumpToScene(int32 SceneIndex)
{
	const int32 Clamped = FMath::Clamp(SceneIndex, 0, SRTimeline::NumScenes - 1);
	if (AudioEngine)
	{
		AudioEngine->SeekTo(SRTimeline::Scenes[Clamped].StartSec + 0.02);
	}
	OsdFlashTimer = 2.8f;
}

void ASRDemoDirector::RestartDemo()
{
	JumpToScene(0);
}

void ASRDemoDirector::ToggleOSD()
{
	bShowOSD = !bShowOSD;
	OsdFlashTimer = 0.0f;
}

double ASRDemoDirector::GetCurrentTimeSec() const
{
	return AudioEngine ? AudioEngine->GetPlaybackTimeSec() : 0.0;
}

bool ASRDemoDirector::IsPaused() const
{
	return AudioEngine ? AudioEngine->IsPaused() : false;
}

float ASRDemoDirector::GetBassEnergy() const
{
	return AudioEngine ? AudioEngine->GetBassEnergy() : 0.0f;
}

float ASRDemoDirector::GetMidEnergy() const
{
	return AudioEngine ? AudioEngine->GetMidEnergy() : 0.0f;
}

UTexture2D* ASRDemoDirector::GetCreditTexture(int32 CardIndex) const
{
	return CreditTextures.IsValidIndex(CardIndex) ? CreditTextures[CardIndex].Get() : nullptr;
}

UTexture2D* ASRDemoDirector::GetCrayonRemasterTexture() const
{
	if (const TObjectPtr<UTexture2D>* Found = Textures.Find(TEXT("crayon_remaster")))
	{
		return Found->Get();
	}
	return nullptr;
}
