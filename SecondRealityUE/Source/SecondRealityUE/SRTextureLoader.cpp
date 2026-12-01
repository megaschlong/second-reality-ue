#include "SRTextureLoader.h"
#include "SecondRealityUE.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Math/Float16.h"
#include "TextureResource.h"

FString FSRTextureLoader::GetDataRootDir()
{
	return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SecondRealityData"));
}

UTexture2D* FSRTextureLoader::LoadPNGTexture(const FString& RelativePathFromData, bool bSRGB, bool bWrap)
{
	const FString FullPath = FPaths::Combine(GetDataRootDir(), RelativePathFromData);
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FullPath))
	{
		UE_LOG(LogSecondReality, Error, TEXT("Failed to read texture file: %s"), *FullPath);
		return nullptr;
	}

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	if (!ImageWrapper.IsValid() || !ImageWrapper->SetCompressed(FileData.GetData(), FileData.Num()))
	{
		UE_LOG(LogSecondReality, Error, TEXT("Failed to parse PNG: %s"), *FullPath);
		return nullptr;
	}

	const int32 Width = ImageWrapper->GetWidth();
	const int32 Height = ImageWrapper->GetHeight();
	const int32 BitDepth = ImageWrapper->GetBitDepth();

	if (BitDepth == 16 && !bSRGB)
	{
		TArray<uint8> RawRGBA16;
		if (!ImageWrapper->GetRaw(ERGBFormat::RGBA, 16, RawRGBA16))
		{
			UE_LOG(LogSecondReality, Error, TEXT("Failed to decode 16-bit PNG: %s"), *FullPath);
			return nullptr;
		}
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_FloatRGBA);
		if (!Texture) return nullptr;

		Texture->SRGB = false;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = bWrap ? TA_Wrap : TA_Clamp;
		Texture->AddressY = bWrap ? TA_Wrap : TA_Clamp;
		Texture->CompressionSettings = TC_HDR;

		if (FTexturePlatformData* PlatformData = Texture->GetPlatformData())
		{
			if (PlatformData->Mips.Num() > 0)
			{
				FFloat16* Dst = static_cast<FFloat16*>(PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
				const uint16* Src = reinterpret_cast<const uint16*>(RawRGBA16.GetData());
				const int32 NumChannels = Width * Height * 4;
				for (int32 i = 0; i < NumChannels; ++i)
				{
					Dst[i] = FFloat16((float)Src[i] * (1.0f / 65535.0f));
				}
				PlatformData->Mips[0].BulkData.Unlock();
			}
		}
		Texture->UpdateResource();
		return Texture;
	}

	TArray<uint8> RawBGRA;
	if (!ImageWrapper->GetRaw(ERGBFormat::BGRA, 8, RawBGRA))
	{
		UE_LOG(LogSecondReality, Error, TEXT("Failed to decode PNG: %s"), *FullPath);
		return nullptr;
	}

	UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!Texture)
	{
		return nullptr;
	}

	Texture->SRGB = bSRGB;
	Texture->Filter = TF_Bilinear;
	Texture->AddressX = bWrap ? TA_Wrap : TA_Clamp;
	Texture->AddressY = bWrap ? TA_Wrap : TA_Clamp;
	Texture->CompressionSettings = TC_VectorDisplacementmap;

	if (FTexturePlatformData* PlatformData = Texture->GetPlatformData())
	{
		if (PlatformData->Mips.Num() > 0)
		{
			void* MipData = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(MipData, RawBGRA.GetData(), RawBGRA.Num());
			PlatformData->Mips[0].BulkData.Unlock();
		}
	}

	Texture->UpdateResource();
	return Texture;
}
