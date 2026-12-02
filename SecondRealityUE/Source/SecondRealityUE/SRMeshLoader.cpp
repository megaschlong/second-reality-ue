#include "SRMeshLoader.h"
#include "SRTextureLoader.h"
#include "SecondRealityUE.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static FMatrix VisuRot3x3ToUERotMatrix(const float M[9])
{
	// Basis conversion C: u = (v.z, v.x, -v.y)
	// Let eX_ue = (1,0,0) -> v = (0,0,1) -> R*v = (M[2], M[5], M[8]) -> C(R*v) = (M[8], M[2], -M[5])
	// Let eY_ue = (0,1,0) -> v = (1,0,0) -> R*v = (M[0], M[3], M[6]) -> C(R*v) = (M[6], M[0], -M[3])
	// Let eZ_ue = (0,0,1) -> v = (0,-1,0)-> R*v = (-M[1],-M[4],-M[7])-> C(R*v) = (-M[7],-M[1], M[4])
	FVector AxisX(M[8], M[2], -M[5]);
	FVector AxisY(M[6], M[0], -M[3]);
	FVector AxisZ(-M[7], -M[1], M[4]);

	// Guard against degenerate zero matrices on initial frames
	if (AxisX.SizeSquared() < 1e-6f || AxisY.SizeSquared() < 1e-6f || AxisZ.SizeSquared() < 1e-6f)
	{
		return FMatrix::Identity;
	}
	return FMatrix(AxisX, AxisY, AxisZ, FVector::ZeroVector);
}

FTransform FSR3DSceneData::VisuObjMatrixToUETransform(const FSR3DMatrix& M, float Scale)
{
	FMatrix Mat = VisuRot3x3ToUERotMatrix(M.M);
	FVector Loc = VisuToUE(M.X, M.Y, M.Z, Scale);
	Mat.SetOrigin(Loc);
	return FTransform(Mat);
}

void FSR3DSceneData::VisuCamMatrixToUE(const FSR3DMatrix& CamM, float Scale, FVector& OutLoc, FRotator& OutRot)
{
	// CamM is world->camera: P_cam = R * P_world + T
	// Rows of R are camera Right (+X), Down (+Y), Forward (+Z) in VISU world space.
	FVector R0(CamM.M[0], CamM.M[1], CamM.M[2]);
	FVector R1(CamM.M[3], CamM.M[4], CamM.M[5]);
	FVector R2(CamM.M[6], CamM.M[7], CamM.M[8]);

	if (R0.SizeSquared() < 1e-6f || R1.SizeSquared() < 1e-6f || R2.SizeSquared() < 1e-6f)
	{
		OutLoc = FVector::ZeroVector;
		OutRot = FRotator::ZeroRotator;
		return;
	}

	// P_world_cam = -R^T * T (exact when R is orthonormal)
	// Since R_cam rows can have slight fixed-point drift, invert 3x3 properly:
	const double Det =
		(double)CamM.M[0] * ((double)CamM.M[4] * CamM.M[8] - (double)CamM.M[5] * CamM.M[7]) -
		(double)CamM.M[1] * ((double)CamM.M[3] * CamM.M[8] - (double)CamM.M[5] * CamM.M[6]) +
		(double)CamM.M[2] * ((double)CamM.M[3] * CamM.M[7] - (double)CamM.M[4] * CamM.M[6]);

	double WX = 0.0, WY = 0.0, WZ = 0.0;
	if (FMath::Abs(Det) > 1e-5)
	{
		// R^T * (-T) is accurate for orthonormal, use true inverse for robustness
		const double InvDet = 1.0 / Det;
		const double Inv00 = ((double)CamM.M[4] * CamM.M[8] - (double)CamM.M[5] * CamM.M[7]) * InvDet;
		const double Inv01 = ((double)CamM.M[2] * CamM.M[7] - (double)CamM.M[1] * CamM.M[8]) * InvDet;
		const double Inv02 = ((double)CamM.M[1] * CamM.M[5] - (double)CamM.M[2] * CamM.M[4]) * InvDet;
		const double Inv10 = ((double)CamM.M[5] * CamM.M[6] - (double)CamM.M[3] * CamM.M[8]) * InvDet;
		const double Inv11 = ((double)CamM.M[0] * CamM.M[8] - (double)CamM.M[2] * CamM.M[6]) * InvDet;
		const double Inv12 = ((double)CamM.M[2] * CamM.M[3] - (double)CamM.M[0] * CamM.M[5]) * InvDet;
		const double Inv20 = ((double)CamM.M[3] * CamM.M[7] - (double)CamM.M[4] * CamM.M[6]) * InvDet;
		const double Inv21 = ((double)CamM.M[1] * CamM.M[6] - (double)CamM.M[0] * CamM.M[7]) * InvDet;
		const double Inv22 = ((double)CamM.M[0] * CamM.M[4] - (double)CamM.M[1] * CamM.M[3]) * InvDet;

		WX = -(Inv00 * CamM.X + Inv01 * CamM.Y + Inv02 * CamM.Z);
		WY = -(Inv10 * CamM.X + Inv11 * CamM.Y + Inv12 * CamM.Z);
		WZ = -(Inv20 * CamM.X + Inv21 * CamM.Y + Inv22 * CamM.Z);
	}

	OutLoc = VisuToUE((float)WX, (float)WY, (float)WZ, Scale);

	// Camera axes in UE5 world space:
	// UE Forward (+X) = C(+Z_cam) = C(R2)
	// UE Right   (+Y) = C(+X_cam) = C(R0)
	// UE Up      (+Z) = C(-Y_cam) = C(-R1)
	FVector FwdUE = FVector(R2.Z, R2.X, -R2.Y).GetSafeNormal();
	FVector RightUE = FVector(R0.Z, R0.X, -R0.Y).GetSafeNormal();
	FVector UpUE = FVector(-R1.Z, -R1.X, R1.Y).GetSafeNormal();

	// Re-orthogonalize cleanly
	RightUE = FVector::CrossProduct(UpUE, FwdUE).GetSafeNormal();
	UpUE = FVector::CrossProduct(FwdUE, RightUE).GetSafeNormal();

	FMatrix CamBasis(FwdUE, RightUE, UpUE, FVector::ZeroVector);
	OutRot = CamBasis.Rotator();
}

