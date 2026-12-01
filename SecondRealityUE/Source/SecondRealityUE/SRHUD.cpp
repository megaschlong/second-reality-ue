#include "SRHUD.h"
#include "SRDemoDirector.h"
#include "SRTimeline.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"

void ASRHUD::BeginPlay()
{
	Super::BeginPlay();
	// Load UE's built-in crisp Roboto font (always cooked with Engine content)
	HudFont = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (!HudFont && GEngine)
	{
		HudFont = GEngine->GetLargeFont();
	}
}

void ASRHUD::DrawCenteredGlowingText(const FString& Text, float CenterX, float CenterY, float Scale, FLinearColor Color, FLinearColor GlowColor, float Alpha)
{
	if (!Canvas || !HudFont || Alpha <= 0.005f || Text.IsEmpty()) return;

	float TextW = 0.0f, TextH = 0.0f;
	Canvas->TextSize(HudFont, Text, TextW, TextH, Scale, Scale);
	const float X = CenterX - TextW * 0.5f;
	const float Y = CenterY - TextH * 0.5f;

	// Soft multi-pass outer glow & drop shadow for crisp 4K legibility
	const float Offset = FMath::Max(2.0f, Scale * 2.0f);
	FLinearColor ShadowCol(0.0f, 0.0f, 0.0f, Alpha * 0.75f);
	FCanvasTextItem ShadowItem(FVector2D(X + Offset, Y + Offset), FText::FromString(Text), HudFont, ShadowCol);
	ShadowItem.Scale = FVector2D(Scale, Scale);
	Canvas->DrawItem(ShadowItem);

	FLinearColor HaloCol = GlowColor;
	HaloCol.A = Alpha * 0.42f;
	const FVector2D Offsets[4] = {
		FVector2D(-Offset * 0.7f, 0.0f),
		FVector2D( Offset * 0.7f, 0.0f),
		FVector2D(0.0f, -Offset * 0.7f),
		FVector2D(0.0f,  Offset * 0.7f)
	};
	for (int32 i = 0; i < 4; ++i)
	{
		FCanvasTextItem GlowItem(FVector2D(X + Offsets[i].X, Y + Offsets[i].Y), FText::FromString(Text), HudFont, HaloCol);
		GlowItem.Scale = FVector2D(Scale, Scale);
		Canvas->DrawItem(GlowItem);
	}

	FLinearColor MainCol = Color;
	MainCol.A = Alpha;
	FCanvasTextItem MainItem(FVector2D(X, Y), FText::FromString(Text), HudFont, MainCol);
	MainItem.Scale = FVector2D(Scale, Scale);
	Canvas->DrawItem(MainItem);
}

static float ComputeFadeEnvelope(double T, double StartT, double EndT, double FadeInDur = 1.2, double FadeOutDur = 1.2)
{
	if (T < StartT || T > EndT) return 0.0f;
	float A = 1.0f;
	if (T - StartT < FadeInDur)
	{
		A = FMath::Clamp<float>((float)((T - StartT) / FadeInDur), 0.0f, 1.0f);
	}
	if (EndT - T < FadeOutDur)
	{
		A = FMath::Min(A, FMath::Clamp<float>((float)((EndT - T) / FadeOutDur), 0.0f, 1.0f));
	}
	return FMath::SmoothStep(0.0f, 1.0f, A);
}

