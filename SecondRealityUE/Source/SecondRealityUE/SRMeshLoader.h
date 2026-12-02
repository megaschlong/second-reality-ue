#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

struct FSR3DObjectMesh
{
	uint32 ObjId = 0;
	bool bIsGouraudObject = false;
	TArray<FVector> Vertices;       // Already in UE5 coords (scaled)
	TArray<int32> Triangles;        // Winding corrected for UE5
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> VertexColors;
};

struct FSR3DMatrix
{
	float M[9]; // row-major 3x3 VISU matrix
	float X, Y, Z;
};

struct FSR3DActiveObj
{
	uint32 ObjIdx = 0;
	FSR3DMatrix Mat;
};

struct FSR3DFrame
{
	float FovDeg = 60.0f;
	FSR3DMatrix CamMat;
	TArray<FSR3DActiveObj> Active;
};

struct FSR3DSceneData
{
	TArray<FSR3DObjectMesh> Objects;
	TArray<FSR3DFrame> Frames;
	bool bLoaded = false;

	bool LoadFromFile(const FString& RelativePathFromData, float WorldScale = 0.02f, const TSet<int32>* AllowedGouraudIndices = nullptr);

	// Convert VISU point (x,y,z) -> UE5 (z, x, -y) * Scale
	static FVector VisuToUE(float VX, float VY, float VZ, float Scale)
	{
		return FVector(VZ * Scale, VX * Scale, -VY * Scale);
	}

	// Convert VISU 3x3 + T into a UE5 FTransform (for object-to-world)
	static FTransform VisuObjMatrixToUETransform(const FSR3DMatrix& M, float Scale);

	// Convert VISU world-to-camera matrix into UE5 Camera World Location + Rotation
	static void VisuCamMatrixToUE(const FSR3DMatrix& CamM, float Scale, FVector& OutLoc, FRotator& OutRot);
};