bool FSR3DSceneData::LoadFromFile(const FString& RelativePathFromData, float WorldScale, const TSet<int32>* AllowedGouraudIndices)
{
	const FString FullPath = FPaths::Combine(FSRTextureLoader::GetDataRootDir(), RelativePathFromData);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath))
	{
		UE_LOG(LogSecondReality, Error, TEXT("Failed to load SR3D file: %s"), *FullPath);
		return false;
	}

	const uint8* Ptr = Bytes.GetData();
	const uint8* End = Ptr + Bytes.Num();
	auto ReadBytes = [&](void* Dst, size_t Sz) -> bool
	{
		if (Ptr + Sz > End) return false;
		FMemory::Memcpy(Dst, Ptr, Sz);
		Ptr += Sz;
		return true;
	};

	char Magic[4];
	uint32 NumObjects = 0, NumFrames = 0;
	if (!ReadBytes(Magic, 4) || FMemory::Memcmp(Magic, "SR3D", 4) != 0)
	{
		UE_LOG(LogSecondReality, Error, TEXT("Invalid SR3D magic: %s"), *FullPath);
		return false;
	}
	if (!ReadBytes(&NumObjects, 4) || !ReadBytes(&NumFrames, 4)) return false;

	uint8 Palette[768];
	if (!ReadBytes(Palette, 768)) return false;

	Objects.Reset();
	Objects.Reserve(NumObjects);

	for (uint32 i = 0; i < NumObjects; ++i)
	{
		uint32 ObjId = 0, NumVerts = 0, NumTris = 0;
		if (!ReadBytes(&ObjId, 4) || !ReadBytes(&NumVerts, 4) || !ReadBytes(&NumTris, 4)) return false;

		TArray<FVector3f> RawVerts;
		RawVerts.SetNumUninitialized(NumVerts);
		if (NumVerts > 0 && !ReadBytes(RawVerts.GetData(), NumVerts * 12)) return false;

		TArray<uint32> RawTris;
		RawTris.SetNumUninitialized(NumTris * 3);
		if (NumTris > 0 && !ReadBytes(RawTris.GetData(), NumTris * 12)) return false;

		TArray<uint8> RawCols;
		RawCols.SetNumUninitialized(NumTris * 4);
		if (NumTris > 0 && !ReadBytes(RawCols.GetData(), NumTris * 4)) return false;

		const bool bAllowGouraudForObj = (!AllowedGouraudIndices) || AllowedGouraudIndices->Contains((int32)i);

		// Precompute smooth area-weighted vertex normals for Gouraud-shaded polygons (VISU flag 0x10 = F_GOURAUD)
		// on permitted meshes (e.g., U2E spaceship s01 & Future Crew 3D logo, U2A space fleet), while keeping
		// U2E buildings, ground, and trees strictly flat-shaded!
		TArray<FVector> SmoothNormals;
		SmoothNormals.Init(FVector::ZeroVector, NumVerts);
		bool bObjHasGouraud = false;
		if (bAllowGouraudForObj)
		{
			for (uint32 t = 0; t < NumTris; ++t)
			{
				const uint8 Flags = RawCols[t * 4 + 3];
				if ((Flags & 16) == 0) continue;
				bObjHasGouraud = true;

				const uint32 I0 = RawTris[t * 3 + 0];
				const uint32 I1 = RawTris[t * 3 + 1];
				const uint32 I2 = RawTris[t * 3 + 2];
				if (I0 >= NumVerts || I1 >= NumVerts || I2 >= NumVerts) continue;

				const FVector V0 = VisuToUE(RawVerts[I0].X, RawVerts[I0].Y, RawVerts[I0].Z, WorldScale);
				const FVector V1 = VisuToUE(RawVerts[I1].X, RawVerts[I1].Y, RawVerts[I1].Z, WorldScale);
				const FVector V2 = VisuToUE(RawVerts[I2].X, RawVerts[I2].Y, RawVerts[I2].Z, WorldScale);
				// Area-weighted normal (matching left-handed UE5 winding V0, V2, V1)
				const FVector AreaN = FVector::CrossProduct(V2 - V0, V1 - V0);
				SmoothNormals[I0] += AreaN;
				SmoothNormals[I1] += AreaN;
				SmoothNormals[I2] += AreaN;
			}
			for (uint32 v = 0; v < NumVerts; ++v)
			{
				SmoothNormals[v] = SmoothNormals[v].GetSafeNormal();
			}
		}

		// Build triangles: flat face normal for buildings/ground/trees, smooth vertex normals for permitted F_GOURAUD meshes!
		FSR3DObjectMesh Mesh;
		Mesh.ObjId = ObjId;
		Mesh.bIsGouraudObject = bObjHasGouraud;
		Mesh.Vertices.Reserve(NumTris * 3);
		Mesh.Triangles.Reserve(NumTris * 3);
		Mesh.Normals.Reserve(NumTris * 3);
		Mesh.UVs.Reserve(NumTris * 3);
		Mesh.VertexColors.Reserve(NumTris * 3);

		for (uint32 t = 0; t < NumTris; ++t)
		{
			const uint32 I0 = RawTris[t * 3 + 0];
			const uint32 I1 = RawTris[t * 3 + 1];
			const uint32 I2 = RawTris[t * 3 + 2];
			if (I0 >= NumVerts || I1 >= NumVerts || I2 >= NumVerts) continue;

			const FVector V0 = VisuToUE(RawVerts[I0].X, RawVerts[I0].Y, RawVerts[I0].Z, WorldScale);
			const FVector V1 = VisuToUE(RawVerts[I1].X, RawVerts[I1].Y, RawVerts[I1].Z, WorldScale);
			const FVector V2 = VisuToUE(RawVerts[I2].X, RawVerts[I2].Y, RawVerts[I2].Z, WorldScale);

			// Reverse winding for left-handed UE5
			const FVector FlatN = FVector::CrossProduct(V2 - V0, V1 - V0).GetSafeNormal();
			const bool bGouraud = bAllowGouraudForObj && ((RawCols[t * 4 + 3] & 16) != 0);
			const FVector N0 = (bGouraud && !SmoothNormals[I0].IsNearlyZero()) ? SmoothNormals[I0] : FlatN;
			const FVector N2 = (bGouraud && !SmoothNormals[I2].IsNearlyZero()) ? SmoothNormals[I2] : FlatN;
			const FVector N1 = (bGouraud && !SmoothNormals[I1].IsNearlyZero()) ? SmoothNormals[I1] : FlatN;

			const uint8 R = RawCols[t * 4 + 0];
			const uint8 G = RawCols[t * 4 + 1];
			const uint8 B = RawCols[t * 4 + 2];
			// Slight vibrancy boost to compensate for ACES filmic desaturation
			const FColor Col(
				FMath::Clamp<int32>((int32)(R * 1.15f) + 12, 0, 255),
				FMath::Clamp<int32>((int32)(G * 1.15f) + 12, 0, 255),
				FMath::Clamp<int32>((int32)(B * 1.15f) + 14, 0, 255),
				255);

			const int32 Base = Mesh.Vertices.Num();
			Mesh.Vertices.Add(V0);
			Mesh.Vertices.Add(V2);
			Mesh.Vertices.Add(V1);
			Mesh.Triangles.Add(Base + 0);
			Mesh.Triangles.Add(Base + 1);
			Mesh.Triangles.Add(Base + 2);
			Mesh.Normals.Add(N0);
			Mesh.Normals.Add(N2);
			Mesh.Normals.Add(N1);
			Mesh.UVs.Add(FVector2D(0.0f, 0.0f));
			Mesh.UVs.Add(FVector2D(1.0f, 0.0f));
			Mesh.UVs.Add(FVector2D(0.5f, 1.0f));
			Mesh.VertexColors.Add(Col);
			Mesh.VertexColors.Add(Col);
			Mesh.VertexColors.Add(Col);
		}

		Objects.Add(MoveTemp(Mesh));
	}

	Frames.Reset();
	Frames.Reserve(NumFrames);
	for (uint32 f = 0; f < NumFrames; ++f)
	{
		FSR3DFrame Frame;
		uint32 NumActive = 0;
		if (!ReadBytes(&Frame.FovDeg, 4)) return false;
		if (!ReadBytes(&Frame.CamMat, sizeof(FSR3DMatrix))) return false;
		if (!ReadBytes(&NumActive, 4)) return false;
		Frame.Active.SetNumUninitialized(NumActive);
		for (uint32 a = 0; a < NumActive; ++a)
		{
			if (!ReadBytes(&Frame.Active[a].ObjIdx, 4)) return false;
			if (!ReadBytes(&Frame.Active[a].Mat, sizeof(FSR3DMatrix))) return false;
		}
		Frames.Add(MoveTemp(Frame));
	}

	bLoaded = true;
	UE_LOG(LogSecondReality, Log, TEXT("Loaded SR3D %s: %d objects, %d frames"), *RelativePathFromData, Objects.Num(), Frames.Num());
	return true;
}