void ASRHUD::DrawAlkuTitles(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	// Scale typography cleanly for 1080p .. 4K (2160p -> ~3.6x Roboto base size)
	const float Unit = H / 1080.0f;
	const float BigScale = 2.6f * Unit;
	const float MedScale = 2.1f * Unit;
	const float SubScale = 1.45f * Unit;

	const FLinearColor SilverBlue(0.86f, 0.92f, 1.0f, 1.0f);
	const FLinearColor CyanGlow(0.32f, 0.62f, 1.0f, 1.0f);
	const FLinearColor GoldTint(1.0f, 0.88f, 0.62f, 1.0f);

	// Exact ordersync1 timestamps from DIS/DISINT.ASM & MUSIC0.S3M:
	// sync 1 = 16.01s (ord 2 row 0): "A Future Crew Production"
	{
		const float A = ComputeFadeEnvelope(LocalT, 16.0, 23.4, 1.3, 1.3);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("A"), W * 0.5f, H * 0.39f, SubScale, SilverBlue, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("FUTURE CREW"), W * 0.5f, H * 0.49f, BigScale * 1.12f, SilverBlue, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("PRODUCTION"), W * 0.5f, H * 0.59f, MedScale * 0.88f, SilverBlue, CyanGlow, A);
		}
	}

	// sync 2 = 24.01s (ord 3 row 0): "First Presented at Assembly '93"
	{
		const float A = ComputeFadeEnvelope(LocalT, 24.0, 29.6, 1.0, 1.0);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("First Presented"), W * 0.5f, H * 0.43f, SubScale, SilverBlue, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("at Assembly '93"), W * 0.5f, H * 0.54f, BigScale, GoldTint, CyanGlow, A);
		}
	}

	// sync 3 = 29.88s (ord 3 row 47): "in DOLBY SURROUND" (authentic 3rd ALKU card!)
	{
		const float A = ComputeFadeEnvelope(LocalT, 29.9, 37.3, 1.1, 1.1);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("in"), W * 0.5f, H * 0.40f, SubScale, SilverBlue, CyanGlow, A);
			const float BoxW = 540.0f * Unit;
			const float BoxH = 88.0f * Unit;
			const float BoxX = W * 0.5f - BoxW * 0.5f;
			const float BoxY = H * 0.52f - BoxH * 0.5f;
			Canvas->K2_DrawBox(FVector2D(BoxX, BoxY), FVector2D(BoxW, BoxH), 3.0f * Unit, FLinearColor(0.84f, 0.92f, 1.0f, A * 0.90f));
			DrawCenteredGlowingText(TEXT("DOLBY SURROUND"), W * 0.5f, H * 0.52f, MedScale * 0.92f, SilverBlue, CyanGlow, A);
		}
	}

	// Over the scrolling sunset/moonscape horizon (sync 4 = 37.88s .. 81.50s):
	// sync 5 = 45.88s: Graphics
	{
		const float A = ComputeFadeEnvelope(LocalT, 45.8, 53.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("Graphics"), W * 0.5f, H * 0.25f, SubScale, GoldTint, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("Marvel   -   Pixel"), W * 0.5f, H * 0.34f, MedScale, SilverBlue, CyanGlow, A);
		}
	}

	// sync 6 = 53.88s: Music
	{
		const float A = ComputeFadeEnvelope(LocalT, 53.8, 61.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("Music"), W * 0.5f, H * 0.25f, SubScale, GoldTint, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("Purple Motion   -   Skaven"), W * 0.5f, H * 0.34f, MedScale, SilverBlue, CyanGlow, A);
		}
	}

	// sync 7 = 61.88s: Code
	{
		const float A = ComputeFadeEnvelope(LocalT, 61.8, 69.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("Code"), W * 0.5f, H * 0.25f, SubScale, GoldTint, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("Psi   -   Trug   -   Wildfire"), W * 0.5f, H * 0.34f, MedScale, SilverBlue, CyanGlow, A);
		}
	}

	// sync 8 = 69.88s: Additional Design
	{
		const float A = ComputeFadeEnvelope(LocalT, 69.8, 77.2, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCenteredGlowingText(TEXT("Additional Design"), W * 0.5f, H * 0.25f, SubScale, GoldTint, CyanGlow, A);
			DrawCenteredGlowingText(TEXT("Abyss   -   Gore"), W * 0.5f, H * 0.34f, MedScale, SilverBlue, CyanGlow, A);
		}
	}
}

