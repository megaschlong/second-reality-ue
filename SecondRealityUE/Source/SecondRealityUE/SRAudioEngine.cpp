#include "SRAudioEngine.h"
#include "SRTextureLoader.h"
#include "SecondRealityUE.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GameFramework/Actor.h"

bool USRAudioEngine::Initialize(AActor* OwnerActor, const FString& RelativeWavPath)
{
	const FString FullPath = FPaths::Combine(FSRTextureLoader::GetDataRootDir(), RelativeWavPath);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath))
	{
		UE_LOG(LogSecondReality, Error, TEXT("Failed to load soundtrack WAV: %s"), *FullPath);
		return false;
	}

	if (Bytes.Num() < 44 || FMemory::Memcmp(Bytes.GetData(), "RIFF", 4) != 0)
	{
		UE_LOG(LogSecondReality, Error, TEXT("Invalid WAV header: %s"), *FullPath);
		return false;
	}

	// Parse chunks cleanly to locate fmt and data
	int32 Pos = 12;
	uint16 BitsPerSample = 16;
	int32 DataOffset = -1;
	int32 DataSize = 0;

	while (Pos + 8 <= Bytes.Num())
	{
		const uint8* Hdr = Bytes.GetData() + Pos;
		uint32 ChunkSize = 0;
		FMemory::Memcpy(&ChunkSize, Hdr + 4, 4);
		if (FMemory::Memcmp(Hdr, "fmt ", 4) == 0 && Pos + 24 <= Bytes.Num())
		{
			uint16 Ch = 2;
			uint32 SR = 48000;
			FMemory::Memcpy(&Ch, Hdr + 10, 2);
			FMemory::Memcpy(&SR, Hdr + 12, 4);
			FMemory::Memcpy(&BitsPerSample, Hdr + 22, 2);
			NumChannels = Ch;
			SampleRate = (int32)SR;
		}
		else if (FMemory::Memcmp(Hdr, "data", 4) == 0)
		{
			DataOffset = Pos + 8;
			DataSize = FMath::Min<int32>((int32)ChunkSize, Bytes.Num() - DataOffset);
			break;
		}
		Pos += 8 + (int32)ChunkSize + (ChunkSize & 1);
	}

	if (DataOffset < 0 || DataSize <= 0 || BitsPerSample != 16)
	{
		UE_LOG(LogSecondReality, Error, TEXT("Unsupported WAV format in %s"), *FullPath);
		return false;
	}

	const int32 NumSamples = DataSize / sizeof(int16);
	PcmSamples.SetNumUninitialized(NumSamples);
	FMemory::Memcpy(PcmSamples.GetData(), Bytes.GetData() + DataOffset, NumSamples * sizeof(int16));
	TotalFrames = NumSamples / NumChannels;
	TotalDurationSec = (double)TotalFrames / (double)SampleRate;

	ProceduralWave = NewObject<USoundWaveProcedural>(this);
	ProceduralWave->SetSampleRate(SampleRate);
	ProceduralWave->NumChannels = NumChannels;
	ProceduralWave->Duration = INDEFINITELY_LOOPING_DURATION;
	ProceduralWave->SoundGroup = SOUNDGROUP_Music;
	ProceduralWave->bLooping = false;
	ProceduralWave->bCanProcessAsync = true;

	AudioComp = NewObject<UAudioComponent>(OwnerActor);
	AudioComp->bAutoActivate = false;
	AudioComp->bIsUISound = true;
	AudioComp->bAllowSpatialization = false;
	AudioComp->SetSound(ProceduralWave);
	AudioComp->RegisterComponent();

	UE_LOG(LogSecondReality, Log, TEXT("Loaded SecondReality OST: %.2fs (%d Hz, %d ch)"), TotalDurationSec, SampleRate, NumChannels);
	return true;
}

void USRAudioEngine::StartPlayback(double StartTimeSec)
{
	if (!ProceduralWave || !AudioComp || TotalFrames <= 0) return;

	CurrentTimeSec = FMath::Clamp(StartTimeSec, 0.0, TotalDurationSec);
	QueuedFrameCursor = FMath::Clamp<int64>((int64)(CurrentTimeSec * SampleRate), 0, TotalFrames);
	PlayStartAudioOffset = CurrentTimeSec;
	PlayStartWallTime = FPlatformTime::Seconds();
	bPaused = false;
	bStarted = true;
	bFinished = false;

	ProceduralWave->ResetAudio();
	PumpAudioQueue();
	AudioComp->Play();
}

void USRAudioEngine::SeekTo(double TimeSec)
{
	if (!ProceduralWave || !AudioComp || TotalFrames <= 0) return;

	CurrentTimeSec = FMath::Clamp(TimeSec, 0.0, TotalDurationSec - 0.05);
	QueuedFrameCursor = FMath::Clamp<int64>((int64)(CurrentTimeSec * SampleRate), 0, TotalFrames);
	PlayStartAudioOffset = CurrentTimeSec;
	PlayStartWallTime = FPlatformTime::Seconds();
	bFinished = false;

	AudioComp->Stop();
	ProceduralWave->ResetAudio();
	if (!bPaused)
	{
		PumpAudioQueue();
		AudioComp->Play();
	}
}

