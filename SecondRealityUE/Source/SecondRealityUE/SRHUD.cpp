#include "SRHUD.h"
#include "SRDemoDirector.h"
#include "SRTimeline.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"

void ASRHUD::BeginPlay()
{
	Super::BeginPlay();
	// Load UE's built-in TrueType Composite Roboto font (rasterized natively at exact 4K pixel size via FSlateFontInfo!)
	HudFont = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (!HudFont && GEngine)
	{
		HudFont = GEngine->GetLargeFont();
	}
}

void ASRHUD::DrawCrispCenteredText(const FString& Text, float CenterX, float CenterY, int32 PixelSize, bool bBold, FLinearColor Color, float Alpha)
{
	if (!Canvas || !HudFont || Alpha <= 0.005f || Text.IsEmpty()) return;

	// Use FSlateFontInfo with exact native pixel size and Scale=(1,1) so FreeType
	// rasterizes true vector glyphs directly at native 4K resolution (zero bitmap upscaling blur!)
	const int32 ClampedSize = FMath::Clamp(PixelSize, 10, 220);
	FSlateFontInfo FontInfo(HudFont, ClampedSize);
	FontInfo.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	FontInfo.OutlineSettings.OutlineSize = FMath::Max(1, ClampedSize / 36);
	FontInfo.OutlineSettings.OutlineColor = FLinearColor(0.02f, 0.05f, 0.14f, Alpha * 0.72f);

	FLinearColor MainCol = Color;
	MainCol.A = Alpha;

	FCanvasTextItem Item(FVector2D(CenterX, CenterY), FText::FromString(Text), FontInfo, MainCol);
	Item.bCentreX = true;
	Item.bCentreY = true;
	Item.Scale = FVector2D(1.0f, 1.0f);
	const float ShadowPx = FMath::Max(2.0f, ClampedSize * 0.045f);
	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, Alpha * 0.85f), FVector2D(ShadowPx, ShadowPx));
	Canvas->DrawItem(Item);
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
	// Native pixel heights scaled cleanly from 1080p -> 4K (2160p -> ~120px hero titles, 1:1 FreeType vector sharp!)
	const float Unit = H / 1080.0f;
	const int32 BigPx = FMath::RoundToInt(64.0f * Unit);
	const int32 MedPx = FMath::RoundToInt(48.0f * Unit);
	const int32 SubPx = FMath::RoundToInt(34.0f * Unit);

	const FLinearColor SilverBlue(0.92f, 0.96f, 1.0f, 1.0f);
	const FLinearColor GoldTint(1.0f, 0.90f, 0.64f, 1.0f);

	// Exact ordersync1 timestamps from DIS/DISINT.ASM & MUSIC0.S3M:
	// sync 1 = 16.01s (ord 2 row 0): "A Future Crew Production"
	{
		const float A = ComputeFadeEnvelope(LocalT, 16.0, 23.4, 1.3, 1.3);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("A"), W * 0.5f, H * 0.39f, SubPx, false, SilverBlue, A);
			DrawCrispCenteredText(TEXT("FUTURE CREW"), W * 0.5f, H * 0.495f, FMath::RoundToInt(BigPx * 1.15f), true, SilverBlue, A);
			DrawCrispCenteredText(TEXT("PRODUCTION"), W * 0.5f, H * 0.60f, MedPx, false, SilverBlue, A);
		}
	}

	// sync 2 = 24.01s (ord 3 row 0): "First Presented at Assembly '93"
	{
		const float A = ComputeFadeEnvelope(LocalT, 24.0, 29.6, 1.0, 1.0);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("First Presented"), W * 0.5f, H * 0.41f, SubPx, false, SilverBlue, A);
			DrawCrispCenteredText(TEXT("at Assembly '93"), W * 0.5f, H * 0.52f, BigPx, true, GoldTint, A);

			// Hand-scribbled wax-crayon note below at a slight upward-right angle: "and now remaster by AI"
			const float CrayonA = ComputeFadeEnvelope(LocalT, 24.45, 29.6, 0.75, 1.0);
			if (CrayonA > 0.005f && Dir)
			{
				if (UTexture2D* CrayonTex = Dir->GetCrayonRemasterTexture())
				{
					if (CrayonTex->GetResource())
					{
						const float TexW = (float)FMath::Max(1, CrayonTex->GetSizeX());
						const float TexH = (float)FMath::Max(1, CrayonTex->GetSizeY());
						const float DrawW = 680.0f * Unit;
						const float DrawH = DrawW * (TexH / TexW);
						const float DrawX = W * 0.5f - DrawW * 0.5f + 22.0f * Unit;
						const float DrawY = H * 0.68f - DrawH * 0.5f;
						FCanvasTileItem Tile(FVector2D(DrawX, DrawY), CrayonTex->GetResource(), FVector2D(DrawW, DrawH), FLinearColor(1.0f, 1.0f, 1.0f, CrayonA));
						Tile.BlendMode = SE_BLEND_Translucent;
						Canvas->DrawItem(Tile);
					}
				}
			}
		}
	}

	// sync 3 = 29.88s (ord 3 row 47): "in DOLBY SURROUND" (authentic 3rd ALKU card!)
	{
		const float A = ComputeFadeEnvelope(LocalT, 29.9, 37.3, 1.1, 1.1);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("in"), W * 0.5f, H * 0.39f, SubPx, false, SilverBlue, A);
			const float BoxW = 580.0f * Unit;
			const float BoxH = 92.0f * Unit;
			const float BoxX = W * 0.5f - BoxW * 0.5f;
			const float BoxY = H * 0.52f - BoxH * 0.5f;
			Canvas->K2_DrawBox(FVector2D(BoxX, BoxY), FVector2D(BoxW, BoxH), 3.0f * Unit, FLinearColor(0.88f, 0.94f, 1.0f, A * 0.92f));
			DrawCrispCenteredText(TEXT("DOLBY SURROUND"), W * 0.5f, H * 0.52f, MedPx, true, SilverBlue, A);
		}
	}

	// Over the scrolling sunset/moonscape horizon (sync 4 = 37.88s .. 81.50s):
	// sync 5 = 45.88s: Graphics
	{
		const float A = ComputeFadeEnvelope(LocalT, 45.8, 53.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("Graphics"), W * 0.5f, H * 0.25f, SubPx, false, GoldTint, A);
			DrawCrispCenteredText(TEXT("Marvel   -   Pixel"), W * 0.5f, H * 0.34f, MedPx, true, SilverBlue, A);
		}
	}

	// sync 6 = 53.88s: Music
	{
		const float A = ComputeFadeEnvelope(LocalT, 53.8, 61.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("Music"), W * 0.5f, H * 0.25f, SubPx, false, GoldTint, A);
			DrawCrispCenteredText(TEXT("Purple Motion   -   Skaven"), W * 0.5f, H * 0.34f, MedPx, true, SilverBlue, A);
		}
	}

	// sync 7 = 61.88s: Code
	{
		const float A = ComputeFadeEnvelope(LocalT, 61.8, 69.0, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("Code"), W * 0.5f, H * 0.25f, SubPx, false, GoldTint, A);
			DrawCrispCenteredText(TEXT("Psi   -   Trug   -   Wildfire"), W * 0.5f, H * 0.34f, MedPx, true, SilverBlue, A);
		}
	}

	// sync 8 = 69.88s: Additional Design
	{
		const float A = ComputeFadeEnvelope(LocalT, 69.8, 77.2, 1.2, 1.2);
		if (A > 0.005f)
		{
			DrawCrispCenteredText(TEXT("Additional Design"), W * 0.5f, H * 0.25f, SubPx, false, GoldTint, A);
			DrawCrispCenteredText(TEXT("Abyss   -   Gore"), W * 0.5f, H * 0.34f, MedPx, true, SilverBlue, A);
		}
	}
}