void ASRHUD::DrawForestScroller(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !HudFont) return;

	// Authentic Forest/Mountain wavy ribbon scroller draping over the emerald hillside
	const FString ScrollMsg = TEXT("     FUTURE CREW PRESENTS SECOND REALITY     *     REIMAGINED IN 4K UNREAL ENGINE 5     *     ORIGINAL MUSIC BY PURPLE MOTION & SKAVEN     *     KEEP WATCHING FOR THE LENS, PLASMA, VECTOR BALLS, COMANCHE AND 3D CITY!     ");
	const float Unit = H / 1080.0f;
	const float Scale = 2.4f * Unit;
	const float CharStep = 44.0f * Unit;
	const float ScrollSpeed = 320.0f * Unit;
	const float StartX = W * 1.05f - (float)LocalT * ScrollSpeed;

	const float Fade = ComputeFadeEnvelope(LocalT, 0.5, 29.0, 1.2, 1.2);
	if (Fade <= 0.01f) return;

	const float Bass = Dir ? Dir->GetBassEnergy() : 0.0f;

	for (int32 i = 0; i < ScrollMsg.Len(); ++i)
	{
		const float X = StartX + i * CharStep;
		if (X < -CharStep * 2.0f || X > W + CharStep * 2.0f) continue;

		const float NormX = X / W;
		// Undulate smoothly along the emerald hill contour
		const float HillWave = FMath::Sin(NormX * 5.2f + (float)LocalT * 1.8f) * H * 0.085f
			+ FMath::Cos(NormX * 9.0f - (float)LocalT * 2.4f) * H * 0.025f;
		const float Y = H * 0.52f + HillWave + FMath::Sin(NormX * 3.14159f) * H * 0.06f;

		// Perspective scale swell near center ridge
		const float LocalScale = Scale * (0.88f + 0.24f * FMath::Sin(NormX * PI) + Bass * 0.06f);
		const FString Glyph = ScrollMsg.Mid(i, 1);

		const float EdgeAlpha = FMath::Clamp(FMath::Min(NormX * 5.5f, (1.0f - NormX) * 5.5f), 0.0f, 1.0f) * Fade;
		FLinearColor Col = FMath::Lerp(FLinearColor(0.55f, 1.0f, 0.45f, 1.0f), FLinearColor(1.0f, 0.96f, 0.62f, 1.0f), 0.5f + 0.5f * FMath::Sin(NormX * 6.0f + (float)LocalT * 2.0f));
		DrawCenteredGlowingText(Glyph, X, Y, LocalScale, Col, FLinearColor(0.15f, 0.85f, 0.25f, 1.0f), EdgeAlpha);
	}
}

void ASRHUD::DrawCreditsCards(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !Dir) return;

	// 21 authentic Future Crew credit cards over 72.0 seconds -> ~3.428s per card (synced to Skaven's 4-bar phrases!)
	const double SceneDur = SRTimeline::Scenes[(int32)ESRSceneId::Credits].EndSec - SRTimeline::Scenes[(int32)ESRSceneId::Credits].StartSec;
	const double CardDur = SceneDur / (double)SRTimeline::NumCreditCards;
	const int32 CardIdx = FMath::Clamp((int32)(LocalT / CardDur), 0, SRTimeline::NumCreditCards - 1);
	const double CardT = LocalT - CardIdx * CardDur;

	// Smooth slide-in from right, hold, slide-out to left
	const float InFrac = FMath::Clamp((float)(CardT / 0.55), 0.0f, 1.0f);
	const float OutFrac = FMath::Clamp((float)((CardDur - CardT) / 0.55), 0.0f, 1.0f);
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(InFrac, OutFrac));
	const float SlideX = (1.0f - FMath::SmoothStep(0.0f, 1.0f, InFrac)) * W * 0.12f
		- (1.0f - FMath::SmoothStep(0.0f, 1.0f, OutFrac)) * W * 0.12f;

	const FSRCreditCard& Card = SRTimeline::CreditCards[CardIdx];
	UTexture2D* Thumb = Dir->GetCreditTexture(CardIdx);

	// Draw framed credit card in center of 4K screen
	const float Unit = H / 1080.0f;
	const float FrameW = 540.0f * Unit;
	const float FrameH = 340.0f * Unit;
	const float FrameX = W * 0.5f - FrameW * 0.5f + SlideX;
	const float FrameY = H * 0.18f;

	// Outer holographic border
	const float Pad = 10.0f * Unit;
	Canvas->K2_DrawBox(FVector2D(FrameX - Pad, FrameY - Pad), FVector2D(FrameW + Pad * 2.0f, FrameH + Pad * 2.0f), 3.0f * Unit, FLinearColor(0.35f, 0.72f, 1.0f, Alpha * 0.85f));

	if (Thumb && Thumb->GetResource())
	{
		FCanvasTileItem Tile(FVector2D(FrameX, FrameY), Thumb->GetResource(), FVector2D(FrameW, FrameH), FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}

	// Draw credit text lines below thumbnail
	const float TextStartY = FrameY + FrameH + 72.0f * Unit;
	const float LineStep = 56.0f * Unit;
	const float TextScale = 1.75f * Unit;
	const FLinearColor TextCol(0.90f, 0.95f, 1.0f, 1.0f);
	const FLinearColor GlowCol(0.28f, 0.58f, 1.0f, 1.0f);

	const TCHAR* Lines[4] = { Card.Line1, Card.Line2, Card.Line3, Card.Line4 };
	int32 Row = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		if (Lines[i] && Lines[i][0] != 0)
		{
			DrawCenteredGlowingText(Lines[i], W * 0.5f + SlideX, TextStartY + Row * LineStep, TextScale, TextCol, GlowCol, Alpha);
			Row++;
		}
	}

	// Subtle part counter
	const FString Counter = FString::Printf(TEXT("PART %02d / %02d"), CardIdx + 1, SRTimeline::NumCreditCards);
	DrawCenteredGlowingText(Counter, W * 0.5f, H * 0.88f, 1.05f * Unit, FLinearColor(0.55f, 0.75f, 0.95f, 1.0f), GlowCol, Alpha * 0.7f);
}

