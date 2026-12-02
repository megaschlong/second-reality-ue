#pragma once

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "SRAudioEngine.generated.h"

UCLASS()
class SECONDREALITYUE_API USRAudioEngine : public UObject
{
	GENERATED_BODY()

public:
	bool Initialize(AActor* OwnerActor, const FString& RelativeWavPath);
	void StartPlayback(double StartTimeSec = 0.0);
	void SeekTo(double TimeSec);
	void TogglePause();
	void TickAudio(float DeltaSeconds);
	void Shutdown();

	double GetPlaybackTimeSec() const { return CurrentTimeSec; }
	double GetTotalDurationSec() const { return TotalDurationSec; }
	bool IsPaused() const { return bPaused; }
	bool IsFinished() const { return bFinished; }

	// Live real-time audio energy extracted directly from PCM around CurrentTimeSec
	float GetBassEnergy() const { return SmoothBass; }
	float GetMidEnergy() const { return SmoothMid; }
	float GetPeakEnergy() const { return SmoothPeak; }

private:
	void PumpAudioQueue();
	void AnalyzeCurrentWindow();

	UPROPERTY()
	TObjectPtr<UAudioComponent> AudioComp = nullptr;

	UPROPERTY()
	TObjectPtr<USoundWaveProcedural> ProceduralWave = nullptr;

	TArray<int16> PcmSamples; // Interleaved stereo 16-bit PCM
	int32 SampleRate = 48000;
	int32 NumChannels = 2;
	int64 TotalFrames = 0;
	double TotalDurationSec = 743.0;

	int64 QueuedFrameCursor = 0;
	double CurrentTimeSec = 0.0;
	double PlayStartWallTime = 0.0;
	double PlayStartAudioOffset = 0.0;
	bool bPaused = false;
	bool bStarted = false;
	bool bFinished = false;

	float SmoothBass = 0.0f;
	float SmoothMid = 0.0f;
	float SmoothPeak = 0.0f;
};