void USRAudioEngine::TogglePause()
{
	if (!bStarted || !AudioComp || !ProceduralWave) return;

	if (!bPaused)
	{
		bPaused = true;
		AudioComp->Stop();
		ProceduralWave->ResetAudio();
	}
	else
	{
		bPaused = false;
		QueuedFrameCursor = FMath::Clamp<int64>((int64)(CurrentTimeSec * SampleRate), 0, TotalFrames);
		PlayStartAudioOffset = CurrentTimeSec;
		PlayStartWallTime = FPlatformTime::Seconds();
		ProceduralWave->ResetAudio();
		PumpAudioQueue();
		AudioComp->Play();
	}
}

void USRAudioEngine::PumpAudioQueue()
{
	if (!ProceduralWave || bPaused || TotalFrames <= 0) return;

	// Keep ~0.45 seconds buffered ahead in USoundWaveProcedural (low latency, zero underruns)
	const int32 BytesPerFrame = NumChannels * sizeof(int16);
	const int32 TargetBufferBytes = (int32)(SampleRate * 0.45) * BytesPerFrame;
	const int32 CurrentlyQueued = ProceduralWave->GetAvailableAudioByteCount();

	if (CurrentlyQueued < TargetBufferBytes && QueuedFrameCursor < TotalFrames)
	{
		const int32 NeedBytes = TargetBufferBytes - CurrentlyQueued;
		const int64 NeedFrames = FMath::Min<int64>(NeedBytes / BytesPerFrame, TotalFrames - QueuedFrameCursor);
		if (NeedFrames > 0)
		{
			const uint8* SrcPtr = reinterpret_cast<const uint8*>(PcmSamples.GetData() + QueuedFrameCursor * NumChannels);
			ProceduralWave->QueueAudio(SrcPtr, (int32)(NeedFrames * BytesPerFrame));
			QueuedFrameCursor += NeedFrames;
		}
	}
}

void USRAudioEngine::AnalyzeCurrentWindow()
{
	if (TotalFrames <= 0) return;
	const int64 CenterFrame = FMath::Clamp<int64>((int64)(CurrentTimeSec * SampleRate), 0, TotalFrames - 1);
	const int32 Window = 1024;
	const int64 StartF = FMath::Max<int64>(0, CenterFrame - Window / 2);
	const int64 EndF = FMath::Min<int64>(TotalFrames, StartF + Window);

	float Peak = 0.0f;
	float Lp = 0.0f;
	float BassSumSq = 0.0f;
	float MidSumSq = 0.0f;
	int32 Count = 0;

	// Simple 1-pole lowpass (~180 Hz cutoff at 48kHz -> alpha ~= 0.023) to split kick/sub-bass vs mids
	const float Alpha = 0.024f;
	for (int64 f = StartF; f < EndF; ++f)
	{
		const float L = PcmSamples[f * NumChannels] / 32768.0f;
		const float R = (NumChannels > 1) ? (PcmSamples[f * NumChannels + 1] / 32768.0f) : L;
		const float Mono = 0.5f * (L + R);
		Peak = FMath::Max(Peak, FMath::Abs(Mono));
		Lp += Alpha * (Mono - Lp);
		const float High = Mono - Lp;
		BassSumSq += Lp * Lp;
		MidSumSq += High * High;
		Count++;
	}

	if (Count > 0)
	{
		const float BassRms = FMath::Clamp(FMath::Sqrt(BassSumSq / Count) * 3.8f, 0.0f, 1.5f);
		const float MidRms = FMath::Clamp(FMath::Sqrt(MidSumSq / Count) * 3.2f, 0.0f, 1.5f);
		SmoothBass = FMath::Lerp(SmoothBass, BassRms, 0.35f);
		SmoothMid = FMath::Lerp(SmoothMid, MidRms, 0.35f);
		SmoothPeak = FMath::Lerp(SmoothPeak, Peak, 0.40f);
	}
}

void USRAudioEngine::TickAudio(float DeltaSeconds)
{
	if (!bStarted || bPaused) return;

	// Lock clock to wall-clock elapsed since start/seek AND softly track audio buffer consumption
	const double WallElapsed = FPlatformTime::Seconds() - PlayStartWallTime;
	const double WallAudioTime = PlayStartAudioOffset + WallElapsed;

	// Compute hardware-consumed audio time from queued cursor minus queued bytes
	const int32 BytesPerFrame = NumChannels * sizeof(int16);
	const int64 BufferedFrames = ProceduralWave ? (ProceduralWave->GetAvailableAudioByteCount() / BytesPerFrame) : 0;
	const double ConsumedTime = (double)FMath::Max<int64>(0, QueuedFrameCursor - BufferedFrames) / (double)SampleRate;

	// Use consumed audio time when audio device is actively draining (keeps 100% locked even on frame hitches),
	// falling back to wall clock smoothly if headless/null-audio device is running.
	if (BufferedFrames > 0 && FMath::Abs(ConsumedTime - WallAudioTime) < 0.65)
	{
		CurrentTimeSec = FMath::Lerp(WallAudioTime, ConsumedTime, 0.5);
	}
	else
	{
		CurrentTimeSec = WallAudioTime;
	}

	if (CurrentTimeSec >= TotalDurationSec)
	{
		CurrentTimeSec = TotalDurationSec;
		bFinished = true;
	}

	PumpAudioQueue();
	AnalyzeCurrentWindow();
}

void USRAudioEngine::Shutdown()
{
	if (AudioComp)
	{
		AudioComp->Stop();
	}
	if (ProceduralWave)
	{
		ProceduralWave->ResetAudio();
	}
}
