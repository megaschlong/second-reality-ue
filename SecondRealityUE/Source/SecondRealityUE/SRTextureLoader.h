#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

class FSRTextureLoader
{
public:
	static FString GetDataRootDir();
	static UTexture2D* LoadPNGTexture(const FString& RelativePathFromData, bool bSRGB = true, bool bWrap = false, bool bNearest = false);
};