void ASRHUD::DrawEndScroller(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !HudFont || !Dir) return;

	const TArray<FString>& Lines = Dir->GetEndScrollerLines();
	if (Lines.Num() == 0) return;

	const float Unit = H / 1080.0f;
	const float LineHeight = 52.0f * Unit;
	const float TextScale = 1.60f * Unit;
	const double SceneDur = SRTimeline::Scenes[(int32)ESRSceneId::EndScrl].EndSec - SRTimeline::Scenes[(int32)ESRSceneId::EndScrl].StartSec;

	// Pace so all 380 lines scroll smoothly across ~96 seconds
	const float TotalScrollDist = H * 1.15f + Lines.Num() * LineHeight;
	const float Progress = FMath::Clamp((float)(LocalT / (SceneDur - 2.0)), 0.0f, 1.0f);
	const float BaseY = H * 1.05f - Progress * TotalScrollDist;

	const float GlobalFade = ComputeFadeEnvelope(LocalT, 0.0, SceneDur, 2.0, 4.0);

	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const float Y = BaseY + i * LineHeight;
		if (Y < -LineHeight || Y > H + LineHeight) continue;

		const FString& Line = Lines[i];
		if (Line.TrimStartAndEnd().IsEmpty()) continue;

		// Soft top & bottom horizon fade
		const float TopFade = FMath::Clamp(Y / (H * 0.16f), 0.0f, 1.0f);
		const float BotFade = FMath::Clamp((H - Y) / (H * 0.16f), 0.0f, 1.0f);
		const float Alpha = FMath::Min(TopFade, BotFade) * GlobalFade;

		const bool bHeader = (i == 0 || Line.Contains(TEXT("Future Crew")) || Line.Contains(TEXT("Second Reality")) || Line.Contains(TEXT("Assembly")));
		const FLinearColor Col = bHeader ? FLinearColor(1.0f, 0.90f, 0.62f, 1.0f) : FLinearColor(0.84f, 0.92f, 1.0f, 1.0f);
		const FLinearColor Glow = bHeader ? FLinearColor(0.95f, 0.55f, 0.15f, 1.0f) : FLinearColor(0.25f, 0.55f, 1.0f, 1.0f);
		const float Sc = bHeader ? (TextScale * 1.15f) : TextScale;

		DrawCenteredGlowingText(Line, W * 0.5f, Y, Sc, Col, Glow, Alpha);
	}
}