void ASRHUD::DrawForestScroller(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !HudFont) return;

	const FString ScrollMsg = TEXT("     FUTURE CREW PRESENTS SECOND REALITY     *     REIMAGINED IN 4K UNREAL ENGINE 5     *     ORIGINAL MUSIC BY PURPLE MOTION & SKAVEN     *     KEEP WATCHING FOR THE LENS, PLASMA, VECTOR BALLS, COMANCHE AND 3D CITY!     ");
	const float Unit = H / 1080.0f;
	const float BasePx = 56.0f * Unit;
	const float CharStep = 46.0f * Unit;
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
		const float HillWave = FMath::Sin(NormX * 5.2f + (float)LocalT * 1.8f) * H * 0.085f
			+ FMath::Cos(NormX * 9.0f - (float)LocalT * 2.4f) * H * 0.025f;
		const float Y = H * 0.52f + HillWave + FMath::Sin(NormX * 3.14159f) * H * 0.06f;

		const int32 LocalPx = FMath::RoundToInt(BasePx * (0.90f + 0.20f * FMath::Sin(NormX * PI) + Bass * 0.06f));
		const FString Glyph = ScrollMsg.Mid(i, 1);

		const float EdgeAlpha = FMath::Clamp(FMath::Min(NormX * 5.5f, (1.0f - NormX) * 5.5f), 0.0f, 1.0f) * Fade;
		FLinearColor Col = FMath::Lerp(FLinearColor(0.55f, 1.0f, 0.45f, 1.0f), FLinearColor(1.0f, 0.96f, 0.62f, 1.0f), 0.5f + 0.5f * FMath::Sin(NormX * 6.0f + (float)LocalT * 2.0f));
		DrawCrispCenteredText(Glyph, X, Y, LocalPx, true, Col, EdgeAlpha);
	}
}