void ASRHUD::DrawOSD(ASRDemoDirector* Dir, float W, float H)
{
	if (!Canvas || !HudFont || !Dir) return;

	const float Unit = H / 1080.0f;
	const float Pad = 24.0f * Unit;
	const float BarH = 68.0f * Unit;

	// Sleek translucent top-left bar
	FCanvasTileItem BgTile(FVector2D(Pad, Pad), FVector2D(660.0f * Unit, BarH), FLinearColor(0.03f, 0.05f, 0.10f, 0.72f));
	BgTile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(BgTile);
	Canvas->K2_DrawBox(FVector2D(Pad, Pad), FVector2D(660.0f * Unit, BarH), 1.5f * Unit, FLinearColor(0.32f, 0.68f, 1.0f, 0.65f));

	const int32 Idx = Dir->GetCurrentSceneIndex();
	const FSRSceneInfo& Info = SRTimeline::Scenes[Idx];
	const double T = Dir->GetCurrentTimeSec();
	const int32 Mins = (int32)(T / 60.0);
	const int32 Secs = (int32)FMath::Fmod(T, 60.0);
	const int32 TotM = (int32)(SRTimeline::TotalDurationSec / 60.0);
	const int32 TotS = (int32)FMath::Fmod(SRTimeline::TotalDurationSec, 60.0);

	const FString TopLine = FString::Printf(TEXT("SECOND REALITY 4K  |  %s - %s  [%02d:%02d / %02d:%02d]"),
		Info.Name, Info.Subtitle, Mins, Secs, TotM, TotS);
	const FString BotLine = FString::Printf(TEXT("%s%.0f FPS (%dx%d)  |  [Space] Pause  [<-/->] Skip  [R] Restart  [H] HUD  [F11] Fullscreen  [Esc] Quit"),
		Dir->IsPaused() ? TEXT("PAUSED  |  ") : TEXT(""),
		SmoothFPS, (int32)W, (int32)H);

	FCanvasTextItem T1(FVector2D(Pad + 16.0f * Unit, Pad + 10.0f * Unit), FText::FromString(TopLine), HudFont, FLinearColor(0.92f, 0.96f, 1.0f, 1.0f));
	T1.Scale = FVector2D(1.0f * Unit, 1.0f * Unit);
	Canvas->DrawItem(T1);

	FCanvasTextItem T2(FVector2D(Pad + 16.0f * Unit, Pad + 38.0f * Unit), FText::FromString(BotLine), HudFont, FLinearColor(0.58f, 0.78f, 0.98f, 0.92f));
	T2.Scale = FVector2D(0.82f * Unit, 0.82f * Unit);
	Canvas->DrawItem(T2);
}

void ASRHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas) return;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	if (GetWorld() && GetWorld()->GetDeltaSeconds() > 0.0001f)
	{
		const float InstFPS = 1.0f / GetWorld()->GetDeltaSeconds();
		SmoothFPS = FMath::Lerp(SmoothFPS, FMath::Clamp(InstFPS, 1.0f, 999.0f), 0.1f);
	}

	ASRDemoDirector* Dir = Cast<ASRDemoDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), ASRDemoDirector::StaticClass()));
	if (!Dir) return;

	const int32 Idx = Dir->GetCurrentSceneIndex();
	const FSRSceneInfo& Info = SRTimeline::Scenes[Idx];
	const double LocalT = FMath::Max(0.0, Dir->GetCurrentTimeSec() - Info.StartSec);

	switch (Info.Id)
	{
	case ESRSceneId::Alku:
		DrawAlkuTitles(Dir, LocalT, W, H);
		break;
	case ESRSceneId::Forest:
		DrawForestScroller(Dir, LocalT, W, H);
		break;
	case ESRSceneId::Credits:
		DrawCreditsCards(Dir, LocalT, W, H);
		break;
	case ESRSceneId::EndScrl:
		DrawEndScroller(Dir, LocalT, W, H);
		break;
	default:
		break;
	}

	if (Dir->ShouldShowOSD())
	{
		DrawOSD(Dir, W, H);
	}
}