void ASRHUD::DrawCreditsCards(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !Dir) return;

	const double SceneDur = SRTimeline::Scenes[(int32)ESRSceneId::Credits].EndSec - SRTimeline::Scenes[(int32)ESRSceneId::Credits].StartSec;
	const double CardDur = SceneDur / (double)SRTimeline::NumCreditCards;
	const int32 CardIdx = FMath::Clamp((int32)(LocalT / CardDur), 0, SRTimeline::NumCreditCards - 1);
	const double CardT = LocalT - CardIdx * CardDur;

	const float InFrac = FMath::Clamp((float)(CardT / 0.55), 0.0f, 1.0f);
	const float OutFrac = FMath::Clamp((float)((CardDur - CardT) / 0.55), 0.0f, 1.0f);
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(InFrac, OutFrac));
	const float SlideX = (1.0f - FMath::SmoothStep(0.0f, 1.0f, InFrac)) * W * 0.12f
		- (1.0f - FMath::SmoothStep(0.0f, 1.0f, OutFrac)) * W * 0.12f;

	const FSRCreditCard& Card = SRTimeline::CreditCards[CardIdx];
	UTexture2D* Thumb = Dir->GetCreditTexture(CardIdx);

	const float Unit = H / 1080.0f;
	const float FrameW = 540.0f * Unit;
	const float FrameH = 340.0f * Unit;
	const float FrameX = W * 0.5f - FrameW * 0.5f + SlideX;
	const float FrameY = H * 0.18f;

	const float Pad = 10.0f * Unit;
	Canvas->K2_DrawBox(FVector2D(FrameX - Pad, FrameY - Pad), FVector2D(FrameW + Pad * 2.0f, FrameH + Pad * 2.0f), 3.0f * Unit, FLinearColor(0.35f, 0.72f, 1.0f, Alpha * 0.85f));

	if (Thumb && Thumb->GetResource())
	{
		FCanvasTileItem Tile(FVector2D(FrameX, FrameY), Thumb->GetResource(), FVector2D(FrameW, FrameH), FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}

	const float TextStartY = FrameY + FrameH + 74.0f * Unit;
	const float LineStep = 58.0f * Unit;
	const int32 TextPx = FMath::RoundToInt(38.0f * Unit);
	const FLinearColor TextCol(0.92f, 0.96f, 1.0f, 1.0f);

	const TCHAR* Lines[4] = { Card.Line1, Card.Line2, Card.Line3, Card.Line4 };
	int32 Row = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		if (Lines[i] && Lines[i][0] != 0)
		{
			DrawCrispCenteredText(Lines[i], W * 0.5f + SlideX, TextStartY + Row * LineStep, TextPx, true, TextCol, Alpha);
			Row++;
		}
	}

	const FString Counter = FString::Printf(TEXT("PART %02d / %02d"), CardIdx + 1, SRTimeline::NumCreditCards);
	DrawCrispCenteredText(Counter, W * 0.5f, H * 0.89f, FMath::RoundToInt(22.0f * Unit), false, FLinearColor(0.58f, 0.78f, 0.98f, 1.0f), Alpha * 0.78f);
}

void ASRHUD::DrawEndScroller(ASRDemoDirector* Dir, double LocalT, float W, float H)
{
	if (!Canvas || !HudFont || !Dir) return;

	const TArray<FString>& Lines = Dir->GetEndScrollerLines();
	if (Lines.Num() == 0) return;

	const float Unit = H / 1080.0f;
	const float LineHeight = 54.0f * Unit;
	const int32 BodyPx = FMath::RoundToInt(34.0f * Unit);
	const int32 HeadPx = FMath::RoundToInt(42.0f * Unit);
	const double SceneDur = SRTimeline::Scenes[(int32)ESRSceneId::EndScrl].EndSec - SRTimeline::Scenes[(int32)ESRSceneId::EndScrl].StartSec;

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

		const float TopFade = FMath::Clamp(Y / (H * 0.16f), 0.0f, 1.0f);
		const float BotFade = FMath::Clamp((H - Y) / (H * 0.16f), 0.0f, 1.0f);
		const float Alpha = FMath::Min(TopFade, BotFade) * GlobalFade;

		const bool bHeader = (i == 0 || Line.Contains(TEXT("Future Crew")) || Line.Contains(TEXT("Second Reality")) || Line.Contains(TEXT("Assembly")));
		const FLinearColor Col = bHeader ? FLinearColor(1.0f, 0.90f, 0.62f, 1.0f) : FLinearColor(0.88f, 0.94f, 1.0f, 1.0f);

		DrawCrispCenteredText(Line, W * 0.5f, Y, bHeader ? HeadPx : BodyPx, bHeader, Col, Alpha);
	}
}

void ASRHUD::DrawOSD(ASRDemoDirector* Dir, float W, float H)
{
	if (!Canvas || !HudFont || !Dir) return;

	const float Unit = H / 1080.0f;
	const float Pad = 24.0f * Unit;
	const float BarH = 74.0f * Unit;
	const float BarW = 720.0f * Unit;

	FCanvasTileItem BgTile(FVector2D(Pad, Pad), FVector2D(BarW, BarH), FLinearColor(0.03f, 0.05f, 0.10f, 0.78f));
	BgTile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(BgTile);
	Canvas->K2_DrawBox(FVector2D(Pad, Pad), FVector2D(BarW, BarH), 1.5f * Unit, FLinearColor(0.32f, 0.68f, 1.0f, 0.70f));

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

	FSlateFontInfo TopFont(HudFont, FMath::Clamp(FMath::RoundToInt(19.0f * Unit), 10, 80));
	TopFont.TypefaceFontName = FName(TEXT("Bold"));
	FCanvasTextItem T1(FVector2D(Pad + 18.0f * Unit, Pad + 11.0f * Unit), FText::FromString(TopLine), TopFont, FLinearColor(0.94f, 0.97f, 1.0f, 1.0f));
	T1.Scale = FVector2D(1.0f, 1.0f);
	Canvas->DrawItem(T1);

	FSlateFontInfo BotFont(HudFont, FMath::Clamp(FMath::RoundToInt(15.0f * Unit), 10, 64));
	BotFont.TypefaceFontName = FName(TEXT("Regular"));
	FCanvasTextItem T2(FVector2D(Pad + 18.0f * Unit, Pad + 42.0f * Unit), FText::FromString(BotLine), BotFont, FLinearColor(0.62f, 0.82f, 1.0f, 0.95f));
	T2.Scale = FVector2D(1.0f, 1.0f);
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
		// Forest scroller ("ANOTHER WAY TO SCROLL") is now mapped directly onto the 3D hill/cloud surface
		// in M_SR_ScreenFX Mode 6 (passing behind foreground leaves) rather than drawn flat on HUD!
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
